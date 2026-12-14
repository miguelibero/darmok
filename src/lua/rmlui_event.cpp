#include "lua/rmlui.hpp"

#include "detail/rmlui.hpp"
#include "lua/utils.hpp"
#include <RmlUi/Config/Config.h>
#include <RmlUi/Core/DataTypes.h>
#include <RmlUi/Core/DataVariable.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/ID.h>
#include <RmlUi/Core/Input.h>
#include <RmlUi/Core/Math.h>
#include <RmlUi/Core/Types.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <darmok/color_fwd.hpp>
#include <darmok/convert.hpp>
#include <darmok/optional_ref.hpp>
#include <exception>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <iterator>
#include <lua.h>
#include <string>
#include <vector>

namespace darmok
{
    Rml::DataVariableType LuaRmluiUtils::getDataVariableType(const LuaRef& obj)
    {
        if(!obj.isTable())
        {
            return Rml::DataVariableType::Scalar;
        }
        if(LuaUtils::isArray(obj))
        {
            return Rml::DataVariableType::Array;
        }
        return Rml::DataVariableType::Struct;
    }

    bool LuaRmluiUtils::setVariant(Rml::Variant& variant, const LuaRef& obj)
    {
        if(obj.isNil())
        {
            variant.Clear();
            return true;
        }
        if(obj.isBool())
        {
            variant = obj.unsafe_cast<bool>();
            return true;
        }
        if(obj.isNumber())
        {
            variant = obj.unsafe_cast<double>();
            return true;
        }
        if(obj.isString())
        {
            variant = obj.unsafe_cast<std::string>();
            return true;
        }
        if(obj.isUserdata())
        {
            if(obj.isInstance<glm::vec2>())
            {
                variant = convert<Rml::Vector2f>(obj.unsafe_cast<glm::vec2>());
                return true;
            }
            if(obj.isInstance<glm::vec3>())
            {
                variant = convert<Rml::Vector3f>(obj.unsafe_cast<glm::vec3>());
                return true;
            }
            if(obj.isInstance<glm::vec4>())
            {
                variant = convert<Rml::Vector4f>(obj.unsafe_cast<glm::vec4>());
                return true;
            }
            if(obj.isInstance<Color>())
            {
                variant = convert<Rml::Colourf>(obj.unsafe_cast<Color>());
                return true;
            }
        }
        return false;
    }

    LuaRef LuaRmluiUtils::getVariant(lua_State* L, const Rml::Variant& variant)
    {
        switch(variant.GetType())
        {
        case Rml::Variant::BOOL:
            return LuaRef{L, variant.Get<bool>()};
        case Rml::Variant::BYTE:
            return LuaRef{L, static_cast<int>(variant.Get<uint8_t>())};
        case Rml::Variant::CHAR:
            return LuaRef{L, static_cast<int>(variant.Get<char>())};
        case Rml::Variant::FLOAT:
            return LuaRef{L, variant.Get<float>()};
        case Rml::Variant::DOUBLE:
            return LuaRef{L, variant.Get<double>()};
        case Rml::Variant::INT:
            return LuaRef{L, variant.Get<int>()};
        case Rml::Variant::INT64:
            return LuaRef{L, static_cast<double>(variant.Get<int64_t>())};
        case Rml::Variant::UINT:
            return LuaRef{L, variant.Get<unsigned int>()};
        case Rml::Variant::UINT64:
            return LuaRef{L, static_cast<double>(variant.Get<uint64_t>())};
        case Rml::Variant::STRING:
            return LuaRef{L, variant.Get<Rml::String>()};
        case Rml::Variant::VECTOR2:
            return LuaRef{L, convert<glm::vec2>(variant.Get<Rml::Vector2f>())};
        case Rml::Variant::VECTOR3:
            return LuaRef{L, convert<glm::vec3>(variant.Get<Rml::Vector3f>())};
        case Rml::Variant::VECTOR4:
            return LuaRef{L, convert<glm::vec4>(variant.Get<Rml::Vector4f>())};
        case Rml::Variant::COLOURF:
            return LuaRef{L, convert<Color>(variant.Get<Rml::Colourf>())};
        case Rml::Variant::COLOURB:
            return LuaRef{L, convert<Color>(variant.Get<Rml::Colourb>())};
        default:
            return LuaRef{L};
        }
        /*
        * TODO: check what to do with these
            SCRIPTINTERFACE = 'p',
            TRANSFORMPTR = 't',
            TRANSITIONLIST = 'T',
            ANIMATIONLIST = 'A',
            DECORATORSPTR = 'D',
            FONTEFFECTSPTR = 'F',
        */
    }

