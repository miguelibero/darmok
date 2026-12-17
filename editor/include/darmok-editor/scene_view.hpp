#pragma once

#include <darmok/optional_ref.hpp>
#include <darmok/render_scene.hpp>
#include <darmok/scene.hpp>
#include <darmok/material.hpp>

#include <array>
#include <optional>
#include <memory>
#include <string>


namespace darmok
{
    class Mesh;
    class FrameBuffer;
}

namespace darmok::editor
{
    class EditorApp;
    class EditorSceneView;

    enum class SceneViewMouseMode
    {
        None,
        Look,
        Drag
    };

    enum class SceneViewTransformMode
    {
        Grab,
        Translate,
        Rotate,
        Scale
    };

    class SceneGizmosRenderer;

    class BX_NO_VTABLE ISceneGizmo
    {
    public:
        virtual ~ISceneGizmo() = default;
        virtual expected<void, std::string> init(Camera& cam, Scene& scene, SceneGizmosRenderer& renderer) noexcept { return {}; }
        virtual expected<void, std::string> shutdown() noexcept { return {}; }
        virtual expected<void, std::string> update(float deltaTime) noexcept { return {}; }
        virtual expected<void, std::string> render(bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept { return {}; }
    };

    class TransformGizmo final : public ISceneGizmo
    {
    public:
        using Mode = SceneViewTransformMode;

        expected<void, std::string> init(Camera& cam, Scene& scene, SceneGizmosRenderer& renderer) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> update(float deltaTime) noexcept override;
        expected<void, std::string> render(bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept override;

        Mode getMode() const noexcept;
        void setMode(Mode mode) noexcept;

    private:
        class DragState final
        {
        public:
            struct Movement
            {
                size_t axisIndex;
                glm::vec3 axis;
                float amount;
            };

            DragState(const glm::vec2& mousePos, const glm::quat& camRot, float distance, size_t axisIndex) noexcept;

            Movement update(const glm::vec2& mousePos, Mode mode, const glm::quat& entityRot) noexcept;

            void apply(Transform& trans, const EditorSceneView& sceneView, Mode mode, const Movement& move) noexcept;

            std::optional<glm::vec3> position;
            std::optional<glm::quat> rotation;
            std::optional<glm::vec3> scale;

        private:
            glm::vec2 _lastMouse;
            glm::quat _camRot;
            float _distance;
            size_t _axisIndex;

            glm::mat3 getAxes(Mode mode, const glm::quat& entityRot) const noexcept;
            glm::vec2 getScreenDirection(const glm::vec3& axis, Mode mode) const noexcept;
            void applyTranslate(Transform& trans, const EditorSceneView& sceneView, const Movement& move) noexcept;
            void applyRotate(Transform& trans, const EditorSceneView& sceneView, const Movement& move) noexcept;
            void applyScale(Transform& trans, const EditorSceneView& sceneView, const Movement& move) noexcept;
        };

        Mode _mode;
        OptionalRef<SceneGizmosRenderer> _renderer;
        OptionalRef<Scene> _scene;
        OptionalRef<Camera> _cam;
        std::unique_ptr<Mesh> _transMesh;
        std::unique_ptr<Mesh> _rotMesh;
        std::unique_ptr<Mesh> _scaleMesh;
        std::optional<DragState> _drag;

        void updateMode(Input& input) noexcept;
        bool isDragging(Input& input) const noexcept;
        void startDrag(Input& input, const Transform& trans) noexcept;
        // the axis whose line through the object origin is nearest to the mouse on the screen
        size_t chooseAxis(const Camera& cam, const Transform& camTrans, const Transform& trans) const noexcept;
        void updateDefinition(const Transform& trans) noexcept;
    };

    class CameraGizmo final : public ISceneGizmo
    {
    public:
        expected<void, std::string> init(Camera& cam, Scene& scene, SceneGizmosRenderer& renderer) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> render(bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept override;
    private:
        OptionalRef<SceneGizmosRenderer> _renderer;
        OptionalRef<Scene> _scene;
    };

    class BoundingBoxGizmo final : public ISceneGizmo
    {
    public:
        expected<void, std::string> init(Camera& cam, Scene& scene, SceneGizmosRenderer& renderer) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> render(bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept override;
    private:
        OptionalRef<SceneGizmosRenderer> _renderer;
        OptionalRef<Scene> _scene;

        std::optional<BoundingBox> getSelectedBoundingBox() const noexcept;
    };

