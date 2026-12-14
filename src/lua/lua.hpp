#pragma once

extern "C"
{
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include <LuaBridge/LuaBridge.h>
#include <memory>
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

        template <typename T>
        struct LuaUnwrapShared
        {
            using Type = T;
        };

        template <typename T>
        struct LuaUnwrapShared<std::shared_ptr<T>>
        {
            using Type = T;
        };

        template <typename T, typename F>
        struct LuaSharedSelf
        {
            static F wrap(F func)
            {
                return func;
            }
        };

        template <typename T, typename R, typename... A>
        struct LuaSharedSelf<T, R (*)(const std::shared_ptr<T>&, A...)>
        {
            static auto wrap(R (*func)(const std::shared_ptr<T>&, A...))
            {
                return [func](T&, A... args, lua_State* L) -> R
                {
                    auto self = luabridge::Stack<std::shared_ptr<T>>::get(L, 1);
                    if(!self)
                    {
                        throw std::runtime_error{self.error().message()};
                    }
                    return func(*self, std::forward<A>(args)...);
                };
            }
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
                using Base = std::remove_cv_t<std::remove_pointer_t<std::remove_cvref_t<First>>>;
                return std::is_same_v<typename LuaUnwrapShared<Base>::Type, T>;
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
            cls.addFunction(name, detail::LuaSharedSelf<T, Fs>::wrap(funcs)...);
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

namespace luabridge
{
    namespace detail
    {
        // userdata that keeps a type erased shared_ptr, so that shared_ptr arguments can be
        // rebuilt without the class having to inherit from std::enable_shared_from_this
        class DarmokSharedUserdata final : public Userdata
        {
        public:
            DarmokSharedUserdata(std::shared_ptr<void> owner, void* ptr) noexcept
                : _owner{std::move(owner)}
            {
                m_p = ptr;
            }

            [[nodiscard]] const std::shared_ptr<void>& getOwner() const noexcept
            {
                return _owner;
            }

        private:
            std::shared_ptr<void> _owner;
        };

        template <typename T, bool MakeObjectConst>
        struct UserdataSharedHelper<std::shared_ptr<T>, MakeObjectConst>
        {
            using Type = std::remove_const_t<T>;

            static Result push(lua_State* L, const std::shared_ptr<T>& value)
            {
                if(!value)
                {
                    lua_pushnil(L);
                    return {};
                }
                auto* ud = new (lua_newuserdata_x<DarmokSharedUserdata>(L, sizeof(DarmokSharedUserdata)))
                    DarmokSharedUserdata(value, const_cast<Type*>(value.get()));
                if constexpr(MakeObjectConst)
                {
                    lua_rawgetp_x(L, LUA_REGISTRYINDEX, getConstRegistryKey<Type>());
                }
                else
                {
                    lua_rawgetp_x(L, LUA_REGISTRYINDEX, getClassRegistryKey<Type>());
                }
                if(!lua_istable(L, -1))
                {
                    lua_pop(L, 1);
                    ud->~DarmokSharedUserdata();
                    return makeErrorCode(ErrorCode::ClassNotRegistered);
                }
                lua_setmetatable(L, -2);
                return {};
            }

            static Result push(lua_State* L, T* /*value*/)
            {
                lua_pushnil(L);
                return makeErrorCode(ErrorCode::ClassNotRegistered);
            }
        };
    } // namespace detail

    // luabridge checks the class registry of `shared_ptr<T>` instead of `T` in Stack<shared_ptr<T>>::isInstance,
    // so overloads taking shared_ptr arguments would never match, push and get are custom
    template <typename T>
    struct Stack<std::shared_ptr<T>>
    {
        using IsUserdata = void;
        using Type = std::remove_const_t<T>;
        using ReturnType = TypeResult<std::shared_ptr<T>>;

        [[nodiscard]] static Result push(lua_State* L, const std::shared_ptr<T>& value)
        {
            return detail::UserdataSharedHelper<std::shared_ptr<T>, false>::push(L, value);
        }

        [[nodiscard]] static ReturnType get(lua_State* L, int index)
        {
            auto result = detail::Userdata::get<Type>(L, index, true);
            if (!result)
            {
                return result.error();
            }
            if (*result == nullptr)
            {
                return std::shared_ptr<T>{};
            }
            auto* ud = dynamic_cast<detail::DarmokSharedUserdata*>(
                static_cast<detail::Userdata*>(lua_touserdata(L, lua_absindex(L, index))));
            if (ud == nullptr)
            {
                // the object was not given to lua as a shared_ptr
                return makeErrorCode(ErrorCode::InvalidTypeCast);
            }
            return std::shared_ptr<T>(ud->getOwner(), *result);
        }

        [[nodiscard]] static bool isInstance(lua_State* L, int index)
        {
            return detail::Userdata::isInstance<Type>(L, index);
        }
    };

    template <typename T>
    struct Stack<const std::shared_ptr<T>&, std::enable_if_t<!std::is_array_v<const std::shared_ptr<T>&> && !StackConversion<std::shared_ptr<T>>::enabled>>
    {
        using IsUserdata = void;
        using ReturnType = TypeResult<std::shared_ptr<T>>;

        [[nodiscard]] static Result push(lua_State* L, const std::shared_ptr<T>& value)
        {
            return Stack<std::shared_ptr<T>>::push(L, value);
        }

        [[nodiscard]] static ReturnType get(lua_State* L, int index)
        {
            return Stack<std::shared_ptr<T>>::get(L, index);
        }

        [[nodiscard]] static bool isInstance(lua_State* L, int index)
        {
            return Stack<std::shared_ptr<T>>::isInstance(L, index);
        }
    };
} // namespace luabridge