    void LuaRmluiUtils::getVariantList(lua_State* L, std::vector<LuaRef>& objs, const Rml::VariantList& variants)
    {
        for(const auto& variant : variants)
        {
            objs.emplace_back(getVariant(L, variant));
        }
    }

    std::string LuaRmluiUtils::keyToString(const LuaRef& key)
    {
        if(key.isString())
        {
            return key.unsafe_cast<std::string>();
        }
        auto* L = key.state();
        key.push(L);
        std::string result;
        if(key.isNumber())
        {
            if(auto const* str = lua_tostring(L, -1))
            {
                result = str;
            }
        }
        lua_pop(L, 1);
        return result;
    }

    LuaRef LuaRmluiUtils::callFunction(const LuaRef& func, const std::vector<LuaRef>& args)
    {
        auto* L = func.state();
        auto const handler = LuaUtils::createErrorHandler(L);
        auto const base = lua_gettop(L);
        handler.push(L);
        func.push(L);
        for(auto const& arg : args)
        {
            arg.push(L);
        }
        if(lua_pcall(L, static_cast<int>(args.size()), 1, base + 1) != LUA_OK)
        {
            std::string err = "unknown error";
            if(auto const* msg = lua_tostring(L, -1))
            {
                err = msg;
            }
            lua_settop(L, base);
            throw LuaError{err};
        }
        auto result = LuaRef::fromStack(L);
        lua_settop(L, base);
        return result;
    }

    LuaRef LuaRmluiUtils::createEnvironment(lua_State* L, const LuaRef& parent)
    {
        auto env = luabridge::newTable(L);
        auto meta = luabridge::newTable(L);
        meta["__index"] = parent;
        env.push(L);
        meta.push(L);
        lua_setmetatable(L, -2);
        lua_pop(L, 1);
        return env;
    }

    LuaRmluiVariableDefinition::LuaRmluiVariableDefinition(const LuaRef& table, Rml::DataVariableType type) noexcept
        : Rml::VariableDefinition{type}, _table{LuaUtils::mainRef(table)}
    {
    }

    LuaRef LuaRmluiVariableDefinition::nilObject() const
    {
        return LuaRef{_table.state()};
    }

    namespace
    {
        LuaRef getTableItem(const LuaRef& tab, const LuaRmluiVariableDefinition::TableKey& key)
        {
            return std::visit([&tab](const auto& k) -> LuaRef
            {
                return tab[k];
            }, key);
        }

        void setTableItem(LuaRef& tab, const LuaRmluiVariableDefinition::TableKey& key, const LuaRef& value)
        {
            std::visit([&tab, &value](const auto& k)
            {
                tab[k] = value;
            }, key);
        }
    } // namespace

    LuaRef LuaRmluiVariableDefinition::getTableValue(const AbsTableKey& key) const
    {
        LuaRef tab = _table;
        for(size_t i = 0; i < key.size(); ++i)
        {
            auto const elm = getTableItem(tab, key[i]);
            if(elm.isTable())
            {
                tab = elm;
            }
            else if(i == key.size() - 1)
            {
                return elm;
            }
            else
            {
                return nilObject();
            }
        }
        return tab;
    }

    OptionalRef<const LuaRmluiVariableDefinition::AbsTableKey> LuaRmluiVariableDefinition::getPointerKey(void* ptr) const
    {
        // pointers are the key index + 1, so that the first key is not a null pointer
        auto const value = reinterpret_cast<intptr_t>(ptr);
        if(value <= 0 || static_cast<size_t>(value) > _keys.size())
        {
            return nullptr;
        }
        return _keys[static_cast<size_t>(value) - 1];
    }

    void* LuaRmluiVariableDefinition::getKeyPointer(const AbsTableKey& key)
    {
        auto const itr = std::ranges::find(_keys, key);
        int index = 0;
        if(itr != _keys.end())
        {
            index = static_cast<int>(std::distance(_keys.begin(), itr));
        }
        else
        {
            index = static_cast<int>(_keys.size());
            _keys.emplace_back(key);
        }
        return reinterpret_cast<void*>(static_cast<intptr_t>(index) + 1);
    }

