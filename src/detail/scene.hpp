#pragma once

#include <darmok/glm.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/render_chain.hpp>
#include <darmok/scene_filter.hpp>
#include <darmok/scene_fwd.hpp>

#include <memory>
#include <unordered_set>
#include <vector>

#include <bgfx/bgfx.h>
#include <entt/entt.hpp>

namespace darmok
{
    class ISceneComponent;
    class Scene;
    class App;
    class Camera;
    class FrameBuffer;

    using SceneComponentRefs = std::vector<std::reference_wrapper<ISceneComponent>>;
    using ConstSceneComponentRefs = std::vector<std::reference_wrapper<const ISceneComponent>>;

    class SceneImpl final : IRenderChainDelegate
    {
      public:
        SceneImpl(Scene& scene) noexcept;
        ~SceneImpl() noexcept override;

        expected<void, std::string> addSceneComponent(std::unique_ptr<ISceneComponent>&& component) noexcept;
        expected<bool, std::string> removeSceneComponent(entt::id_type type) noexcept;
        [[nodiscard]] bool hasSceneComponent(entt::id_type type) const noexcept;
        OptionalRef<ISceneComponent> getSceneComponent(entt::id_type type) noexcept;
        [[nodiscard]] OptionalRef<const ISceneComponent> getSceneComponent(entt::id_type type) const noexcept;
        SceneComponentRefs getSceneComponents() noexcept;
        [[nodiscard]] ConstSceneComponentRefs getSceneComponents() const noexcept;

        [[nodiscard]] entt::id_type getId() const noexcept;
        void setName(const std::string& name) noexcept;
        [[nodiscard]] const std::string& getName() const noexcept;
        [[nodiscard]] std::string toString() const noexcept;
        [[nodiscard]] std::string getDescName() const noexcept;

        void setPaused(bool paused) noexcept;
        [[nodiscard]] bool isPaused() const noexcept;

        [[nodiscard]] std::vector<Entity> getRootEntities() const noexcept;

        void destroyEntities() noexcept;
        void destroyEntities(const EntityFilter& filter);
        void destroyEntity(Entity entity, bool destroyChildren = false) noexcept;

        void destroyEntityImmediate(Entity entity, bool destroyChildren = false) noexcept;
        void destroyEntitiesImmediate() noexcept;
        void destroyEntitiesImmediate(const EntityFilter& filter) noexcept;

        EntityRegistry& getRegistry() noexcept;
        [[nodiscard]] const EntityRegistry& getRegistry() const noexcept;
        bool removeComponent(Entity entity, entt::id_type typeId) noexcept;

        RenderChain& getRenderChain() noexcept;
        [[nodiscard]] const RenderChain& getRenderChain() const noexcept;

        [[nodiscard]] const std::optional<Viewport>& getViewport() const noexcept;
        void setViewport(const std::optional<Viewport>& vport) noexcept;
        [[nodiscard]] Viewport getCurrentViewport() const noexcept;

        expected<void, std::string> init(App& app) noexcept;
        expected<void, std::string> update(float deltaTime) noexcept;
        expected<bgfx::ViewId, std::string> renderReset(bgfx::ViewId viewId) noexcept;
        expected<void, std::string> render() noexcept;
        expected<void, std::string> shutdown() noexcept;

        void setUpdateFilter(const EntityFilter& filter) noexcept;
        [[nodiscard]] const EntityFilter& getUpdateFilter() const noexcept;

      private:
        using Components = std::vector<std::shared_ptr<ISceneComponent>>;

        std::unordered_set<Entity> _pendingDestroy;
        bool _pendingDestroyAll{false};
        EntityFilter _pendingDestroyFilter;
        std::string _name;
        bool _paused{false};
        Components _components;
        EntityRegistry _registry;
        Scene& _scene;
        OptionalRef<App> _app;
        RenderChain _renderChain;
        std::optional<Viewport> _viewport;
        EntityFilter _updateFilter;

        [[nodiscard]] Components copySceneComponents() const noexcept;
        Components::iterator findSceneComponent(entt::id_type type) noexcept;
        [[nodiscard]] Components::const_iterator findSceneComponent(entt::id_type type) const noexcept;

        expected<void, std::string> onCameraConstructed(EntityRegistry& registry, Entity entity) noexcept;
        expected<void, std::string> onCameraDestroyed(EntityRegistry& registry, Entity entity) noexcept;

        [[nodiscard]] Viewport getRenderChainViewport() const noexcept override;
        void onRenderChainChanged() noexcept override;
        void destroyPendingEntities() noexcept;
    };
} // namespace darmok
