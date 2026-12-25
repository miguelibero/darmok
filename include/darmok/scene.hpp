#pragma once

#include <darmok/export.h>
#include <darmok/stream.hpp>

#include <darmok/app.hpp>
#include <darmok/expected.hpp>
#include <darmok/glm.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/scene_filter.hpp>
#include <darmok/scene_fwd.hpp>
#include <darmok/transform_fwd.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <bgfx/bgfx.h>
#include <bx/bx.h>

namespace darmok
{
    class Scene;
    class Camera;

    class DARMOK_EXPORT BX_NO_VTABLE ISceneComponent
    {
      public:
        virtual ~ISceneComponent() = default;
        [[nodiscard]] virtual std::optional<entt::type_info> getSceneComponentType() const noexcept
        {
            return std::nullopt;
        }
        virtual expected<void, std::string> init(Scene& /*scene*/, App& /*app*/) noexcept
        {
            return {};
        }
        virtual expected<void, std::string> shutdown() noexcept
        {
            return {};
        }
        virtual expected<bgfx::ViewId, std::string> renderReset(bgfx::ViewId viewId) noexcept
        {
            return viewId;
        }
        virtual expected<void, std::string> update(float /*deltaTime*/) noexcept
        {
            return {};
        }
        // virtual expected<void, std::string> afterLoad() noexcept { return {}; }
    };

    template <typename T>
    class DARMOK_EXPORT BX_NO_VTABLE ITypeSceneComponent : public ISceneComponent
    {
      public:
        [[nodiscard]] std::optional<entt::type_info> getSceneComponentType() const noexcept override
        {
            return entt::type_id<T>();
        }
    };

    class App;
    class SceneImpl;
    class RenderChain;
    struct Viewport;
    struct EntityFilter;
    class EntityView;

    namespace protobuf
    {
        class Scene;
    }

    using SceneComponentRefs = std::vector<std::reference_wrapper<ISceneComponent>>;
    using ConstSceneComponentRefs = std::vector<std::reference_wrapper<const ISceneComponent>>;

    class DARMOK_EXPORT Scene final
    {
      public:
        using Definition = protobuf::Scene;

        Scene() noexcept;
        ~Scene() noexcept;

        SceneImpl& getImpl() noexcept;
        [[nodiscard]] const SceneImpl& getImpl() const noexcept;

        [[nodiscard]] entt::id_type getId() const noexcept;
        Scene& setName(const std::string& name) noexcept;
        [[nodiscard]] const std::string& getName() const noexcept;
        [[nodiscard]] std::string toString() const noexcept;

        Scene& setPaused(bool paused) noexcept;
        [[nodiscard]] bool isPaused() const noexcept;

        RenderChain& getRenderChain() noexcept;
        [[nodiscard]] const RenderChain& getRenderChain() const noexcept;

        [[nodiscard]] const std::optional<Viewport>& getViewport() const noexcept;
        Scene& setViewport(const std::optional<Viewport>& viewport) noexcept;
        [[nodiscard]] Viewport getCurrentViewport() const noexcept;

        expected<void, std::string> addSceneComponent(std::unique_ptr<ISceneComponent>&& component) noexcept;
        expected<bool, std::string> removeSceneComponent(entt::id_type type) noexcept;
        [[nodiscard]] bool hasSceneComponent(entt::id_type type) const noexcept;
        OptionalRef<ISceneComponent> getSceneComponent(entt::id_type type) noexcept;
        [[nodiscard]] OptionalRef<const ISceneComponent> getSceneComponent(entt::id_type type) const noexcept;
        SceneComponentRefs getSceneComponents() noexcept;
        [[nodiscard]] ConstSceneComponentRefs getSceneComponents() const noexcept;

        template <typename T>
        OptionalRef<T> getSceneComponent() noexcept
        {
            auto const ref = getSceneComponent(entt::type_hash<T>::value());
            if(ref)
            {
                return (T*)ref.ptr();
            }
            return nullptr;
        }

