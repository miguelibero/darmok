#include "lua/app.hpp"
#include "lua/scene.hpp"
#include "lua/utils.hpp"
#include <algorithm>
#include <darmok/expected.hpp>
#include <darmok/lua_script.hpp>
#include <darmok/scene.hpp>
#include <darmok/scene_fwd.hpp>
#include <memory>
#include <string_view>
#include <utility>

namespace darmok
{
    LuaScript::Definition LuaScript::createDefinition() noexcept
    {
        Definition def;
        def.set_content(R"(
function init()
end

function update(dt)
end

function shutdown()
end
)");
        return def;
    }

    LuaScript::LuaScript(std::string_view content) noexcept
        : _content{content}
    {
    }

    LuaScript::~LuaScript() noexcept = default;

    expected<void, std::string> LuaScript::load(const Definition& def) noexcept
    {
        _content = def.content();
        if(_entity)
        {
            return doInit();
        }
        return {};
    }

    expected<void, std::string> LuaScript::init(sol::state_view& lua, const LuaEntity& entity) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            sol::environment env{lua, sol::create, lua.globals()};
            env["entity"] = entity;
            auto const luaResult = lua.safe_script(_content, env, sol::script_pass_on_error);
            if(!luaResult.valid())
            {
                sol::error const err = luaResult;
                return unexpected<std::string>{err.what()};
            }
            _obj = luaResult;
            if(_obj.get_type() == sol::type::lua_nil)
            {
                _obj = env.as<sol::table>();
            }
            _entity = std::make_unique<LuaEntity>(entity);
            return doInit();
        });
    }

    expected<void, std::string> LuaScript::doInit() noexcept
    {
        auto initResult = LuaDelegate{_obj, "init", "lua script init"}.tryRun();
        if(!initResult)
        {
            return initResult;
        }
        _update = std::make_unique<LuaDelegate>(_obj, "update", "lua script update");
        return {};
    }

    expected<void, std::string> LuaScript::shutdown() noexcept
    {
        _update.reset();
        _entity.reset();
        auto result = LuaDelegate{_obj, "shutdown", "lua script shutdown"}.tryRun();
        _obj.reset();
        return result;
    }

    expected<void, std::string> LuaScript::update(float deltaTime) noexcept
    {
        if(!_update)
        {
            return {};
        }
        return _update->tryRun(deltaTime);
    }

    LuaScriptRunner::Definition LuaScriptRunner::createDefinition() noexcept
    {
        Definition def;
        return def;
    }

    LuaScriptRunner::LuaScriptRunner() noexcept = default;

    LuaScriptRunner::LuaScriptRunner(const sol::state_view& lua) noexcept
        : _luaView{lua}
    {
    }

    expected<void, std::string> LuaScriptRunner::init(Scene& scene, App& app) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(!_luaView)
            {
                _lua = createLuaState(app);
                _luaView = *_lua;
            }
            _scene = scene;
            auto appSceneResult = app.getOrAddComponent<SceneAppComponent>();
            if(!appSceneResult)
            {
                return unexpected{std::move(appSceneResult).error()};
            }
            auto const scenePtr = appSceneResult.value().get().getScene();
            if(scenePtr && &*scenePtr == &scene)
            {
                _scenePtr = scenePtr;
            }

            scene.onConstructComponent<LuaScript>().connect<&LuaScriptRunner::onScriptConstructed>(*this);
            scene.onDestroyComponent<LuaScript>().connect<&LuaScriptRunner::onScriptDestroyed>(*this);
            _entities.clear();
            for(auto const entity : _scene->getComponents<LuaScript>())
            {
                auto const comp = _scene->getComponent<LuaScript>(entity);
                auto result = comp->init(*_luaView, LuaEntity{entity, _scenePtr});
                if(!result)
                {
                    return result;
                }
                _entities.push_back(entity);
            }
            return {};
        });
    }

    expected<void, std::string> LuaScriptRunner::load(const Definition& /*def*/) noexcept
    {
        return {};
    }

    expected<void, std::string> LuaScriptRunner::shutdown() noexcept
    {
        if(_scene)
        {
            _scene->onConstructComponent<LuaScript>().disconnect<&LuaScriptRunner::onScriptConstructed>(*this);
            _scene->onDestroyComponent<LuaScript>().disconnect<&LuaScriptRunner::onScriptDestroyed>(*this);
            for(auto const entity : _entities)
            {
                if(auto const comp = _scene->getComponent<LuaScript>(entity))
                {
                    auto result = comp->shutdown();
                    if(!result)
                    {
                        return result;
                    }
                }
            }
            _scene.reset();
        }
        _entities.clear();
        _lua.reset();
        return {};
    }

    expected<void, std::string> LuaScriptRunner::onScriptConstructed(EntityRegistry& /*registry*/, Entity /*entity*/) noexcept
    {
        return {};
    }

    expected<void, std::string> LuaScriptRunner::onScriptDestroyed(EntityRegistry& /*registry*/, Entity entity) noexcept
    {
        if(!updatingEntity(entity))
        {
            return {};
        }
        if(!_scene)
        {
            return unexpected<std::string>{"runner not initialized"};
        }
        return _scene->getComponent<LuaScript>(entity)->shutdown();
    }

    bool LuaScriptRunner::updatingEntity(Entity entity) const noexcept
    {
        return std::ranges::find(_entities, entity) != _entities.end();
    }

    expected<void, std::string> LuaScriptRunner::update(float deltaTime) noexcept
    {
        if(!_scene || !_luaView)
        {
            return unexpected<std::string>{"runner not initialized"};
        }
        for(auto const entity : _scene->getComponents<LuaScript>())
        {
            auto const comp = _scene->getComponent<LuaScript>(entity);
            if(!updatingEntity(entity))
            {
                auto result = comp->init(*_luaView, LuaEntity{entity, _scenePtr});
                if(!result)
                {
                    return result;
                }
                // scripts added after init are tracked too, so they are not initialized every frame
                _entities.push_back(entity);
            }
            auto result = comp->update(deltaTime);
            if(!result)
            {
                return result;
            }
        }
        return {};
    }
} // namespace darmok