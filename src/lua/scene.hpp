#pragma once

#include "lua/glm.hpp"
#include "lua/lua.hpp"
#include "lua/transform.hpp"
#include "lua/utils.hpp"
#include "lua/viewport.hpp"

#include <darmok/color.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/scene.hpp>

#include <memory>
#include <optional>
#include <unordered_map>
#include <variant>

namespace darmok
{
    class LuaEntityComponent final
    {
      public:
        LuaEntityComponent(const LuaRef& table) noexcept;
        [[nodiscard]] entt::id_type getType() const;
        [[nodiscard]] LuaRef getReal() const;

      private:
        LuaRef _table;
    };

    class LuaScene;
    class LuaSceneComponentContainer;

    class LuaEntity final
    {
      public:
        LuaEntity(Entity entity, const std::weak_ptr<Scene>& scene);

        [[nodiscard]] const Entity& getReal() const;
        [[nodiscard]] std::shared_ptr<Scene> getScene() const;

        bool operator==(const LuaEntity& other) const noexcept;
        bool operator!=(const LuaEntity& other) const noexcept;

        template <typename T, typename... Args>
        T& addComponent(Args&&... args)
        {
            return getScene()->addComponent<T>(_entity, std::forward<Args>(args)...);
        }

        template <typename T>
        OptionalRef<T> getComponent() noexcept
        {
            if(_entity == entt::null)
            {
                return std::nullopt;
            }
            if(auto const scene = _scene.lock())
            {
                return scene->getComponent<T>(_entity);
            }
            return std::nullopt;
        }

        static void bind(lua_State* L);

      private:
        Entity _entity;
        std::weak_ptr<Scene> _scene;

        [[nodiscard]] std::string toString() const;
        [[nodiscard]] bool isValid() const;
        bool removeComponent(const LuaRef& type);
        [[nodiscard]] bool hasComponent(const LuaRef& type) const;
        void addLuaComponent(const LuaRef& comp);
        LuaRef getLuaComponent(const LuaRef& type);

        bool forEachChild(const LuaRef& callback);
        bool forEachParent(const LuaRef& callback);
    };

    class App;

    class LuaScene final
    {
      public:
        template <typename T>
        static std::optional<LuaEntity> getEntity(const std::shared_ptr<Scene>& scene, const T& component) noexcept
        {
            auto const entity = scene->getEntity(component);
            if(entity == entt::null)
            {
                return std::nullopt;
            }
            return LuaEntity(entity, scene);
        }

        static void bind(lua_State* L);

      private:
        static bool removeSceneComponent(Scene& scene, const LuaRef& type);
        static bool hasSceneComponent(const Scene& scene, const LuaRef& type);
        static void addLuaSceneComponent(const std::shared_ptr<Scene>& scene, const LuaRef& table);
        static LuaRef getLuaSceneComponent(Scene& scene, const LuaRef& type);

        static LuaEntity createEntity1(const std::shared_ptr<Scene>& scene);
        static LuaEntity createEntity2(const std::shared_ptr<Scene>& scene, LuaEntity& parent);
        static LuaEntity createEntity3(const std::shared_ptr<Scene>& scene, Transform& parent);
        static LuaEntity createEntity4(const std::shared_ptr<Scene>& scene, LuaEntity& parent, const glm::vec3& position);
        static LuaEntity createEntity5(const std::shared_ptr<Scene>& scene, Transform& parent, const glm::vec3& position);
        static LuaEntity createEntity6(const std::shared_ptr<Scene>& scene, const glm::vec3& position);
        static void destroyEntity(Scene& scene, const LuaEntity& entity);
        static std::optional<LuaEntity> getEntity(const std::shared_ptr<Scene>& scene, const LuaRef& comp);

        static std::optional<Viewport> getViewport(const Scene& scene);
        static void setViewport(Scene& scene, std::optional<Viewport> vp);

        static void setUpdateFilter(Scene& scene, const LuaRef& filter);

        static bool forEachEntity(const std::shared_ptr<Scene>& scene, const LuaRef& callback);
    };

    class LuaSceneComponent final : public ITypeSceneComponent<LuaSceneComponent>
    {
      public:
        LuaSceneComponent(const LuaRef& table, const std::weak_ptr<Scene>& scene) noexcept;
        [[nodiscard]] LuaRef getReal() const;

        expected<void, std::string> init(Scene& scene, App& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        expected<bgfx::ViewId, std::string> renderReset(bgfx::ViewId viewId) noexcept override;
        expected<void, std::string> update(float deltaTime) noexcept override;

      private:
        LuaRef _table;
        std::weak_ptr<Scene> _scene;

        static const LuaTableDelegateDefinition _initDef;
        static const LuaTableDelegateDefinition _shutdownDef;
        static const LuaTableDelegateDefinition _renderResetDef;
        static const LuaTableDelegateDefinition _updateDef;
    };

    class SceneAppComponent;

    class LuaSceneAppComponent final : public IAppComponent
    {
      public:
        static void bind(lua_State* L);

      private:
        static expected<std::reference_wrapper<SceneAppComponent>, std::string> addAppComponent1(App& app);
        static expected<std::reference_wrapper<SceneAppComponent>, std::string> addAppComponent2(App& app, const std::shared_ptr<Scene>& scene);
        static SceneAppComponent* getAppComponent(App& app);
        static std::shared_ptr<Scene> getScene1(const SceneAppComponent& comp);
        static std::shared_ptr<Scene> getScene2(const SceneAppComponent& comp, size_t i);
        static std::shared_ptr<Scene> addScene1(SceneAppComponent& comp);
        static expected<void, std::string> addScene2(SceneAppComponent& comp, const std::shared_ptr<Scene>& scene);
        static void setScene1(SceneAppComponent& comp, const std::shared_ptr<Scene>& scene);
        static expected<void, std::string> setScene2(SceneAppComponent& comp, const std::shared_ptr<Scene>& scene, size_t i);
    };
} // namespace darmok