        template <typename T>
        [[nodiscard]] OptionalRef<const T> getSceneComponent() const noexcept
        {
            auto ref = getSceneComponent(entt::type_hash<T>::value());
            if(ref)
            {
                return (const T*)ref.ptr();
            }
            return nullptr;
        }

        template <typename T, typename... A>
        expected<std::reference_wrapper<T>, std::string> addSceneComponent(A&&... args) noexcept
        {
            auto ptr = std::make_unique<T>(std::forward<A>(args)...);
            auto& ref = *ptr;
            auto result = addSceneComponent(std::move(ptr));
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }
            return ref;
        }

        template <typename T, typename... A>
        OptionalRef<T> tryAddSceneComponent(A&&... args)
        {
            auto result = addSceneComponent<T>(std::forward<A>(args)...);
            return result ? &result.value().get() : nullptr;
        }

        template <typename T, typename... A>
        expected<std::reference_wrapper<T>, std::string> getOrAddSceneComponent(A&&... args) noexcept
        {
            if(auto const comp = getSceneComponent<T>())
            {
                return *comp;
            }
            return addSceneComponent<T>(std::forward<A>(args)...);
        }

        template <typename T, typename... A>
        OptionalRef<T> tryGetOrAddSceneComponent(A&&... args)
        {
            auto result = getOrAddSceneComponent<T>(std::forward<A>(args)...);
            return result ? &result.value().get() : nullptr;
        }

        template <typename T>
        expected<bool, std::string> removeSceneComponent() noexcept
        {
            return removeSceneComponent(entt::type_hash<T>::value());
        }

        Entity createEntity() noexcept;
        [[nodiscard]] bool isValidEntity(Entity entity) const noexcept;

        Entity getEntity(entt::id_type type, const void* ptr) const noexcept;
        [[nodiscard]] const void* getComponent(Entity entity, entt::id_type type) const noexcept;
        [[nodiscard]] std::unordered_map<entt::type_info, const void*> getComponents(Entity entity) const noexcept;
        std::unordered_map<entt::type_info, void*> getComponents(Entity entity) noexcept;

        void destroyEntity(Entity entity, bool destroyChildren = true) noexcept;
        void destroyEntities() noexcept;
        void destroyEntities(const EntityFilter& filter) noexcept;

        void destroyEntityImmediate(Entity entity, bool destroyChildren = true) noexcept;
        void destroyEntitiesImmediate() noexcept;
        void destroyEntitiesImmediate(const EntityFilter& filter) noexcept;

        template <typename T>
        [[nodiscard]] auto getComponents() const noexcept
        {
            return getRegistry().view<T>();
        }

        template <typename T>
        auto getComponents() noexcept
        {
            return getRegistry().view<T>();
        }

        [[nodiscard]] EntityView getEntities() const noexcept;
        [[nodiscard]] EntityView getEntities(entt::id_type typeId) const noexcept;
        [[nodiscard]] EntityView getEntities(const EntityFilter& filter, entt::id_type typeId = 0) const noexcept;

        template <typename T>
        [[nodiscard]] EntityView getEntities(const EntityFilter& filter) const noexcept
        {
            return getEntities(filter, entt::type_hash<T>::value());
        }

        template <typename T>
        [[nodiscard]] EntityView getEntities() const noexcept
        {
            return getEntities(entt::type_hash<T>::value());
        }

        template <typename T>
        [[nodiscard]] EntityView getUpdateEntities() const noexcept
        {
            return getEntities<T>(getUpdateFilter());
        }

        [[nodiscard]] bool isEntityAlive(Entity entity) const noexcept;

        template <typename T>
        [[nodiscard]] bool hasComponent(Entity entity) const noexcept
        {
            return hasComponent(entity, entt::type_hash<T>::value());
        }

