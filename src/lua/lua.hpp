#pragma once

extern "C"
{
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include <LuaBridge/LuaBridge.h>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>

namespace darmok
{
    using LuaRef = luabridge::LuaRef;
    // tables and generic objects are held by registry reference, valid from any thread
    using LuaTable = luabridge::LuaRef;
    using LuaObject = luabridge::LuaRef;
    // error thrown by bindings, luabridge turns exceptions thrown inside bound functions into lua errors
    using LuaError = std::runtime_error;

    // the lua scripts add methods to the c++ classes and override some of them
    inline constexpr auto luaClassOptions = luabridge::extensibleClass | luabridge::allowOverridingMethods;

    template <typename T>
    using LuaClass = luabridge::Namespace::Class<T>;

    // picks one overload of a function (replacement for sol::resolve)
    template <typename Sig>
    constexpr Sig* luaResolve(Sig* func) noexcept
    {
        return func;
    }

    namespace detail
    {
        template <typename F>
        struct LuaFactoryTraits : LuaFactoryTraits<decltype(&F::operator())>
        {
        };

        template <typename R, typename C, typename... A>
        struct LuaFactoryTraits<R (C::*)(A...) const>
        {
            template <typename T, typename Fn>
            static auto make(Fn&& fn)
            {
                return [fn = std::forward<Fn>(fn)](void* ptr, A... args)
                {
                    return new(ptr) T(fn(std::forward<A>(args)...));
                };
            }
        };

        template <typename R, typename... A>
        struct LuaFactoryTraits<R (*)(A...)>
        {
            template <typename T, typename Fn>
            static auto make(Fn&& fn)
            {
                return [fn = std::forward<Fn>(fn)](void* ptr, A... args)
                {
                    return new(ptr) T(fn(std::forward<A>(args)...));
                };
            }
        };
    } // namespace detail

    // wraps a function returning a value into a luabridge constructor (replacement for sol::factories)
    template <typename T, typename F>
    auto luaFactory(F&& func)
    {
        using Fn = std::decay_t<F>;
        return detail::LuaFactoryTraits<Fn>::template make<T>(Fn{std::forward<F>(func)});
    }

    namespace detail
    {
        template <typename F>
        struct LuaFuncTraits : LuaFuncTraits<decltype(&F::operator())>
        {
        };

        template <typename R, typename... A>
        struct LuaFuncTraits<R (*)(A...)>
        {
            using First = std::tuple_element_t<0, std::tuple<A..., void>>;
            static constexpr bool isMember = false;
        };

        template <typename R, typename... A>
        struct LuaFuncTraits<R (*)(A...) noexcept> : LuaFuncTraits<R (*)(A...)>
        {
        };

        template <typename R, typename C, typename... A>
        struct LuaFuncTraits<R (C::*)(A...) const> : LuaFuncTraits<R (*)(A...)>
        {
        };

        template <typename R, typename C, typename... A>
        struct LuaFuncTraits<R (C::*)(A...) const noexcept> : LuaFuncTraits<R (*)(A...)>
        {
        };

        // member function pointers are always methods of the class
        template <typename R, typename C, typename... A>
        struct LuaFuncTraits<R (C::*&)(A...)> : LuaFuncTraits<R (*)(A...)>
        {
        };

        template <typename T, typename F>
        constexpr bool luaIsMethod()
        {
            if constexpr(std::is_member_function_pointer_v<F>)
            {
                return true;
            }
            else
            {
                using First = typename LuaFuncTraits<F>::First;
                return std::is_same_v<std::remove_cv_t<std::remove_pointer_t<std::remove_cvref_t<First>>>, T>;
            }
        }
    } // namespace detail

    // registers functions (all the overloads) with the name as static functions, and also as methods when all of them
    // have the class as first argument, since in lua it can be called with `obj:func()` and `Type.func(obj)`.
    // luabridge cannot have a static function and a method with the same name, the method would hide the static function,
    // so when only some of the overloads are methods the name is registered as static function only: `Type.func(obj, ...)`
    template <typename T, typename... Fs>
    LuaClass<T>& luaAddFunction(LuaClass<T>& cls, const char* name, Fs... funcs)
    {
        cls.addStaticFunction(name, funcs...);
        if constexpr((detail::luaIsMethod<T, Fs>() && ...))
        {
            cls.addFunction(name, funcs...);
        }
        return cls;
    }

    // registers a data member as a read-write property or functions as methods
    template <typename T, typename F, typename... Fs>
    LuaClass<T>& luaAdd(LuaClass<T>& cls, const char* name, F func, Fs... funcs)
    {
        if constexpr(std::is_member_object_pointer_v<F>)
        {
            cls.addProperty(name, func, func);
            return cls;
        }
        else
        {
            return luaAddFunction(cls, name, func, funcs...);
        }
    }

    template <typename T, typename V>
    LuaClass<T>& luaAddStaticValue(LuaClass<T>& cls, const char* name, V value)
    {
        return cls.addStaticProperty(name, [value = std::move(value)]()
        {
            return value;
        });
    }

    // luabridge cannot check the type of a plain LuaRef argument when the function is part of an overload set,
    // these argument types hold a LuaRef and check the lua type, they convert implicitly to `const LuaRef&`
    enum class LuaArgKind
    {
        Any,
        Table,
        Function,
        Number,
        String,
    };

    template <LuaArgKind Kind>
    struct LuaRefArg final
    {
        LuaRef ref;

        operator const LuaRef&() const noexcept
        {
            return ref;
        }

        const LuaRef* operator->() const noexcept
        {
            return &ref;
        }
    };

    using LuaAnyArg = LuaRefArg<LuaArgKind::Any>;
    using LuaTableRefArg = LuaRefArg<LuaArgKind::Table>;
    using LuaFunctionArg = LuaRefArg<LuaArgKind::Function>;
} // namespace darmok

namespace luabridge
{
    template <darmok::LuaArgKind Kind>
    struct Stack<darmok::LuaRefArg<Kind>>
    {
        using Arg = darmok::LuaRefArg<Kind>;

        [[nodiscard]] static Result push(lua_State* L, const Arg& arg)
        {
            arg.ref.push(L);
            return {};
        }

        [[nodiscard]] static TypeResult<Arg> get(lua_State* L, int index)
        {
            if(!isInstance(L, index))
            {
                return makeErrorCode(ErrorCode::InvalidTypeCast);
            }
            return Arg{LuaRef::fromStack(L, index)};
        }

        [[nodiscard]] static bool isInstance(lua_State* L, int index)
        {
            auto const type = lua_type(L, index);
            switch(Kind)
            {
            case darmok::LuaArgKind::Any:
                return true;
            case darmok::LuaArgKind::Table:
                return type == LUA_TTABLE;
            case darmok::LuaArgKind::Function:
                return type == LUA_TFUNCTION;
            case darmok::LuaArgKind::Number:
                return type == LUA_TNUMBER;
            case darmok::LuaArgKind::String:
                return type == LUA_TSTRING;
            }
            return false;
        }
    };
} // namespace luabridge