    LuaRef LuaRmluiVariableDefinition::getPointerObject(void* ptr) const
    {
        if(auto const key = getPointerKey(ptr))
        {
            return getTableValue(*key);
        }
        return nilObject();
    }

    bool LuaRmluiVariableDefinition::Get(void* ptr, Rml::Variant& variant) noexcept
    {
        try
        {
            auto const obj = getPointerObject(ptr);
            return LuaRmluiUtils::setVariant(variant, obj);
        }
        catch(const std::exception& ex)
        {
            LuaUtils::logError("getting rmlui data variable", ex);
            return false;
        }
    }

    bool LuaRmluiVariableDefinition::Set(void* ptr, const Rml::Variant& variant)
    {
        // convert the value and write it to the table, a copy of the object would be lost
        auto const key = getPointerKey(ptr);
        if(!key || key->empty())
        {
            return false;
        }
        auto const obj = LuaRmluiUtils::getVariant(_table.state(), variant);
        LuaRef tab = _table;
        for(size_t i = 0; i + 1 < key->size(); ++i)
        {
            LuaRef const elm = getTableItem(tab, (*key)[i]);
            if(!elm.isTable())
            {
                return false;
            }
            tab = elm;
        }
        setTableItem(tab, key->back(), obj);
        return true;
    }

    int LuaRmluiVariableDefinition::Size(void* ptr) noexcept
    {
        try
        {
            auto const obj = getPointerObject(ptr);
            if(!obj.isTable())
            {
                return 0;
            }
            return static_cast<int>(obj.length());
        }
        catch(const std::exception& ex)
        {
            LuaUtils::logError("getting rmlui data variable size", ex);
            return 0;
        }
    }

    Rml::DataVariable LuaRmluiVariableDefinition::Child(void* ptr, const Rml::DataAddressEntry& address) noexcept
    {
        auto const key = getPointerKey(ptr);
        if(!key)
        {
            return {};
        }
        AbsTableKey childKey = *key;
        if(address.index < 0)
        {
            childKey.emplace_back(address.name);
        }
        else
        {
            childKey.emplace_back(address.index + 1);
        }
        auto* childPtr = getKeyPointer(childKey);
        return Rml::DataVariable{this, childPtr};
    }

    glm::vec2 LuaRmluiEvent::getUnprojectedMouseScreenPosition(const Rml::Event& ev)
    {
        return convert<glm::vec2>(ev.GetUnprojectedMouseScreenPos());
    }

    LuaRef LuaRmluiEvent::getParameters(const Rml::Event& ev, lua_State* L)
    {
        const auto& params = ev.GetParameters();
        auto tab = luabridge::newTable(L);
        for(const auto& elm : params)
        {
            std::string const key = elm.first;
            tab[key] = LuaRmluiUtils::getVariant(L, elm.second);
        }
        return tab;
    }

    LuaRef LuaRmluiEvent::getParameter(const Rml::Event& ev, const std::string& key, lua_State* L)
    {
        const auto& params = ev.GetParameters();
        auto const itr = params.find(key);
        if(itr == params.end())
        {
            return LuaRef{L};
        }
        return LuaRmluiUtils::getVariant(L, itr->second);
    }

    std::string LuaRmluiEvent::toString(const Rml::Event& ev)
    {
        return "RmluiEvent(" + ev.GetType() + ")";
    }

