#pragma once

#include <darmok/expected.hpp>
#include <darmok/lua.hpp>
#include <memory>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>

namespace darmok
{
    using LuaRef = luabridge::LuaRef;
    using LuaError = std::runtime_error;

    inline constexpr auto luaClassOptions = luabridge::extensibleClass | luabridge::allowOverridingMethods;

    /*
    template <typename C, typename T>
    concept IsLuaClass = requires(
        C& cls,
        void (T::*method)(),
        void (*staticMethod)(),
        int (T::*getter)() const,
        void (T::*setter)(int)) {
        cls.addFunction("test", method);
        cls.addStaticFunction("test", staticMethod);
        cls.addProperty("test", getter, setter);
        cls.endClass();
    };
    */

    template <typename C>
    concept IsLuaClass = requires(C& cls)
    {
        cls.endClass();
    };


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
        struct LuaFactoryTraits<R (*)(A...) noexcept> : LuaFactoryTraits<R (*)(A...)>
        {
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

    template <typename T, typename F>
    auto luaFactory(F&& func)
    {
        using Fn = std::decay_t<F>;
        return detail::LuaFactoryTraits<Fn>::template make<T>(Fn{std::forward<F>(func)});
    }

    template <typename T, typename... A>
    auto luaConstructor()
    {
        return [](void* ptr, A... args)
        {
            return new(ptr) T(std::forward<A>(args)...);
        };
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

        template <typename R>
        struct LuaExpectedResult
        {
            static constexpr bool value = false;
        };

        template <typename T, typename E>
        struct LuaExpectedResult<expected<T, E>>
        {
            static constexpr bool value = true;
            using Value = T;
        };

        template <typename E>
        [[noreturn]] void luaThrowExpected(const E& error)
        {
            throw std::runtime_error{error};
        }

        template <typename T, typename E>
        auto luaUnwrapExpected(expected<T, E>&& v)
        {
            if(!v)
            {
                luaThrowExpected(v.error());
            }
            if constexpr(std::is_void_v<T>)
            {
                return;
            }
            else if constexpr(requires { v->get(); } && std::is_lvalue_reference_v<decltype(v->get())>)
            {
                return &v->get();
            }
            else
            {
                return std::move(*v);
            }
        }

        // functions returning expected throw the error in lua instead
        template <typename F, typename = void>
        struct LuaUnwrapResult
        {
            static F wrap(F func)
            {
                return func;
            }
        };

        template <typename R, typename... A>
        struct LuaUnwrapResult<R (*)(A...), std::enable_if_t<LuaExpectedResult<R>::value>>
        {
            static auto wrap(R (*func)(A...))
            {
                return [func](A... args) -> decltype(luaUnwrapExpected(std::declval<R>()))
                {
                    return luaUnwrapExpected(func(std::forward<A>(args)...));
                };
            }
        };

        template <typename R, typename C, typename... A>
        struct LuaUnwrapResult<R (C::*)(A...), std::enable_if_t<LuaExpectedResult<R>::value>>
        {
            static auto wrap(R (C::*func)(A...))
            {
                return [func](C& self, A... args) -> decltype(luaUnwrapExpected(std::declval<R>()))
                {
                    return luaUnwrapExpected((self.*func)(std::forward<A>(args)...));
                };
            }
        };

        template <typename R, typename C, typename... A>
        struct LuaUnwrapResult<R (C::*)(A...) const, std::enable_if_t<LuaExpectedResult<R>::value>>
        {
            static auto wrap(R (C::*func)(A...) const)
            {
                return [func](const C& self, A... args) -> decltype(luaUnwrapExpected(std::declval<R>()))
                {
                    return luaUnwrapExpected((self.*func)(std::forward<A>(args)...));
                };
            }
        };

        template <typename T, typename F>
        auto luaWrapFunction(F func)
        {
            using Shared = LuaSharedSelf<T, F>;
            if constexpr(!std::is_same_v<decltype(Shared::wrap(func)), F>)
            {
                return Shared::wrap(func);
            }
            else
            {
                return LuaUnwrapResult<F>::wrap(func);
            }
        }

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

    // a method hides a static function with the same name, so methods are only added when all the overloads are methods
    template <typename C, typename F, typename... Fs>
        requires IsLuaClass<C>
    C& luaAddFunction(C& cls, const char* name, Fs... funcs)
    {
        if constexpr((detail::luaIsMethod<F, Fs>() && ...))
        {
            cls.addFunction(name, detail::luaWrapFunction<F>(funcs)...);
        }
        else
        {
            cls.addStaticFunction(name, detail::LuaUnwrapResult<Fs>::wrap(funcs)...);
        }
        return cls;
    }

    template <typename C, typename F, typename... Fs>
        requires IsLuaClass<C>
    C& luaAdd(C& cls, const char* name, F func, Fs... funcs)
    {
        if constexpr(std::is_member_object_pointer_v<F>)
        {
            cls.addProperty(name, func, func);
        }
        else
        {
            luaAddFunction(cls, name, func, funcs...);
        }
        return cls;
    }

    // member function pointer usable as property setter, luabridge requires setters to return void
    template <typename C, typename R, typename A>
    auto luaSetter(R (C::*func)(A))
    {
        return [func](C& self, A value)
        {
            (self.*func)(std::forward<A>(value));
        };
    }

    template <typename C, typename V>
        requires IsLuaClass<C>
    C& luaAddStaticValue(C& cls, const char* name, V value)
    {
        return cls.addStaticProperty(name, [value = std::move(value)]()
        {
            return value;
        });
    }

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
                auto* ud = new(lua_newuserdata_x<DarmokSharedUserdata>(L, sizeof(DarmokSharedUserdata)))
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

    // luabridge checks the registry of shared_ptr<T> instead of T in isInstance, so overloads would never match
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
            if(!result)
            {
                return result.error();
            }
            if(*result == nullptr)
            {
                return std::shared_ptr<T>{};
            }
            auto* ud = dynamic_cast<detail::DarmokSharedUserdata*>(
                static_cast<detail::Userdata*>(lua_touserdata(L, lua_absindex(L, index))));
            if(ud == nullptr)
            {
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
