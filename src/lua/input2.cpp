#include <utility>

#include "lua/input.hpp"
#include "lua/utils.hpp"
#include <cstdint>
#include <darmok/expected.hpp>
#include <darmok/input.hpp>
#include <darmok/optional_ref.hpp>
#include <entt/core/type_info.hpp>
#include <memory>
#include <optional>

namespace darmok
{
    LuaInputEventListener::LuaInputEventListener(const LuaRef& dlg) noexcept
        : _delegate{dlg, "on_input_event", "input event listener: "}
    {
    }

    expected<void, std::string> LuaInputEventListener::onInputEvent(const std::string& tag) noexcept
    {
        return _delegate.tryRun(tag);
    }

    const LuaDelegate& LuaInputEventListener::getDelegate() const
    {
        return _delegate;
    }

    LuaInputEventListenerFilter::LuaInputEventListenerFilter(const LuaRef& obj, std::optional<std::string> tag) noexcept
        : _obj(LuaUtils::mainRef(obj)), _type(entt::type_hash<LuaInputEventListener>::value()), _tag(std::move(tag))
    {
    }

    bool LuaInputEventListenerFilter::operator()(const std::string& tag, const IInputEventListener& listener) const noexcept
    {
        if(listener.getInputEventListenerType() != _type)
        {
            return false;
        }
        if(_tag && tag != _tag)
        {
            return false;
        }
        return static_cast<const LuaInputEventListener&>(listener).getDelegate() == _obj;
    }

    OptionalRef<Gamepad>::std_t LuaInput::getGamepad(Input& input, uint8_t num)
    {
        return input.getGamepad(num);
    }

    void LuaInput::addListener(Input& input, const std::string& tag, const LuaRef& evObj, const LuaRef& listenerObj)
    {
        auto const evs = readEvents(evObj);
        if(evs.empty())
        {
            throw LuaError{"could not parse events"};
        }
        auto listener = std::make_unique<LuaInputEventListener>(listenerObj);
        if(listener->getDelegate())
        {
            input.addListener(tag, evs, std::move(listener));
        }
    }

    bool LuaInput::removeListener1(Input& input, const std::string& tag, const LuaAnyArg& listener)
    {
        return input.removeListeners(LuaInputEventListenerFilter(listener.ref, tag)) > 0;
    }

    bool LuaInput::removeListener2(Input& input, const LuaAnyArg& listener)
    {
        return input.removeListeners(LuaInputEventListenerFilter(listener.ref)) > 0;
    }

    bool LuaInput::checkEvent(const Input& input, const LuaRef& val)
    {
        auto ev = readEvent(val);
        if(!ev)
        {
            return false;
        }
        return input.checkEvent(*ev);
    }

    bool LuaInput::checkEvents(const Input& input, const LuaTableRefArg& evs)
    {
        auto const size = evs.ref.length();
        for(auto i = 1; std::cmp_less_equal(i, size); ++i)
        {
            if(checkEvent(input, LuaRef{evs.ref[i]}))
            {
                return true;
            }
        }
        return false;
    }

    float LuaInput::getAxis(const Input& input, const LuaRef& negObj, const LuaRef& posObj)
    {
        auto const neg = readDirs(negObj);
        auto const pos = readDirs(posObj);
        return input.getAxis(neg, pos);
    }

    InputEvents LuaInput::readEvents(const LuaRef& val)
    {
        InputEvents evs;
        if(val.isTable())
        {
            auto const& tab = val;
            auto const size = tab.length();
            for(auto i = 1; std::cmp_less_equal(i, size); ++i)
            {
                auto ev = readEvent(LuaRef{tab[i]});
                if(ev)
                {
                    evs.push_back(*ev);
                }
            }
        }
        else
        {
            auto ev = readEvent(val);
            if(ev)
            {
                evs.push_back(*ev);
            }
        }
        return evs;
    }

    std::optional<InputEvent> LuaInput::readEvent(const LuaRef& val)
    {
        if(val.isString())
        {
            if(auto ev = Input::readEvent(val.unsafe_cast<std::string>()))
            {
                return *ev;
            }
        }
        if(auto kbEv = LuaKeyboard::readEvent(val))
        {
            InputEvent ev;
            *ev.mutable_keyboard() = *std::move(kbEv);
            return ev;
        }
        if(auto mouseEv = LuaMouse::readEvent(val))
        {
            InputEvent ev;
            *ev.mutable_mouse() = std::move(mouseEv).value();
            return ev;
        }
        if(auto gpEv = LuaGamepad::readButtonEvent(val))
        {
            InputEvent ev;
            *ev.mutable_gamepad() = std::move(gpEv).value();
            return ev;
        }
        if(auto stickEv = LuaGamepad::readStickEvent(val))
        {
            InputEvent ev;
            *ev.mutable_gamepad_stick() = std::move(stickEv).value();
            return ev;
        }
        return std::nullopt;
    }

    std::optional<InputDirType> LuaInput::readDirType(const LuaRef& val)
    {
        if(val.isString())
        {
            return Input::readDirType(val.unsafe_cast<std::string>());
        }
        return std::nullopt;
    }

    std::optional<InputDir> LuaInput::readDir(const LuaRef& val)
    {
        if(val.isString())
        {
            if(auto dir = Input::readDir(val.unsafe_cast<std::string>()))
            {
                return *dir;
            }
        }
        if(auto mouseDir = LuaMouse::readDir(val))
        {
            InputDir dir;
            *dir.mutable_mouse() = *std::move(mouseDir);
            return dir;
        }
        if(auto gpDir = LuaGamepad::readDir(val))
        {
            InputDir dir;
            *dir.mutable_gamepad() = std::move(gpDir).value();
            return dir;
        }
        if(auto ev = readEvent(val))
        {
            InputDir dir;
            *dir.mutable_event() = std::move(ev).value();
            return dir;
        }
        return std::nullopt;
    }

    InputDirs LuaInput::readDirs(const LuaRef& val)
    {
        InputDirs dirs;
        if(val.isTable())
        {
            auto const& tab = val;
            auto const size = tab.length();
            for(auto i = 1; std::cmp_less_equal(i, size); ++i)
            {
                auto dir = readDir(LuaRef{tab[i]});
                if(dir)
                {
                    dirs.push_back(*dir);
                }
            }
        }
        else
        {
            auto dir = readDir(val);
            if(dir)
            {
                dirs.push_back(*dir);
            }
        }
        return dirs;
    }

    void LuaInput::bind(lua_State* L)
    {
        LuaKeyboard::bind(L);
        LuaMouse::bind(L);
        LuaGamepad::bind(L);

        LuaUtils::newEnum<InputDirType>(L, "InputDirType", true, "Dir");

        auto cls = luabridge::getGlobalNamespace(L).beginClass<Input>("Input", luaClassOptions);
        cls.addProperty("keyboard", [](Input& input)
        {
            return &input.getKeyboard();
        });
        cls.addProperty("mouse", [](Input& input)
        {
            return &input.getMouse();
        });
        // "gamepads" is not exposed
        luaAdd(cls, "get_gamepad", &LuaInput::getGamepad);
        luaAdd(cls, "get_axis", &LuaInput::getAxis);
        luaAdd(cls, "check_event", &LuaInput::checkEvent);
        luaAdd(cls, "check_events", &LuaInput::checkEvents);
        luaAdd(cls, "add_listener", &LuaInput::addListener);
        luaAdd(cls, "remove_listener", &LuaInput::removeListener1, &LuaInput::removeListener2);
    }
} // namespace darmok