    void LuaRmluiEvent::bind(lua_State* L)
    {
        LuaRmluiUtils::newEnum<Rml::EventPhase>(L, "RmluiEventPhase", {
                                                                          {"None", Rml::EventPhase::None},
                                                                          {"Capture", Rml::EventPhase::Capture},
                                                                          {"Target", Rml::EventPhase::Target},
                                                                          {"Bubble", Rml::EventPhase::Bubble},
                                                                      });

        LuaRmluiUtils::newEnum<Rml::Input::KeyIdentifier>(L, "RmluiKeyId", {
                                                                               {"UNKNOWN", Rml::Input::KeyIdentifier::KI_UNKNOWN},
                                                                               {"SPACE", Rml::Input::KeyIdentifier::KI_SPACE},

                                                                               {"0", Rml::Input::KeyIdentifier::KI_0},
                                                                               {"1", Rml::Input::KeyIdentifier::KI_1},
                                                                               {"2", Rml::Input::KeyIdentifier::KI_2},
                                                                               {"3", Rml::Input::KeyIdentifier::KI_3},
                                                                               {"4", Rml::Input::KeyIdentifier::KI_4},
                                                                               {"5", Rml::Input::KeyIdentifier::KI_5},
                                                                               {"6", Rml::Input::KeyIdentifier::KI_6},
                                                                               {"7", Rml::Input::KeyIdentifier::KI_7},
                                                                               {"8", Rml::Input::KeyIdentifier::KI_8},
                                                                               {"9", Rml::Input::KeyIdentifier::KI_9},

                                                                               {"A", Rml::Input::KeyIdentifier::KI_A},
                                                                               {"B", Rml::Input::KeyIdentifier::KI_B},
                                                                               {"C", Rml::Input::KeyIdentifier::KI_C},
                                                                               {"D", Rml::Input::KeyIdentifier::KI_D},
                                                                               {"E", Rml::Input::KeyIdentifier::KI_E},
                                                                               {"F", Rml::Input::KeyIdentifier::KI_F},
                                                                               {"G", Rml::Input::KeyIdentifier::KI_G},
                                                                               {"H", Rml::Input::KeyIdentifier::KI_H},
                                                                               {"I", Rml::Input::KeyIdentifier::KI_I},
                                                                               {"J", Rml::Input::KeyIdentifier::KI_J},
                                                                               {"K", Rml::Input::KeyIdentifier::KI_K},
                                                                               {"L", Rml::Input::KeyIdentifier::KI_L},
                                                                               {"M", Rml::Input::KeyIdentifier::KI_M},
                                                                               {"N", Rml::Input::KeyIdentifier::KI_N},
                                                                               {"O", Rml::Input::KeyIdentifier::KI_O},
                                                                               {"P", Rml::Input::KeyIdentifier::KI_P},
                                                                               {"Q", Rml::Input::KeyIdentifier::KI_Q},
                                                                               {"R", Rml::Input::KeyIdentifier::KI_R},
                                                                               {"S", Rml::Input::KeyIdentifier::KI_S},
                                                                               {"T", Rml::Input::KeyIdentifier::KI_T},
                                                                               {"U", Rml::Input::KeyIdentifier::KI_U},
                                                                               {"V", Rml::Input::KeyIdentifier::KI_V},
                                                                               {"W", Rml::Input::KeyIdentifier::KI_W},
                                                                               {"X", Rml::Input::KeyIdentifier::KI_X},
                                                                               {"Y", Rml::Input::KeyIdentifier::KI_Y},
                                                                               {"Z", Rml::Input::KeyIdentifier::KI_Z},

                                                                               {"OEM_1", Rml::Input::KeyIdentifier::KI_OEM_1},
                                                                               {"OEM_PLUS", Rml::Input::KeyIdentifier::KI_OEM_PLUS},
                                                                               {"OEM_COMMA", Rml::Input::KeyIdentifier::KI_OEM_COMMA},
                                                                               {"OEM_MINUS", Rml::Input::KeyIdentifier::KI_OEM_MINUS},
                                                                               {"OEM_PERIOD", Rml::Input::KeyIdentifier::KI_OEM_PERIOD},
                                                                               {"OEM_2", Rml::Input::KeyIdentifier::KI_OEM_2},
                                                                               {"OEM_3", Rml::Input::KeyIdentifier::KI_OEM_3},

                                                                               {"OEM_4", Rml::Input::KeyIdentifier::KI_OEM_4},
                                                                               {"OEM_5", Rml::Input::KeyIdentifier::KI_OEM_5},
                                                                               {"OEM_6", Rml::Input::KeyIdentifier::KI_OEM_6},
                                                                               {"OEM_7", Rml::Input::KeyIdentifier::KI_OEM_7},

                                                                               {"OEM_102", Rml::Input::KeyIdentifier::KI_OEM_102},

                                                                               {"NUMPAD0", Rml::Input::KeyIdentifier::KI_NUMPAD0},
                                                                               {"NUMPAD1", Rml::Input::KeyIdentifier::KI_NUMPAD1},
                                                                               {"NUMPAD2", Rml::Input::KeyIdentifier::KI_NUMPAD2},
                                                                               {"NUMPAD3", Rml::Input::KeyIdentifier::KI_NUMPAD3},
                                                                               {"NUMPAD4", Rml::Input::KeyIdentifier::KI_NUMPAD4},
                                                                               {"NUMPAD5", Rml::Input::KeyIdentifier::KI_NUMPAD5},
                                                                               {"NUMPAD6", Rml::Input::KeyIdentifier::KI_NUMPAD6},
                                                                               {"NUMPAD7", Rml::Input::KeyIdentifier::KI_NUMPAD7},
                                                                               {"NUMPAD8", Rml::Input::KeyIdentifier::KI_NUMPAD8},
                                                                               {"NUMPAD9", Rml::Input::KeyIdentifier::KI_NUMPAD9},
                                                                               {"NUMPADENTER", Rml::Input::KeyIdentifier::KI_NUMPADENTER},
                                                                               {"MULTIPLY", Rml::Input::KeyIdentifier::KI_MULTIPLY},
                                                                               {"ADD", Rml::Input::KeyIdentifier::KI_ADD},
                                                                               {"SEPARATOR", Rml::Input::KeyIdentifier::KI_SEPARATOR},
                                                                               {"SUBTRACT", Rml::Input::KeyIdentifier::KI_SUBTRACT},
                                                                               {"DECIMAL", Rml::Input::KeyIdentifier::KI_DECIMAL},
                                                                               {"DIVIDE", Rml::Input::KeyIdentifier::KI_DIVIDE},

                                                                               {"OEM_NEC_EQUAL", Rml::Input::KeyIdentifier::KI_OEM_NEC_EQUAL},

                                                                               {"BACK", Rml::Input::KeyIdentifier::KI_BACK},
                                                                               {"TAB", Rml::Input::KeyIdentifier::KI_TAB},

                                                                               {"CLEAR", Rml::Input::KeyIdentifier::KI_CLEAR},
                                                                               {"RETURN", Rml::Input::KeyIdentifier::KI_RETURN},

                                                                               {"PAUSE", Rml::Input::KeyIdentifier::KI_PAUSE},
                                                                               {"CAPITAL", Rml::Input::KeyIdentifier::KI_CAPITAL},

                                                                               {"KANA", Rml::Input::KeyIdentifier::KI_KANA},
                                                                               {"HANGUL", Rml::Input::KeyIdentifier::KI_HANGUL},
                                                                               {"JUNJA", Rml::Input::KeyIdentifier::KI_JUNJA},
                                                                               {"FINAL", Rml::Input::KeyIdentifier::KI_FINAL},
                                                                               {"HANJA", Rml::Input::KeyIdentifier::KI_HANJA},
                                                                               {"KANJI", Rml::Input::KeyIdentifier::KI_KANJI},

                                                                               {"ESCAPE", Rml::Input::KeyIdentifier::KI_ESCAPE},

                                                                               {"CONVERT", Rml::Input::KeyIdentifier::KI_CONVERT},
                                                                               {"NONCONVERT", Rml::Input::KeyIdentifier::KI_NONCONVERT},
                                                                               {"ACCEPT", Rml::Input::KeyIdentifier::KI_ACCEPT},
                                                                               {"MODECHANGE", Rml::Input::KeyIdentifier::KI_MODECHANGE},

                                                                               {"PRIOR", Rml::Input::KeyIdentifier::KI_PRIOR},
                                                                               {"NEXT", Rml::Input::KeyIdentifier::KI_NEXT},
                                                                               {"END", Rml::Input::KeyIdentifier::KI_END},
                                                                               {"HOME", Rml::Input::KeyIdentifier::KI_HOME},
                                                                               {"LEFT", Rml::Input::KeyIdentifier::KI_LEFT},
                                                                               {"UP", Rml::Input::KeyIdentifier::KI_UP},
                                                                               {"RIGHT", Rml::Input::KeyIdentifier::KI_RIGHT},
                                                                               {"DOWN", Rml::Input::KeyIdentifier::KI_DOWN},
                                                                               {"SELECT", Rml::Input::KeyIdentifier::KI_SELECT},
                                                                               {"PRINT", Rml::Input::KeyIdentifier::KI_PRINT},
                                                                               {"EXECUTE", Rml::Input::KeyIdentifier::KI_EXECUTE},
                                                                               {"SNAPSHOT", Rml::Input::KeyIdentifier::KI_SNAPSHOT},
                                                                               {"INSERT", Rml::Input::KeyIdentifier::KI_INSERT},
                                                                               {"DELETE", Rml::Input::KeyIdentifier::KI_DELETE},
                                                                               {"HELP", Rml::Input::KeyIdentifier::KI_HELP},

                                                                               {"LWIN", Rml::Input::KeyIdentifier::KI_LWIN},
                                                                               {"RWIN", Rml::Input::KeyIdentifier::KI_RWIN},
                                                                               {"APPS", Rml::Input::KeyIdentifier::KI_APPS},

                                                                               {"POWER", Rml::Input::KeyIdentifier::KI_POWER},
                                                                               {"SLEEP", Rml::Input::KeyIdentifier::KI_SLEEP},
                                                                               {"WAKE", Rml::Input::KeyIdentifier::KI_WAKE},

                                                                               {"F1", Rml::Input::KeyIdentifier::KI_F1},
                                                                               {"F2", Rml::Input::KeyIdentifier::KI_F2},
                                                                               {"F3", Rml::Input::KeyIdentifier::KI_F3},
                                                                               {"F4", Rml::Input::KeyIdentifier::KI_F4},
                                                                               {"F5", Rml::Input::KeyIdentifier::KI_F5},
                                                                               {"F6", Rml::Input::KeyIdentifier::KI_F6},
                                                                               {"F7", Rml::Input::KeyIdentifier::KI_F7},
                                                                               {"F8", Rml::Input::KeyIdentifier::KI_F8},
                                                                               {"F9", Rml::Input::KeyIdentifier::KI_F9},
                                                                               {"F10", Rml::Input::KeyIdentifier::KI_F10},
                                                                               {"F11", Rml::Input::KeyIdentifier::KI_F11},
                                                                               {"F12", Rml::Input::KeyIdentifier::KI_F12},
                                                                               {"F13", Rml::Input::KeyIdentifier::KI_F13},
                                                                               {"F14", Rml::Input::KeyIdentifier::KI_F14},
                                                                               {"F15", Rml::Input::KeyIdentifier::KI_F15},
                                                                               {"F16", Rml::Input::KeyIdentifier::KI_F16},
                                                                               {"F17", Rml::Input::KeyIdentifier::KI_F17},
                                                                               {"F18", Rml::Input::KeyIdentifier::KI_F18},
                                                                               {"F19", Rml::Input::KeyIdentifier::KI_F19},
                                                                               {"F20", Rml::Input::KeyIdentifier::KI_F20},
                                                                               {"F21", Rml::Input::KeyIdentifier::KI_F21},
                                                                               {"F22", Rml::Input::KeyIdentifier::KI_F22},
                                                                               {"F23", Rml::Input::KeyIdentifier::KI_F23},
                                                                               {"F24", Rml::Input::KeyIdentifier::KI_F24},

                                                                               {"NUMLOCK", Rml::Input::KeyIdentifier::KI_NUMLOCK},
                                                                               {"SCROLL", Rml::Input::KeyIdentifier::KI_SCROLL},

                                                                               {"OEM_FJ_JISHO", Rml::Input::KeyIdentifier::KI_OEM_FJ_JISHO},
                                                                               {"OEM_FJ_MASSHOU", Rml::Input::KeyIdentifier::KI_OEM_FJ_MASSHOU},
                                                                               {"OEM_FJ_TOUROKU", Rml::Input::KeyIdentifier::KI_OEM_FJ_TOUROKU},
                                                                               {"OEM_FJ_LOYA", Rml::Input::KeyIdentifier::KI_OEM_FJ_LOYA},
                                                                               {"OEM_FJ_ROYA", Rml::Input::KeyIdentifier::KI_OEM_FJ_ROYA},

                                                                               {"LSHIFT", Rml::Input::KeyIdentifier::KI_LSHIFT},
                                                                               {"RSHIFT", Rml::Input::KeyIdentifier::KI_RSHIFT},
                                                                               {"LCONTROL", Rml::Input::KeyIdentifier::KI_LCONTROL},
                                                                               {"RCONTROL", Rml::Input::KeyIdentifier::KI_RCONTROL},
                                                                               {"LMENU", Rml::Input::KeyIdentifier::KI_LMENU},
                                                                               {"RMENU", Rml::Input::KeyIdentifier::KI_RMENU},

                                                                               {"BROWSER_BACK", Rml::Input::KeyIdentifier::KI_BROWSER_BACK},
                                                                               {"BROWSER_FORWARD", Rml::Input::KeyIdentifier::KI_BROWSER_FORWARD},
                                                                               {"BROWSER_REFRESH", Rml::Input::KeyIdentifier::KI_BROWSER_REFRESH},
                                                                               {"BROWSER_STOP", Rml::Input::KeyIdentifier::KI_BROWSER_STOP},
                                                                               {"BROWSER_SEARCH", Rml::Input::KeyIdentifier::KI_BROWSER_SEARCH},
                                                                               {"BROWSER_FAVORITES", Rml::Input::KeyIdentifier::KI_BROWSER_FAVORITES},
                                                                               {"BROWSER_HOME", Rml::Input::KeyIdentifier::KI_BROWSER_HOME},

                                                                               {"VOLUME_MUTE", Rml::Input::KeyIdentifier::KI_VOLUME_MUTE},
                                                                               {"VOLUME_DOWN", Rml::Input::KeyIdentifier::KI_VOLUME_DOWN},
                                                                               {"VOLUME_UP", Rml::Input::KeyIdentifier::KI_VOLUME_UP},
                                                                               {"MEDIA_NEXT_TRACK", Rml::Input::KeyIdentifier::KI_MEDIA_NEXT_TRACK},
                                                                               {"MEDIA_PREV_TRACK", Rml::Input::KeyIdentifier::KI_MEDIA_PREV_TRACK},
                                                                               {"MEDIA_STOP", Rml::Input::KeyIdentifier::KI_MEDIA_STOP},
                                                                               {"MEDIA_PLAY_PAUSE", Rml::Input::KeyIdentifier::KI_MEDIA_PLAY_PAUSE},
                                                                               {"LAUNCH_MAIL", Rml::Input::KeyIdentifier::KI_LAUNCH_MAIL},
                                                                               {"LAUNCH_MEDIA_SELECT", Rml::Input::KeyIdentifier::KI_LAUNCH_MEDIA_SELECT},
                                                                               {"LAUNCH_APP1", Rml::Input::KeyIdentifier::KI_LAUNCH_APP1},
                                                                               {"LAUNCH_APP2", Rml::Input::KeyIdentifier::KI_LAUNCH_APP2},

                                                                               {"OEM_AX", Rml::Input::KeyIdentifier::KI_OEM_AX},
                                                                               {"ICO_HELP", Rml::Input::KeyIdentifier::KI_ICO_HELP},
                                                                               {"ICO_00", Rml::Input::KeyIdentifier::KI_ICO_00},

                                                                               {"PROCESSKEY", Rml::Input::KeyIdentifier::KI_PROCESSKEY},

                                                                               {"ICO_CLEAR", Rml::Input::KeyIdentifier::KI_ICO_CLEAR},

                                                                               {"ATTN", Rml::Input::KeyIdentifier::KI_ATTN},
                                                                               {"CRSEL", Rml::Input::KeyIdentifier::KI_CRSEL},
                                                                               {"EXSEL", Rml::Input::KeyIdentifier::KI_EXSEL},
                                                                               {"EREOF", Rml::Input::KeyIdentifier::KI_EREOF},
                                                                               {"PLAY", Rml::Input::KeyIdentifier::KI_PLAY},
                                                                               {"ZOOM", Rml::Input::KeyIdentifier::KI_ZOOM},
                                                                               {"PA1", Rml::Input::KeyIdentifier::KI_PA1},
                                                                               {"OEM_CLEAR", Rml::Input::KeyIdentifier::KI_OEM_CLEAR},

                                                                               {"LMETA", Rml::Input::KeyIdentifier::KI_LMETA},
                                                                               {"RMETA", Rml::Input::KeyIdentifier::KI_RMETA},
                                                                           });

        LuaRmluiUtils::newEnum<Rml::EventId>(L, "RmluiEventId", {
                                                                    {"Invalid", Rml::EventId::Invalid},
                                                                    {"Mousedown", Rml::EventId::Mousedown},
                                                                    {"Mousescroll", Rml::EventId::Mousescroll},
                                                                    {"Mouseover", Rml::EventId::Mouseover},
                                                                    {"Mouseout", Rml::EventId::Mouseout},
                                                                    {"Focus", Rml::EventId::Focus},
                                                                    {"Blur", Rml::EventId::Blur},
                                                                    {"Keydown", Rml::EventId::Keydown},
                                                                    {"Keyup", Rml::EventId::Keyup},
                                                                    {"Textinput", Rml::EventId::Textinput},
                                                                    {"Mouseup", Rml::EventId::Mouseup},
                                                                    {"Click", Rml::EventId::Click},
                                                                    {"Dblclick", Rml::EventId::Dblclick},
                                                                    {"Load", Rml::EventId::Load},
                                                                    {"Unload", Rml::EventId::Unload},
                                                                    {"Show", Rml::EventId::Show},
                                                                    {"Hide", Rml::EventId::Hide},
                                                                    {"Mousemove", Rml::EventId::Mousemove},
                                                                    {"Dragmove", Rml::EventId::Dragmove},
                                                                    {"Drag", Rml::EventId::Drag},
                                                                    {"Dragstart", Rml::EventId::Dragstart},
                                                                    {"Dragover", Rml::EventId::Dragover},
                                                                    {"Dragdrop", Rml::EventId::Dragdrop},
                                                                    {"Dragout", Rml::EventId::Dragout},
                                                                    {"Dragend", Rml::EventId::Dragend},
                                                                    {"Handledrag", Rml::EventId::Handledrag},
                                                                    {"Resize", Rml::EventId::Resize},
                                                                    {"Scroll", Rml::EventId::Scroll},
                                                                    {"Animationend", Rml::EventId::Animationend},
                                                                    {"Transitionend", Rml::EventId::Transitionend},
                                                                    {"Change", Rml::EventId::Change},
                                                                    {"Submit", Rml::EventId::Submit},
                                                                    {"Tabchange", Rml::EventId::Tabchange},
                                                                    {"NumDefinedIds", Rml::EventId::NumDefinedIds},
                                                                    {"FirstCustomId", Rml::EventId::FirstCustomId},
                                                                    {"MaxNumIds", Rml::EventId::MaxNumIds},
                                                                });

        auto cls = luabridge::getGlobalNamespace(L).beginClass<Rml::Event>("RmluiEvent", luaClassOptions);
        cls.addProperty("phase", &Rml::Event::GetPhase, &Rml::Event::SetPhase);
        cls.addProperty("current_element", &Rml::Event::GetCurrentElement, &Rml::Event::SetCurrentElement);
        cls.addProperty("target_element", &Rml::Event::GetTargetElement);
        cls.addProperty("type", &Rml::Event::GetType);
        cls.addProperty("id", &Rml::Event::GetId);
        cls.addFunction("stop_propagation", &Rml::Event::StopPropagation);
        cls.addFunction("stop_immediate_propagation", &Rml::Event::StopImmediatePropagation);
        cls.addProperty("interruptible", &Rml::Event::IsInterruptible);
        cls.addProperty("propagating", &Rml::Event::IsPropagating);
        cls.addProperty("immediate_propagating", &Rml::Event::IsImmediatePropagating);
        cls.addProperty("unprojected_mouse_screen_position", &LuaRmluiEvent::getUnprojectedMouseScreenPosition);
        cls.addProperty("parameters", &LuaRmluiEvent::getParameters);
        luaAdd(cls, "get_parameter", &LuaRmluiEvent::getParameter);
        cls.addFunction("__tostring", &LuaRmluiEvent::toString);
    }

    LuaRmluiEventListener::LuaRmluiEventListener(const LuaRef& obj) noexcept
        : _delegate{LuaUtils::mainRef(obj), "on_rmlui_event", "rmlui event"}
    {
    }

    void LuaRmluiEventListener::ProcessEvent(Rml::Event& event) noexcept
    {
        // a lua error in a listener must not terminate the app from this noexcept function
        try
        {
            _delegate(&event);
        }
        catch(const std::exception& ex)
        {
            LuaUtils::logError("running rmlui event listener", ex);
        }
    }

    void LuaRmluiEventListener::OnDetach(Rml::Element* /*element*/) noexcept
    {
        delete this;
    }
} // namespace darmok
