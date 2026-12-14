#pragma once

#include "lua/lua.hpp"
#include <darmok/scene_fwd.hpp>
#include <darmok/scene_serialize.hpp>

namespace google::protobuf
{
    class Any;
};

namespace darmok
{
    class App;
    class Scene;
    class SceneLoader;
    class LuaEntity;
    class AssetPack;

    namespace protobuf
    {
        class Scene;
        class Transform;
    }; // namespace protobuf

    class LuaEntityDefinition final
    {
      public:
        using Scene = protobuf::Scene;

        LuaEntityDefinition(EntityId entity, const std::weak_ptr<Scene>& scene);
        static void bind(lua_State* L);

        [[nodiscard]] const EntityId& getReal() const;
        std::shared_ptr<Scene> getScene() const;

        template <typename T>
        std::shared_ptr<T> getComponent() noexcept
        {
            if(auto const scene = _scene.lock())
            {
                auto result = ConstSceneDefinitionWrapper{*scene}.getComponent<T>(_entity);
                return result ? std::make_shared<T>(std::move(*result)) : nullptr;
            }
            return nullptr;
        }

      private:
        EntityId _entity;
        std::weak_ptr<Scene> _scene;
        std::vector<LuaEntityDefinition> getChildren() const;
        std::vector<google::protobuf::Any*> getComponents() const;
        google::protobuf::Any* getAnyComponent(const LuaRef& type);

        bool forEachChild(const LuaRef& callback);
        bool forEachParent(const LuaRef& callback);
    };

    class LuaSceneDefinition final
    {
      public:
        using Scene = protobuf::Scene;

        LuaSceneDefinition(const std::shared_ptr<Scene>& scene);

        static void bind(lua_State* L);

        [[nodiscard]] const std::shared_ptr<Scene>& getReal() const;

        template <typename T>
        std::shared_ptr<T> getAsset(std::string_view path) noexcept
        {
            auto result = SceneDefinitionWrapper{*_scene}.getAsset<T>(path);
            return result ? std::make_shared<T>(std::move(*result)) : nullptr;
        }

      private:
        std::shared_ptr<Scene> _scene;

        using AssetMap = std::unordered_map<std::string, google::protobuf::Any*>;
        LuaEntityDefinition getRootEntity() const;
        std::vector<LuaEntityDefinition> getRootEntities() const;
        std::vector<LuaEntityDefinition> getEntities() const;
        std::unordered_map<EntityId, google::protobuf::Any*> getAnyTypeComponents(const LuaRef& type);
        std::optional<LuaEntityDefinition> getAnyEntity(const google::protobuf::Any& anyComp);
        std::optional<std::string> getAnyAssetPath(const google::protobuf::Any& anyAsset);
        std::vector<std::string> getAssetPaths(const LuaRef& type);
        AssetMap getAnyTypeAssets(const LuaRef& type);
        AssetMap getAnyChildAssets(const std::filesystem::path& parentPath);
        google::protobuf::Any* getAnyAsset(const std::filesystem::path& path);
    };

    class LuaSceneLoader final
    {
      public:
        LuaSceneLoader(App& app);
        LuaSceneLoader(lua_State* L);
        ~LuaSceneLoader();

        static void bind(lua_State* L);

      private:
        std::optional<LuaEntity> run(const LuaSceneDefinition& sceneDef, const std::shared_ptr<Scene>& scene);
        IComponentLoadContext& getComponentLoadContext() const;
        void setParent(const LuaEntity& entity);
        void addComponentListener(const LuaRef& type, const LuaRef& func);
        void clearComponentListeners();
        AssetPack& getAssetPack() const;
        LuaEntityDefinition getEntityDefinition(const LuaEntity& entity);

        std::unique_ptr<SceneLoader> _loader;
        std::weak_ptr<Scene> _scene;
        std::weak_ptr<protobuf::Scene> _sceneDef;
    };
} // namespace darmok