        template <typename T>
        bool hasSpecificComponent(const T& component) const noexcept
        {
            auto view = getComponents<T>();
            return std::ranges::any_of(view, [&component, &view](const auto& entity)
            {
                return &view.template get<T>(entity) == &component;
            });
        }

        template <typename T>
        [[nodiscard]] Entity getEntity(const T& component) const noexcept
        {
            return getEntity(entt::type_hash<T>::value(), &component);
        }

        template <typename T>
        OptionalRef<T> getComponent(Entity entity) noexcept
        {
            return getRegistry().try_get<T>(entity);
        }

        template <typename T, typename... A>
        T& getOrAddComponent(Entity entity, A&&... args) noexcept
        {
            return getRegistry().get_or_emplace<T>(entity, std::forward<A>(args)...);
        }

        template <typename T, typename... A>
        T& addComponent(Entity entity, A&&... args) noexcept
        {
            return getRegistry().emplace<T>(entity, std::forward<A>(args)...);
        }

        template <typename T>
        OptionalRef<T> getCustomComponent(Entity entity, entt::id_type type) noexcept
        {
            auto& storage = getRegistry().storage<T>(type);
            if(!storage.contains(entity))
            {
                return nullptr;
            }
            return storage.get(entity);
        }

        template <typename T, typename... A>
        T& addCustomComponent(Entity entity, entt::id_type type, A&&... args) noexcept
        {
            return getRegistry().storage<T>(type).emplace(entity, std::forward<A>(args)...);
        }

        template <typename T>
        bool removeComponent(Entity entity) noexcept
        {
            return removeComponent(entity, entt::type_hash<T>::value());
        }

        template <typename T, typename It>
        size_t removeComponents(It first, It last) noexcept
        {
            return getRegistry().remove<T>(first, last);
        }

        bool removeComponent(Entity entity, entt::id_type typeId) noexcept;
        [[nodiscard]] bool hasComponent(Entity entity, entt::id_type typeId) const noexcept;

