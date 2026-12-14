#include "lua/scene_filter.hpp"
#include "lua/utils.hpp"
#include <darmok/scene_filter.hpp>

namespace darmok
{

    EntityFilter LuaEntityFilter::operatorOr(const EntityFilter& filter, const LuaRef& type) noexcept
    {
        if(type.isInstance<EntityFilter>())
        {
            return filter | type.unsafe_cast<EntityFilter>();
        }
        if(auto typeId = LuaUtils::getTypeId(type))
        {
            return filter | typeId.value();
        }
        return filter;
    }

    EntityFilter LuaEntityFilter::operatorAnd(const EntityFilter& filter, const LuaRef& type) noexcept
    {
        if(type.isInstance<EntityFilter>())
        {
            return filter & type.unsafe_cast<EntityFilter>();
        }
        if(auto typeId = LuaUtils::getTypeId(type))
        {
            return filter & typeId.value();
        }
        return EntityFilter({}, EntityFilterOperation::And);
    }

    EntityFilter LuaEntityFilter::operatorNot(const EntityFilter& filter) noexcept
    {
        return EntityFilter({filter}, EntityFilterOperation::Not);
    }

    EntityFilter LuaEntityFilter::create(const LuaRef& value)
    {
        if(value.isInstance<EntityFilter>())
        {
            return value.unsafe_cast<EntityFilter>();
        }
        if(value.isNil())
        {
            return EntityFilter();
        }
        if(value.isTable() && LuaUtils::isArray(value))
        {
            EntityFilter filter;
            auto const size = value.length();
            for(int i = 1; i <= size; ++i)
            {
                filter |= create(LuaRef{value[i]});
            }
            return filter;
        }
        if(auto typeId = LuaUtils::getTypeId(value))
        {
            return EntityFilter(typeId.value());
        }
        return {};
    }

    void LuaEntityFilter::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<EntityFilter>("EntityFilter", luaClassOptions);
        cls.addConstructor(luaFactory<EntityFilter>([]
        {
            return EntityFilter();
        }),
                           luaFactory<EntityFilter>([](const LuaAnyArg& value)
        {
            return LuaEntityFilter::create(value);
        }));
        cls.addFunction("__band", &LuaEntityFilter::operatorAnd);
        cls.addFunction("__bor", &LuaEntityFilter::operatorOr);
        cls.addFunction("__bnot", &LuaEntityFilter::operatorNot);
        luaAdd(cls, "filterAnd", &LuaEntityFilter::operatorAnd);
        luaAdd(cls, "filterOr", &LuaEntityFilter::operatorOr);
        luaAdd(cls, "filterNot", &LuaEntityFilter::operatorNot);
        cls.addFunction("__tostring", &EntityFilter::toString);
    }
} // namespace darmok
