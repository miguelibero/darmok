#include "lua/scene_serialize.hpp"
#include "lua/protobuf.hpp"
#include "lua/scene.hpp"
#include <ranges>
#include <LuaBridge/UnorderedMap.h>
#include <LuaBridge/Vector.h>

#include "lua/utils.hpp"
#include <darmok/asset_pack.hpp>
#include <darmok/camera.hpp>
#include <darmok/expected.hpp>
#include <darmok/mesh.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/scene_fwd.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/stream.hpp>
#include <darmok/transform.hpp>
#include <entt/entity/entity.hpp>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

namespace darmok
{
    LuaEntityDefinition::LuaEntityDefinition(EntityId entity, const std::weak_ptr<Scene>& scene)
        : _entity{entity}, _scene{scene}
    {
    }

    void LuaEntityDefinition::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<LuaEntityDefinition>("EntityDefinition", luaClassOptions);
        cls.addProperty("children", &LuaEntityDefinition::getChildren);
        cls.addProperty("components", &LuaEntityDefinition::getComponents);
        cls.addFunction("get_any_component", &LuaEntityDefinition::getAnyComponent);
        cls.addFunction("for_each_child", &LuaEntityDefinition::forEachChild);
        cls.addFunction("for_each_parent", &LuaEntityDefinition::forEachParent);
    }

    const EntityId& LuaEntityDefinition::getReal() const
    {
        return _entity;
    }

    std::shared_ptr<LuaEntityDefinition::Scene> LuaEntityDefinition::getScene() const
    {
        if(auto scene = _scene.lock())
        {
            return scene;
        }
        throw LuaError{"scene expired"};
    }

    bool LuaEntityDefinition::forEachChild(const LuaRef& callback)
    {
        auto scene = getScene();
        SceneDefinitionWrapper sceneWrapper{*scene};
        return sceneWrapper.forEachChild(_entity, [&callback, &scene](auto entity, auto& trans) -> bool
        {
            auto const result = LuaUtils::callFunction(callback, "for each entity child", LuaEntityDefinition{entity, scene}, &trans);
            return LuaUtils::checkResult<bool>(result);
        });
    }

    bool LuaEntityDefinition::forEachParent(const LuaRef& callback)
    {
        auto scene = getScene();
        SceneDefinitionWrapper sceneWrapper{*scene};
        return sceneWrapper.forEachParent(_entity, [&callback, &scene](auto entity, auto& trans) -> bool
        {
            auto const result = LuaUtils::callFunction(callback, "for each entity parent", LuaEntityDefinition{entity, scene}, &trans);
            return LuaUtils::checkResult<bool>(result);
        });
    }

    std::vector<LuaEntityDefinition> LuaEntityDefinition::getChildren() const
    {
        auto scene = getScene();
        SceneDefinitionWrapper const sceneWrapper{*scene};
        auto result = sceneWrapper.getChildren(_entity);
        return result | std::views::transform([scene](const auto& entityId)
        {
            return LuaEntityDefinition{entityId, scene};
        }) | std::ranges::to<std::vector<LuaEntityDefinition>>();
    }

    std::vector<google::protobuf::Any*> LuaEntityDefinition::getComponents() const
    {
        auto const scene = getScene();
        SceneDefinitionWrapper sceneWrapper{*scene};
        auto result = sceneWrapper.getComponents(_entity);
        return result | std::views::transform([](const auto& comp)
        {
            return &comp.get();
        }) | std::ranges::to<std::vector<google::protobuf::Any*>>();
    }

    google::protobuf::Any* LuaEntityDefinition::getAnyComponent(const LuaRef& type)
    {
        auto const scene = getScene();
        SceneDefinitionWrapper sceneWrapper{*scene};
        auto const typeId = LuaUtils::getTypeId(type).value();
        return sceneWrapper.getComponent(_entity, typeId).ptr();
    }

    LuaSceneDefinition::LuaSceneDefinition(const std::shared_ptr<Scene>& scene)
        : _scene{scene}
    {
    }

    const std::shared_ptr<LuaSceneDefinition::Scene>& LuaSceneDefinition::getReal() const
    {
        return _scene;
    }

    void LuaSceneDefinition::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<LuaSceneDefinition>("SceneDefinition", luaClassOptions);
        cls.addProperty("root_entity", &LuaSceneDefinition::getRootEntity);
        cls.addProperty("root_entities", &LuaSceneDefinition::getRootEntities);
        cls.addProperty("entities", &LuaSceneDefinition::getEntities);
        // cls.addFunction("get_any_type_components", &LuaSceneDefinition::getAnyTypeComponents);
        cls.addFunction("get_any_entity", &LuaSceneDefinition::getAnyEntity);
        cls.addFunction("get_any_asset_path", &LuaSceneDefinition::getAnyAssetPath);
        cls.addFunction("get_asset_paths", &LuaSceneDefinition::getAssetPaths);
        // cls.addFunction("get_any_type_assets", &LuaSceneDefinition::getAnyTypeAssets);
        // cls.addFunction("get_any_child_assets", &LuaSceneDefinition::getAnyChildAssets);
        cls.addFunction("get_any_asset", &LuaSceneDefinition::getAnyAsset);
    }

    LuaEntityDefinition LuaSceneDefinition::getRootEntity() const
    {
        auto const entity = SceneDefinitionWrapper{*_scene}.getRootEntity();
        return LuaEntityDefinition{entity, _scene};
    }

    std::vector<LuaEntityDefinition> LuaSceneDefinition::getRootEntities() const
    {
        auto result = SceneDefinitionWrapper{*_scene}.getRootEntities();
        return result | std::views::transform([this](const auto& entityId)
        {
            return LuaEntityDefinition{entityId, _scene};
        }) | std::ranges::to<std::vector<LuaEntityDefinition>>();
    }

    std::vector<LuaEntityDefinition> LuaSceneDefinition::getEntities() const
    {
        auto result = SceneDefinitionWrapper{*_scene}.getEntities();
        return result | std::views::transform([this](const auto& entityId)
        {
            return LuaEntityDefinition{entityId, _scene};
        }) | std::ranges::to<std::vector<LuaEntityDefinition>>();
    }

    std::unordered_map<EntityId, google::protobuf::Any*> LuaSceneDefinition::getAnyTypeComponents(const LuaRef& type)
    {
        auto const typeId = LuaUtils::getTypeId(type).value();
        std::unordered_map<EntityId, google::protobuf::Any*> comps;
        if(auto const result = SceneDefinitionWrapper{*_scene}.getTypeComponents(typeId))
        {
            auto& rcomps = *result->mutable_components();
            comps.reserve(result->components_size());
            for(auto& [key, value] : rcomps)
            {
                comps.emplace(key, &value);
            }
        }
        return comps;
    }

    std::optional<LuaEntityDefinition> LuaSceneDefinition::getAnyEntity(const google::protobuf::Any& anyComp)
    {
        auto const result = SceneDefinitionWrapper{*_scene}.getEntity(anyComp);
        if(result != nullEntityId)
        {
            return LuaEntityDefinition{result, _scene};
        }
        return std::nullopt;
    }

    std::optional<std::string> LuaSceneDefinition::getAnyAssetPath(const google::protobuf::Any& anyAsset)
    {
        auto path = SceneDefinitionWrapper{*_scene}.getAssetPath(anyAsset);
        if(path)
        {
            return path->string();
        }
        return std::nullopt;
    }

    std::vector<std::string> LuaSceneDefinition::getAssetPaths(const LuaRef& type)
    {
        auto const typeId = LuaUtils::getTypeId(type).value();
        auto result = SceneDefinitionWrapper{*_scene}.getAssetPaths(typeId);
        return result | std::views::transform([](const auto& elm)
        {
            return elm.string();
        }) | std::ranges::to<std::vector<std::string>>();
    }

    LuaSceneDefinition::AssetMap LuaSceneDefinition::getAnyTypeAssets(const LuaRef& type)
    {
        auto const typeId = LuaUtils::getTypeId(type).value();
        auto result = SceneDefinitionWrapper{*_scene}.getAssets(typeId);
        AssetMap assets;
        assets.reserve(result.size());
        for(auto& [key, value] : result)
        {
            assets.emplace(key.string(), value.ptr());
        }
        return assets;
    }

    LuaSceneDefinition::AssetMap LuaSceneDefinition::getAnyChildAssets(const std::filesystem::path& parentPath)
    {
        auto result = SceneDefinitionWrapper{*_scene}.getAssets(parentPath);
        AssetMap assets;
        assets.reserve(result.size());
        for(auto& [key, value] : result)
        {
            assets.emplace(key.string(), value.ptr());
        }
        return assets;
    }

    google::protobuf::Any* LuaSceneDefinition::getAnyAsset(const std::filesystem::path& path)
    {
        return SceneDefinitionWrapper{*_scene}.getAsset(path).ptr();
    }

    LuaSceneLoader::LuaSceneLoader(App& app)
        : _loader{std::make_unique<SceneLoader>()}
    {
        _loader->setAssetPackConfig({
            .fallback = app.getAssets(),
        });
    }

    LuaSceneLoader::LuaSceneLoader(lua_State* L)
        : LuaSceneLoader(LuaUtils::getApp(L))
    {
    }

    LuaSceneLoader::~LuaSceneLoader() = default;

    void LuaSceneLoader::bind(lua_State* L)
    {
        LuaEntityDefinition::bind(L);
        auto cls = luabridge::getGlobalNamespace(L).beginClass<LuaSceneLoader>("SceneLoader", luaClassOptions);
        cls.addConstructor(luaFactory<LuaSceneLoader>([](App& app)
        {
            return LuaSceneLoader(app);
        }), luaFactory<LuaSceneLoader>([](lua_State* L)
        {
            return LuaSceneLoader(L);
        }));
        // write only property
        cls.addProperty("parent", [](const LuaSceneLoader&) -> LuaRef
        {
            throw LuaError{"parent is a write only property"};
        }, &LuaSceneLoader::setParent);
        cls.addFunction("add_component_listener", &LuaSceneLoader::addComponentListener);
        cls.addFunction("clear_component_listeners", &LuaSceneLoader::clearComponentListeners);
        cls.addProperty("asset_pack", &LuaSceneLoader::getAssetPack);
        cls.addProperty("component_load_context", &LuaSceneLoader::getComponentLoadContext);
        cls.addFunction("__call", &LuaSceneLoader::run);
    }

    AssetPack& LuaSceneLoader::getAssetPack() const
    {
        return _loader->getAssetPack();
    }

    void LuaSceneLoader::setParent(const LuaEntity& entity)
    {
        _loader->setParent(entity.getReal());
    }

    void LuaSceneLoader::addComponentListener(const LuaRef& type, const LuaRef& func)
    {
        auto const typeId = LuaUtils::getTypeId(type).value();

        _loader->addComponentListener([this, typeId, func = LuaRef{func}](const SceneLoader::Any& compAny, Entity entity) -> expected<void, std::string>
        {
            if(typeId != protobuf::getTypeId(compAny))
            {
                return {};
            }
            auto entityDef = nullEntityId;
            if(auto const sceneDef = _sceneDef.lock())
            {
                entityDef = ConstSceneDefinitionWrapper{*sceneDef}.getEntity(compAny);
            }
            return LuaUtils::callFunction<void>(func, "scene loader component listener", LuaEntityDefinition{entityDef, _sceneDef}, LuaEntity{entity, _scene});
        });
    }

    void LuaSceneLoader::clearComponentListeners()
    {
        _loader->clearComponentListeners();
    }

    std::optional<LuaEntity> LuaSceneLoader::run(const LuaSceneDefinition& sceneDef, const std::shared_ptr<Scene>& scene)
    {
        _scene = scene;
        _sceneDef = sceneDef.getReal();
        auto result = _loader->load(*sceneDef.getReal(), *scene);
        if(!result)
        {
            throw LuaError{result.error()};
        }
        auto const entity = result.value();
        if(entity == entt::null)
        {
            return std::nullopt;
        }
        return LuaEntity{entity, scene};
    }

    IComponentLoadContext& LuaSceneLoader::getComponentLoadContext() const
    {
        return _loader->getComponentLoadContext();
    }
} // namespace darmok