    class SceneGizmosRenderer final : public ITypeCameraComponent<SceneGizmosRenderer>
    {
    public:
        SceneGizmosRenderer(EditorApp& app) noexcept;
        expected<void, std::string> init(Camera& cam, Scene& scene, App& app) noexcept override;
        expected<void, std::string> update(float deltaTime) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        expected<bgfx::ViewId, std::string> renderReset(bgfx::ViewId viewId) noexcept override;
        expected<void, std::string> render() noexcept override;

        EditorApp& getEditorApp() noexcept;
        const EditorApp& getEditorApp() const noexcept;

        bgfx::VertexLayout getVertexLayout() const noexcept;

        expected<void, std::string> add(std::unique_ptr<ISceneGizmo> gizmo) noexcept;

        template<typename T, typename... A>
        expected<std::reference_wrapper<T>, std::string> add(A&&... args)
        {
            auto ptr = std::make_unique<T>(std::forward<A>(args)...);
            auto& ref = *ptr;
            auto result = add(std::move(ptr));
            if (!result)
            {
                return unexpected{ std::move(result).error() };
            }
            return std::ref(ref);
        }

        expected<void, std::string> renderMesh(Entity entity, const Mesh& mesh, const Material& material, std::optional<glm::mat4> transform = std::nullopt) noexcept;
        expected<void, std::string> renderMesh(Entity entity, const Mesh& mesh, const Color& color, std::optional<glm::mat4> transform = std::nullopt) noexcept;
        expected<void, std::string> renderMesh(Entity entity, const Mesh& mesh, const Color& color, Material::PrimitiveType prim, std::optional<glm::mat4> transform = std::nullopt) noexcept;
        Entity getSelectedEntity() const noexcept;

    private:
        EditorApp& _app;
        OptionalRef<Camera> _cam;
        OptionalRef<Scene> _scene;
        std::shared_ptr<Program> _program;
        std::optional<bgfx::ViewId> _viewId;
        OptionalRef<bgfx::Encoder> _encoder;
        std::vector<std::unique_ptr<ISceneGizmo>> _gizmos;
    };
        
    class EditorSceneView final
    {
    public:
        using TransformMode = SceneViewTransformMode;
        using MouseMode = SceneViewMouseMode;

        EditorSceneView(EditorApp& app) noexcept;
        expected<void, std::string> init(std::shared_ptr<Scene> scene, Camera& cam) noexcept;
        expected<void, std::string> shutdown() noexcept;
        expected<void, std::string> beforeRender() noexcept;
        expected<void, std::string> render() noexcept;
        expected<void, std::string> update(float deltaTime) noexcept;

        EditorSceneView& selectEntity(Entity entity) noexcept;
        bool focusEntity(Entity entity = entt::null) noexcept;

        MouseMode getMouseMode() const noexcept;
        static const std::string& getWindowName() noexcept;

        TransformMode getTransformMode() const noexcept;
        EditorSceneView& setTransformMode(TransformMode mode) noexcept;

        bool getSnapToGrid() const noexcept;
        EditorSceneView& setSnapToGrid(bool enabled) noexcept;
        float getGridSize() const noexcept;
        EditorSceneView& setGridSize(float size) noexcept;
        glm::vec3 snapPosition(const glm::vec3& pos) const noexcept;
        // size of the camera image in the scene view window and the mouse position relative to it
        glm::vec2 getViewportSize() const noexcept;
        glm::vec2 getViewportMousePosition() const noexcept;
        glm::quat snapRotation(const glm::quat& rot) const noexcept;
        glm::vec3 snapScale(const glm::vec3& scale) const noexcept;

        expected<void, std::string> addGizmo(std::unique_ptr<ISceneGizmo> gizmo) noexcept;

        template<typename T, typename... A>
        expected<std::reference_wrapper<T>, std::string> addGizmo(A&&... args)
        {
            auto ptr = std::make_unique<T>(std::forward<A>(args)...);
            auto& ref = *ptr;
            auto result = addGizmo(std::move(ptr));
            if (!result)
            {
                return unexpected{ std::move(result).error() };
            }
            return std::ref(ref);
        }

    private:
        static const std::string _windowName;
        EditorApp& _app;
        std::shared_ptr<Scene> _scene;
        OptionalRef<Camera> _cam;
        MouseMode _mouseMode;
        bool _focused;
        bool _snapToGrid;
        float _gridSize;
        glm::vec2 _viewportMin{ 0.f };
        glm::vec2 _viewportSize{ 0.f };
        Entity _selectedEntity;
        OptionalRef<SceneGizmosRenderer> _gizmos;
        OptionalRef<TransformGizmo> _transformGizmo;

        expected<void, std::string> updateSize(const glm::uvec2& size) noexcept;
        void updateCamera(float deltaTime) noexcept;
        void updateSelectedEntity() noexcept;
       
    };
}
