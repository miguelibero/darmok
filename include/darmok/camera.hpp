#pragma once

#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/glm.hpp>
#include <darmok/math.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf/camera.pb.h>
#include <darmok/render_chain.hpp>
#include <darmok/scene.hpp>
#include <darmok/utils.hpp>

#include <bgfx/bgfx.h>

#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace darmok
{
    class Scene;
    class Transform;
    class ICameraComponent;
    struct Ray;
    struct EntityFilter;
    class EntityView;
    struct Plane;
    struct BoundingBox;
    class IComponentLoadContext;

    using ConstCameraComponentRefs = std::vector<std::reference_wrapper<const ICameraComponent>>;
    using CameraComponentRefs = std::vector<std::reference_wrapper<ICameraComponent>>;

    struct DARMOK_EXPORT CameraPerspectiveData final
    {
        float fovy = glm::radians(60.F);
        float near = Math::defaultPerspNear;
        float far = Math::defaultPerspFar;
    };

    struct DARMOK_EXPORT CameraOrthoData final
    {
        glm::vec2 center = glm::vec2(0.5F);
        float near = Math::defaultOrthoNear;
        float far = Math::defaultOrthoFar;
    };

    struct DARMOK_EXPORT CameraRenderContext final
    {
        bgfx::ViewId viewId = bgfx::kInvalidHandle;
        bgfx::Encoder& encoder;
        bool hasSceneDepth = false;
    };

    class DARMOK_EXPORT ConstCameraDefinitionWrapper
    {
      public:
        using Definition = protobuf::Camera;
        using Message = google::protobuf::Message;
        using Any = google::protobuf::Any;

        ConstCameraDefinitionWrapper(const Definition& def) noexcept;
        [[nodiscard]] OptionalRef<const Any> getComponent(IdType typeId) const noexcept;
        [[nodiscard]] bool hasComponent(IdType typeId) const noexcept;
        [[nodiscard]] std::vector<std::reference_wrapper<const Any>> getComponents() const noexcept;

        template <typename T>
        [[nodiscard]] [[nodiscard]] [[nodiscard]] [[nodiscard]] [[nodiscard]] [[nodiscard]] [[nodiscard]] [[nodiscard]] [[nodiscard]] [[nodiscard]] [[nodiscard]] [[nodiscard]] [[nodiscard]] [[nodiscard]] std::optional<T> getComponent() const noexcept
        {
            if(auto const any = getComponent(protobuf::getTypeId<T>()))
            {
                T comp;
                if(any->UnpackTo(&comp))
                {
                    return comp;
                }
            }
            return std::nullopt;
        }

        template <typename T>
        [[nodiscard]] bool hasComponent() const noexcept
        {
            return hasComponent(protobuf::getTypeId<T>());
        }

      private:
        OptionalRef<const Definition> _def;
    };

    class DARMOK_EXPORT CameraDefinitionWrapper final : public ConstCameraDefinitionWrapper
    {
      public:
        CameraDefinitionWrapper(Definition& def) noexcept;
        bool setComponent(const Message& comp) noexcept;
        bool removeComponent(IdType typeId) noexcept;
        std::vector<std::reference_wrapper<Any>> getComponents() noexcept;

        template <typename T>
        bool removeComponent() noexcept
        {
            return removeComponent(protobuf::getTypeId<T>());
        }

      private:
        OptionalRef<Definition> _def;
    };

    using CameraProjectionData = std::variant<CameraPerspectiveData, CameraOrthoData>;

    class BaseCamera
    {
      public:
        BaseCamera(const glm::mat4& projMatrix = {}) noexcept;

      protected:
        glm::mat4 _view;
        glm::mat4 _proj;
        glm::mat4 _projInv;
        CameraProjectionData _projData;
        std::optional<Viewport> _baseViewport;
        glm::vec4 _viewport;
        UniformHandle _posUniform;

        bool _enabled{true};
        std::optional<bool> _updateEnabled;
        bool _transformChanged{false};

        EntityFilter _cullingFilter;

        using Components = std::vector<std::shared_ptr<ICameraComponent>>;
        Components _components;

        OptionalRef<Scene> _scene;
        OptionalRef<App> _app;
    };

    class DARMOK_EXPORT Camera final : BaseCamera, IRenderChainDelegate
    {
      public:
        using RenderContext = CameraRenderContext;

        Camera(const glm::mat4& projMatrix = {}) noexcept;
        Camera(Camera&& other) noexcept;

        Scene& getScene() noexcept;
        [[nodiscard]] const Scene& getScene() const noexcept;

        expected<void, std::string> init(Scene& scene, App& app) noexcept;
        expected<bgfx::ViewId, std::string> renderReset(bgfx::ViewId viewId) noexcept;
        expected<void, std::string> render() noexcept;
        expected<void, std::string> update(float deltaTime) noexcept;
        expected<void, std::string> shutdown() noexcept;

        [[nodiscard]] entt::id_type getId() const noexcept;
        [[nodiscard]] std::string getName() const noexcept;
        [[nodiscard]] std::string getViewName(std::string_view baseName) const noexcept;
        [[nodiscard]] std::string toString() const noexcept;

        [[nodiscard]] const glm::mat4& getProjectionMatrix() const noexcept;
        [[nodiscard]] const glm::mat4& getProjectionInverse() const noexcept;

        [[nodiscard]] glm::mat4 getViewProjectionMatrix() const noexcept;
        [[nodiscard]] glm::mat4 getViewProjectionInverse() const noexcept;

        [[nodiscard]] BoundingBox getPlaneBounds(const Plane& plane) const noexcept;

        [[nodiscard]] const CameraProjectionData& getProjection() const noexcept;
        Camera& setProjection(const CameraProjectionData& data) noexcept;
        Camera& setPerspective(float fovy = glm::radians(60.F), float near = Math::defaultPerspNear, float far = Math::defaultPerspFar) noexcept;
        Camera& setOrtho(const glm::vec2& center = glm::vec2(0.5F), float near = Math::defaultOrthoNear, float far = Math::defaultOrthoFar) noexcept;

        Camera& setViewport(const glm::vec4& viewport) noexcept;
        [[nodiscard]] const glm::vec4& getViewport() const noexcept;
        Camera& setBaseViewport(const std::optional<Viewport>& viewport) noexcept;
        [[nodiscard]] const std::optional<Viewport>& getBaseViewport() const noexcept;
        [[nodiscard]] Viewport getCombinedViewport() const noexcept;

        [[nodiscard]] bool isEnabled() const noexcept;
        Camera& setEnabled(bool enabled) noexcept;

        [[nodiscard]] OptionalRef<Transform> getTransform() const noexcept;
        [[nodiscard]] glm::mat4 getViewMatrix() const noexcept;
        [[nodiscard]] glm::mat4 getViewInverse() const noexcept;

        Camera& setCullingFilter(const EntityFilter& filter) noexcept;
        [[nodiscard]] const EntityFilter& getCullingFilter() const noexcept;

        template <typename T>
        Camera& setCullingFilter() noexcept
        {
            return setCullingFilter(entt::type_hash<T>::value());
        }

        template <typename T>
        [[nodiscard]] EntityView getEntities() const noexcept
        {
            return getScene().getEntities<T>(getCullingFilter());
        }

        [[nodiscard]] EntityView getEntities(const EntityFilter& filter) const noexcept;

        expected<void, std::string> addComponent(std::unique_ptr<ICameraComponent> comp) noexcept;
        expected<bool, std::string> removeComponent(entt::id_type type) noexcept;
        [[nodiscard]] bool hasComponent(entt::id_type type) const noexcept;
        [[nodiscard]] OptionalRef<ICameraComponent> getComponent(entt::id_type type) noexcept;
        [[nodiscard]] OptionalRef<const ICameraComponent> getComponent(entt::id_type type) const noexcept;
        [[nodiscard]] ConstCameraComponentRefs getComponents() const noexcept;
        [[nodiscard]] CameraComponentRefs getComponents() noexcept;

        template <typename T>
        [[nodiscard]] OptionalRef<T> getComponent() noexcept
        {
            auto const ref = getComponent(entt::type_hash<T>::value());
            if(ref)
            {
                return (T*)ref.ptr();
            }
            return nullptr;
        }

        template <typename T>
        [[nodiscard]] OptionalRef<const T> getComponent() const noexcept
        {
            auto const ref = getComponent(entt::type_hash<T>::value());
            if(ref)
            {
                return (const T*)ref.ptr();
            }
            return nullptr;
        }

        template <typename T>
        [[nodiscard]] bool hasComponent() const noexcept
        {
            return hasComponent(entt::type_hash<T>::value());
        }

        template <typename T>
        [[nodiscard]] expected<bool, std::string> removeComponent() noexcept
        {
            return removeComponent(entt::type_hash<T>::value());
        }

        template <typename T, typename... A>
        expected<std::reference_wrapper<T>, std::string> addComponent(A&&... args) noexcept
        {
            auto ptr = std::make_unique<T>(std::forward<A>(args)...);
            auto& ref = *ptr;
            auto result = addComponent(std::move(ptr));
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }
            return ref;
        }

        template <typename T, typename... A>
        OptionalRef<T> tryAddComponent(A&&... args) noexcept
        {
            auto result = addComponent<T>(std::forward<A>(args)...);
            return result ? &result.value().get() : nullptr;
        }

        template <typename T, typename... A>
        expected<std::reference_wrapper<T>, std::string> getOrAddComponent(A&&... args) noexcept
        {
            if(auto const comp = getComponent<T>())
            {
                return *comp;
            }
            return addComponent<T>(std::forward<A>(args)...);
        }

        template <typename T, typename... A>
        OptionalRef<T> tryGetOrAddComponent(A&&... args) noexcept
        {
            auto result = getOrAddComponent<T>(std::forward<A>(args)...);
            return result ? &result.value().get() : nullptr;
        }

        // trying to maintain Unity API https://docs.unity3d.com/ScriptReference/Camera.html
        [[nodiscard]] Ray screenPointToRay(const glm::vec3& point) const noexcept;
        [[nodiscard]] Ray viewportPointToRay(const glm::vec3& point) const noexcept;
        [[nodiscard]] glm::vec3 worldToScreenPoint(const glm::vec3& point) const noexcept;
        [[nodiscard]] glm::vec3 worldToViewportPoint(const glm::vec3& point) const noexcept;
        [[nodiscard]] glm::vec3 screenToWorldPoint(const glm::vec3& point) const noexcept;
        [[nodiscard]] glm::vec3 viewportToWorldPoint(const glm::vec3& point) const noexcept;
        [[nodiscard]] glm::vec3 viewportToScreenPoint(const glm::vec3& point) const noexcept;
        [[nodiscard]] glm::vec3 screenToViewportPoint(const glm::vec3& point) const noexcept;
        [[nodiscard]] bool isWorldPointVisible(const glm::vec3& point) const noexcept;

        [[nodiscard]] RenderChain& getRenderChain() noexcept;
        [[nodiscard]] const RenderChain& getRenderChain() const noexcept;
        [[nodiscard]] expected<bool, std::string> setRenderOutputSize(const glm::uvec2& size) noexcept;
        [[nodiscard]] std::shared_ptr<FrameBuffer> getRenderOutput() const noexcept;

        void configureView(bgfx::ViewId viewId, std::string_view name, uint16_t clearFlags = BGFX_CLEAR_DEPTH | BGFX_CLEAR_STENCIL) const noexcept;
        void setViewTransform(bgfx::ViewId viewId) const noexcept;
        void setEntityTransform(Entity entity, bgfx::Encoder& encoder, std::optional<glm::mat4> additionalTransform = std::nullopt) const noexcept;
        [[nodiscard]] expected<void, std::string> afterRender(const RenderContext& ctx) const noexcept;
        [[nodiscard]] bool shouldEntityBeCulled(Entity entity) const noexcept;
        [[nodiscard]] expected<void, std::string> beforeRenderEntity(Entity entity, const RenderContext& ctx) const noexcept;
        [[nodiscard]] expected<void, std::string> beforeRenderLight(const RenderContext& ctx) const noexcept;
        void beforeRenderSubmit(const RenderContext& ctx) const noexcept;

        // serialization
        using Definition = protobuf::Camera;
        expected<void, std::string> load(const Definition& def) noexcept;

        static Definition createDefinition();
        [[nodiscard]] Definition getDefinition() const noexcept;

      private:
        RenderChain _renderChain;

        bool updateProjection() noexcept;

        Components::iterator findComponent(entt::id_type type) noexcept;
        [[nodiscard]] Components::const_iterator findComponent(entt::id_type type) const noexcept;
        [[nodiscard]] Components copyComponents() const noexcept;

        // IRenderChainDelegate
        [[nodiscard]] Viewport getRenderChainViewport() const noexcept override;
        [[nodiscard]] OptionalRef<RenderChain> getRenderChainParent() const noexcept override;
        void onRenderChainChanged() noexcept override;

        void setProjectionMatrix(const glm::mat4& matrix) noexcept;
        [[nodiscard]] glm::mat4 getScreenViewMatrix() const noexcept;
        void onTransformChanged();
    };
} // namespace darmok
