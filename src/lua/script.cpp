#include "lua/app.hpp"
#include "lua/scene.hpp"
#include "lua/utils.hpp"
#include <algorithm>
#include <darmok/asset.hpp>
#include <darmok/data.hpp>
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
        if(def.has_script_path())
        {
            _scriptPath = def.script_path();
        }
        else
        {
            _scriptPath.reset();
        }
        if(_entity)
        {
            return doInit();
        }
        return {};
    }

    void LuaScript::setDataLoader(IDataLoader& loader, const std::filesystem::path& basePath) noexcept
    {
        _loader = loader;
        _basePath = basePath;
    }

    std::filesystem::path LuaScript::getFullPath(const std::filesystem::path& basePath, std::string_view scriptPath) noexcept
    {
        std::filesystem::path path{scriptPath};
        if(path.is_relative())
        {
            path = basePath / path;
        }
        return path;
    }

    expected<void, std::string> LuaScript::loadContent() noexcept
    {
        if(!_scriptPath)
        {
            return {};
        }
        auto const path = getFullPath(_basePath, *_scriptPath);
        auto data = _loader ? _loader->load(path) : Data::fromFile(path);
        if(!data)
        {
            return unexpected{std::move(data).error()};
        }
        _content = std::string{data.value().stringView()};
        return {};
    }

    expected<void, std::string> LuaScript::init(lua_State* L, const LuaEntity& entity) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            auto contentResult = loadContent();
            if(!contentResult)
            {
                return contentResult;
            }
            auto env = luabridge::newTable(L);
            auto meta = luabridge::newTable(L);
            meta["__index"] = luabridge::getGlobal(L, "_G");
            env.push(L);
            meta.push(L);
            lua_setmetatable(L, -2);
            lua_pop(L, 1);
            env["entity"] = entity;

            if(luaL_loadbuffer(L, _content.data(), _content.size(), _content.c_str()) != LUA_OK)
            {
                std::string const err = lua_tostring(L, -1);
                lua_pop(L, 1);
                return unexpected<std::string>{err};
            }
            env.push(L);
            luaSetChunkEnv(L);
            if(lua_pcall(L, 0, 1, 0) != LUA_OK)
            {
                std::string const err = lua_tostring(L, -1) ? lua_tostring(L, -1) : "unknown error";
                lua_pop(L, 1);
                return unexpected<std::string>{err};
            }
            _obj = LuaRef::fromStack(L);
            if(_obj->isNil())
            {
                _obj = env;
            }
            _entity = std::make_unique<LuaEntity>(entity);
            return doInit();
        });
    }

    expected<void, std::string> LuaScript::doInit() noexcept
    {
        if(!_obj)
        {
            return {};
        }
        auto initResult = LuaDelegate{*_obj, "init", "lua script init"}.tryRun();
        if(!initResult)
        {
            return initResult;
        }
        _update = std::make_unique<LuaDelegate>(*_obj, "update", "lua script update");
        return {};
    }

    expected<void, std::string> LuaScript::shutdown() noexcept
    {
        _update.reset();
        _entity.reset();
        if(!_obj)
        {
            return {};
        }
        auto result = LuaDelegate{*_obj, "shutdown", "lua script shutdown"}.tryRun();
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

    LuaScriptRunner::LuaScriptRunner(lua_State* L) noexcept
        : _luaView{L}
    {
    }

    expected<void, std::string> LuaScriptRunner::init(Scene& scene, App& app) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(_luaView == nullptr)
            {
                _lua = createLuaState(app);
                _luaView = _lua.get();
            }
            _scene = scene;
            _loader = app.getAssets().getDataLoader();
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
                comp->setDataLoader(*_loader, _scriptPath);
                auto result = comp->init(_luaView, LuaEntity{entity, _scenePtr});
                if(!result)
                {
                    return result;
                }
                _entities.push_back(entity);
            }
            return {};
        });
    }

    expected<void, std::string> LuaScriptRunner::load(const Definition& def) noexcept
    {
        _scriptPath = def.script_path();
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
        _loader.reset();
        _luaView = nullptr;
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
        if(!_scene || _luaView == nullptr)
        {
            return unexpected<std::string>{"runner not initialized"};
        }
        for(auto const entity : _scene->getComponents<LuaScript>())
        {
            auto const comp = _scene->getComponent<LuaScript>(entity);
            if(!updatingEntity(entity))
            {
                comp->setDataLoader(*_loader, _scriptPath);
                auto result = comp->init(_luaView, LuaEntity{entity, _scenePtr});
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