        template <typename C>
        bool forEachEntity(const C& callback)
        {
            for(const auto& entity : getComponents<Entity>())
            {
                if(callback(entity))
                {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] std::vector<Entity> getRootEntities() const noexcept;

        template <typename C>
        bool forEachParent(Entity entity, const C& callback)
        {
            if(entity == entt::null)
            {
                return false;
            }
            auto const optTrans = getComponent<Transform>(entity);
            if(!optTrans)
            {
                return false;
            }
            auto& trans = *optTrans;
            if(callback(entity, trans))
            {
                return true;
            }
            auto const parent = getTransformParent(trans);
            if(!parent)
            {
                return false;
            }
            entity = getEntity(*parent);
            return forEachParent(entity, callback);
        }

        template <typename C>
        bool forEachChild(const C& callback)
        {
            for(auto root : getRootEntities())
            {
                if(forEachChild(root, callback))
                {
                    return true;
                }
            }
            return false;
        }

        template <typename C>
        bool forEachChild(Entity entity, const C& callback)
        {
            if(entity == entt::null)
            {
                return false;
            }
            auto const optTrans = getComponent<Transform>(entity);
            if(!optTrans)
            {
                return false;
            }
            auto& trans = *optTrans;
            if(callback(entity, trans))
            {
                return true;
            }
            for(const auto& child : getTransformChildren(trans))
            {
                entity = getEntity(child.get());
                if(forEachChild(entity, callback))
                {
                    return true;
                }
            }
            return false;
        }

        template <typename T>
        OptionalRef<T> getComponentInParent(Entity entity) noexcept
        {
            OptionalRef<T> comp;
            forEachParent(entity, [&comp, this](auto entity, auto& /*trans*/)
            {
                comp = getComponent<T>(entity);
                return !comp.empty();
            });
            return comp;
        }

        template <typename T>
        OptionalRef<T> getComponentInChildren(Entity entity) noexcept
        {
            OptionalRef<T> comp;
            forEachChild(entity, [&comp, this](auto entity, auto& /*trans*/)
            {
                comp = getComponent<T>(entity);
                return !comp.empty();
            });
            return comp;
        }

        template <typename T, typename C>
        void getComponentsInChildren(Entity entity, C& container) noexcept
        {
            tryLog([&]
            {
                forEachChild(entity, [&container, this](auto entity, auto& /*trans*/)
                {
                    if(auto const comp = getComponent<T>(entity))
                    {
                        container.emplace_back(*comp);
                    }
                    return false;
                });
            });
        }

        template <typename T>
        OptionalRef<T> getFirstComponent() noexcept
        {
            auto view = getComponents<T>();
            if(view.size_hint() == 0)
            {
                return nullptr;
            }
            return view.template get<T>(view.back());
        }

        template <typename T>
        OptionalRef<T> getLastComponent() noexcept
        {
            auto view = getComponents<T>();
            if(view.size_hint() == 0)
            {
                return nullptr;
            }
            return view.template get<T>(view.front());
        }

        template <typename T>
        std::vector<std::reference_wrapper<T>> getComponentsInChildren(Entity entity) noexcept
        {
            std::vector<std::reference_wrapper<T>> components;
            getComponentsInChildren<T>(entity, components);
            return components;
        }

        template <typename T>
        auto onConstructComponent()
        {
            return getRegistry().on_construct<T>();
        }

        template <typename T>
        auto onUpdateComponent()
        {
            return getRegistry().on_update<T>();
        }

        template <typename T>
        auto onDestroyComponent()
        {
            return getRegistry().on_destroy<T>();
        }

        Scene& setUpdateFilter(const EntityFilter& filter) noexcept;
        [[nodiscard]] const EntityFilter& getUpdateFilter() const noexcept;

      private:
        std::unique_ptr<SceneImpl> _impl;

        friend class SceneLoaderImpl;

        EntityRegistry& getRegistry() noexcept;
        [[nodiscard]] const EntityRegistry& getRegistry() const noexcept;

        static OptionalRef<Transform> getTransformParent(const Transform& trans) noexcept;
        static TransformChildren getTransformChildren(const Transform& trans) noexcept;
    };

    class DARMOK_EXPORT SceneAppComponent final : public ITypeAppComponent<SceneAppComponent>
    {
      public:
        using Scenes = std::vector<std::shared_ptr<Scene>>;

        SceneAppComponent(const std::shared_ptr<Scene>& scene = nullptr) noexcept;
        [[nodiscard]] std::shared_ptr<Scene> getScene(size_t i = 0) const noexcept;
        expected<void, std::string> setScene(const std::shared_ptr<Scene>& scene, size_t i = 0) noexcept;
        std::shared_ptr<Scene> addScene() noexcept;
        expected<void, std::string> addScene(const std::shared_ptr<Scene>& scene) noexcept;
        expected<bool, std::string> removeScene(const std::shared_ptr<Scene>& scene) noexcept;
        [[nodiscard]] const Scenes& getScenes() const noexcept;
        [[nodiscard]] bool isPaused() const noexcept;
        SceneAppComponent& setPaused(bool paused) noexcept;

        expected<void, std::string> init(App& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        expected<bgfx::ViewId, std::string> renderReset(bgfx::ViewId viewId) noexcept override;
        expected<void, std::string> render() noexcept override;
        expected<void, std::string> update(float deltaTime) noexcept override;

      private:
        Scenes _scenes;
        bool _paused{false};
        OptionalRef<App> _app;
    };
} // namespace darmok

namespace std
{
    inline std::string to_string(const darmok::Entity& v)
    {
        return to_string(static_cast<uint32_t>(v));
    }

    inline std::ostream& operator<<(std::ostream& out, const darmok::Entity& v)
    {
        return out << to_string(v);
    }
} // namespace std
