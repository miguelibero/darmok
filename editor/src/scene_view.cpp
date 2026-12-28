#include <darmok-editor/scene_view.hpp>
#include <algorithm>
#include <darmok-editor/components/light.hpp>
#include <darmok/protobuf/scene.pb.h>
#include <darmok/scene_serialize.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok/app.hpp>
#include <darmok/imgui.hpp>
#include <darmok/scene.hpp>
#include <darmok/render_chain.hpp>
#include <darmok/camera.hpp>
#include <darmok/transform.hpp>
#include <darmok/environment.hpp>
#include <darmok/light.hpp>
#include <darmok/shadow.hpp>
#include <darmok/render_forward.hpp>
#include <darmok/culling.hpp>
#include <darmok/input.hpp>
#include <darmok/shape.hpp>
#include <darmok/mesh.hpp>
#include <darmok/glm.hpp>
#include <darmok/math.hpp>

#include <imgui.h>

namespace darmok::editor
{
    glm::vec3 ISceneSnapDelegate::snapPosition(const glm::vec3& pos) const noexcept
    {
        return pos;
    }

    glm::quat ISceneSnapDelegate::snapRotation(const glm::quat& rot) const noexcept
    {
        return rot;
    }

    glm::vec3 ISceneSnapDelegate::snapScale(const glm::vec3& scale) const noexcept
    {
        return scale;
    }

    Entity ISceneGizmoDelegate::getSelectedEntity() const noexcept
    {
        return getEntity(getSelectedEntityId());
    }

    expected<void, std::string> ISceneGizmoDelegate::renderMesh(Entity entity, const Mesh& mesh, const Color& color, std::optional<glm::mat4> transform) noexcept
    {
        return renderMesh(entity, mesh, color, Material::Definition::Triangle, transform);
    }

    expected<void, std::string> ISceneGizmoDelegate::renderMesh(Entity entity, const Mesh& mesh, const Color& color, Material::PrimitiveType prim, std::optional<glm::mat4> transform) noexcept
    {
        Material material{color, Material::Definition::Unlit};
        material.depthTest = Material::Definition::DepthNoTest;
        material.writeDepth = false;
        material.primitiveType = prim;
        // material.twoSided = true;
        return renderMesh(entity, mesh, material, transform);
    }

    expected<void, std::string> TransformGizmo::init(Camera& cam, Scene& scene, ISceneGizmoDelegate& delegate) noexcept
    {
        _drag.reset();
        _cam = cam;
        _scene = scene;
        _delegate = delegate;

        auto layout = _delegate->getGizmoVertexLayout();

        {
            auto meshResult = MeshData{ Line{}, Mesh::Definition::Arrow }.createMesh(layout);
            if (!meshResult)
            {
                return unexpected{ std::move(meshResult).error() };
            }
            _transMesh = std::make_unique<Mesh>(std::move(meshResult).value());
        }
        {
            MeshData meshData{ Circle{ 1.f }, Mesh::Definition::FillOutline };
            auto meshResult = meshData.createMesh(layout);
            if (!meshResult)
            {
                return unexpected{ std::move(meshResult).error() };
            }
            _rotMesh = std::make_unique<Mesh>(std::move(meshResult).value());
        }
        {
            MeshData meshData{ Cube{ glm::vec3{ 0.1f }, glm::vec3{ 0.f, 1.f, 0.f } } };
            meshData += MeshData{ Cylinder{ 1.f, 0.01f, glm::vec3{ 0.f, .5f, 0.f } } };
            auto meshResult = meshData.createMesh(layout);
            if (!meshResult)
            {
                return unexpected{ std::move(meshResult).error() };
            }
            _scaleMesh = std::make_unique<Mesh>(std::move(meshResult).value());
        }

        return {};
    }

    expected<void, std::string> TransformGizmo::shutdown() noexcept
    {
        _transMesh.reset();
        _rotMesh.reset();
        _scaleMesh.reset();
        _cam.reset();
        _scene.reset();
        _delegate.reset();
        return {};
    }

    expected<void, std::string> TransformGizmo::update(float deltaTime) noexcept
    {
        if(!_delegate)
        {
            return unexpected<std::string>{"uninitialized delegate"};
        }
        if (!_scene)
        {
            return unexpected<std::string>{"uninitialized scene"};
        }
        auto entity = _delegate->getSelectedEntity();
        auto trans = _scene->getComponent<Transform>(entity);
        if (!trans)
        {
            _mode = Mode::Grab;
            return {};
        }

        updateMode();

        if (!isDragging())
        {
            _drag.reset();
            return {};
        }
        if (!_drag)
        {
            startDrag(*trans);
            return {};
        }
        auto movement = _drag->update(_delegate->getViewportMousePosition(), _mode, trans->getRotation());
        _drag->apply(*trans, _mode, movement, *_delegate);
        return updateDefinition(*trans);
    }

    void TransformGizmo::updateMode() noexcept
    {
        // Q selects the grab mode, W is translate, like most scene editors
        static const InputEvents grabEvents = {
            Keyboard::createInputEvent(Keyboard::Definition::KeyQ)
        };
        static const InputEvents translateEvents = {
            Keyboard::createInputEvent(Keyboard::Definition::KeyW)
        };
        static const InputEvents rotateEvents = {
            Keyboard::createInputEvent(Keyboard::Definition::KeyE)
        };
        static const InputEvents scaleEvents = {
            Keyboard::createInputEvent(Keyboard::Definition::KeyR)
        };
        if (!_delegate)
        {
            return;
        }

        if(_delegate->checkInputEvents(grabEvents))
        {
            _mode = Mode::Grab;
        }
        else if(_delegate->checkInputEvents(translateEvents))
        {
            _mode = Mode::Translate;
        }
        else if(_delegate->checkInputEvents(rotateEvents))
        {
            _mode = Mode::Rotate;
        }
        else if(_delegate->checkInputEvents(scaleEvents))
        {
            _mode = Mode::Scale;
        }
    }

    bool TransformGizmo::isDragging() const noexcept
    {
        if (!_delegate)
        {
            return true;
        }

        static const InputEvents dragEvent{Mouse::createInputEvent(MouseButton::Mouse_Button_ButtonLeft)};

        return _delegate->checkInputEvents(dragEvent)
            && _delegate->getMouseMode() == SceneViewMouseMode::Drag
            && _mode != Mode::Grab && _cam;
    }

    void TransformGizmo::startDrag(const Transform& trans) noexcept
    {
        if (!_delegate || !_cam)
        {
            return;
        }
        auto camTrans = _cam->getTransform();
        if (!camTrans)
        {
            return;
        }
        auto distance = glm::distance(camTrans->getPosition(), trans.getPosition());
        auto axisIndex = chooseAxis(*_cam, *camTrans, trans);
        _drag.emplace(_delegate->getViewportMousePosition(), camTrans->getRotation(), distance, axisIndex);
    }

    size_t TransformGizmo::chooseAxis(const Camera& cam, const Transform& camTrans, const Transform& trans) const noexcept
    {
        auto size = _delegate->getViewportSize();
        auto mouse = _delegate->getViewportMousePosition();
        auto project = [&cam, &size](const glm::vec3& p)
        {
            return glm::vec2{ cam.worldToViewportPoint(p) } * size;
        };
        auto distanceToSegment = [](const glm::vec2& p, const glm::vec2& a, const glm::vec2& b)
        {
            auto ab = b - a;
            auto len2 = glm::dot(ab, ab);
            auto t = len2 > 0.f ? glm::clamp(glm::dot(p - a, ab) / len2, 0.f, 1.f) : 0.f;
            return glm::distance(p, a + ab * t);
        };

        auto origin = trans.getWorldPosition();
        auto rot = _mode == Mode::Scale ? trans.getWorldRotation() : glm::quat{ 1.f, 0.f, 0.f, 0.f };
        size_t best = 0;
        float bestDistance = std::numeric_limits<float>::max();
        for (size_t i = 0; i < 3; ++i)
        {
            glm::vec3 axis{ 0.f };
            axis[i] = 1.f;
            axis = rot * axis;
            auto distance = distanceToSegment(mouse, project(origin - axis), project(origin + axis));
            if (distance < bestDistance)
            {
                bestDistance = distance;
                best = i;
            }
        }
        return best;
    }

    expected<void, std::string> TransformGizmo::updateDefinition(const Transform& trans) noexcept
    {
        if (!_delegate)
        {
            return {};
        }
        return _delegate->updateEntityTransform(_delegate->getSelectedEntityId(), trans);
    }

    TransformGizmo::DragState::DragState(const glm::vec2& mousePos, const glm::quat& camRot, float distance, size_t axisIndex) noexcept
        : _lastMouse{ mousePos }
        , _camRot{ camRot }
        , _distance{ distance }
        , _axisIndex{ axisIndex }
    {
    }

    void TransformGizmo::DragState::apply(Transform& trans, Mode mode, const Movement& move, OptionalRef<const ISceneSnapDelegate> delegate) noexcept
    {
        switch (mode)
        {
        case Mode::Translate:
            applyTranslate(trans, move, delegate);
            break;
        case Mode::Rotate:
            applyRotate(trans, move, delegate);
            break;
        case Mode::Scale:
            applyScale(trans, move, delegate);
            break;
        default:
            break;
        }
    }

    void TransformGizmo::DragState::applyTranslate(Transform& trans, const Movement& move, OptionalRef<const ISceneSnapDelegate> delegate) noexcept
    {
        if (!position)
        {
            position = trans.getPosition();
        }
        auto scale = std::max(_distance, 0.1f) * 0.002f;
        *position += move.axis * (move.amount * scale);
        trans.setPosition(delegate ? delegate->snapPosition(*position) : *position);
    }

    void TransformGizmo::DragState::applyRotate(Transform& trans, const Movement& move, OptionalRef<const ISceneSnapDelegate> delegate) noexcept
    {
        if (!rotation)
        {
            rotation = trans.getRotation();
        }
        static const float sensitivity = glm::radians(0.5f);
        rotation = glm::normalize(glm::angleAxis(move.amount * sensitivity, move.axis) * *rotation);
        trans.setRotation(delegate ? delegate->snapRotation(*rotation) : *rotation);
    }

    void TransformGizmo::DragState::applyScale(Transform& trans, const Movement& move, OptionalRef<const ISceneSnapDelegate> delegate) noexcept
    {
        if (!scale)
        {
            scale = trans.getScale();
        }
        auto factor = std::max(1.f + move.amount * 0.005f, 0.01f);
        (*scale)[move.axisIndex] *= factor;
        trans.setScale(delegate ? delegate->snapScale(*scale) : *scale);
    }

    glm::mat3 TransformGizmo::DragState::getAxes(Mode mode, const glm::quat& entityRot) const noexcept
    {
        glm::mat3 axes = {
            glm::vec3{ 1.f, 0.f, 0.f }, glm::vec3{ 0.f, 1.f, 0.f }, glm::vec3{ 0.f, 0.f, 1.f }
        };
        if (mode == Mode::Scale)
        {
            for (size_t i = 0; i < axes.length(); ++i)
            {
                axes[i] = entityRot * axes[i];
            }
        }
        return axes;
    }

    glm::vec2 TransformGizmo::DragState::getScreenDirection(const glm::vec3& axis, Mode mode) const noexcept
    {
        auto dir = glm::vec2{
            glm::dot(axis, _camRot * glm::vec3{ 1.f, 0.f, 0.f }),
            glm::dot(axis, _camRot * glm::vec3{ 0.f, 1.f, 0.f })
        };
        return mode == Mode::Rotate ? glm::vec2{ -dir.y, dir.x } : dir;
    }

    TransformGizmo::DragState::Movement TransformGizmo::DragState::update(const glm::vec2& mousePos, Mode mode, const glm::quat& entityRot) noexcept
    {
        auto diff = mousePos - _lastMouse;
        diff.y = -diff.y;
        _lastMouse = mousePos;

        auto axes = getAxes(mode, entityRot);
        auto dir = getScreenDirection(axes[_axisIndex], mode);
        auto amount = glm::dot(diff, dir) / std::max(glm::dot(dir, dir), 0.1f);
        return Movement{ _axisIndex, axes[_axisIndex], amount };
    }

    expected<void, std::string> TransformGizmo::render(bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept
    {
        if (!_scene || !_cam || !_delegate)
        {
            return {};
        }
        auto entity = _delegate->getSelectedEntity();
        if (entity == entt::null)
        {
            return {};
        }

        auto renderAxes = [this, entity](const std::unique_ptr<Mesh>& mesh) -> expected<void, std::string>
        {
            if (!mesh)
            {
                return unexpected<std::string>{"missing mesh"};
            }
            auto result = _delegate->renderMesh(entity, *mesh, Colors::green());
            if (!result)
            {
                return result;
            }
            glm::quat rot{ glm::radians(glm::vec3{-90, 0, -90}) };
            result = _delegate->renderMesh(entity, *mesh, Colors::blue(), glm::mat4_cast(rot));
            if (!result)
            {
                return result;
            }
            rot = glm::quat{ glm::radians(glm::vec3{90, 90, 0}) };
            return _delegate->renderMesh(entity, *mesh, Colors::red(), glm::mat4_cast(rot));
        };

        auto renderPlanes = [this, entity](const std::unique_ptr<Mesh>& mesh) -> expected<void, std::string>
        {
            if (!mesh)
            {
                return unexpected<std::string>{"missing mesh"};
            }
            auto result = _delegate->renderMesh(entity, *mesh, Colors::green(), Material::Definition::Line);
            if (!result)
            {
                return result;
            }
            glm::quat rot{ glm::radians(glm::vec3{0, 90, 0}) };
            result = _delegate->renderMesh(entity, *mesh, Colors::blue(), Material::Definition::Line, glm::mat4_cast(rot));
            if (!result)
            {
                return result;
            }
            rot = glm::quat{ glm::radians(glm::vec3{90, 0, 0}) };
            return _delegate->renderMesh(entity, *mesh, Colors::red(), Material::Definition::Line, glm::mat4_cast(rot));
        };

        switch (_mode)
        {
        case Mode::Translate:
            return renderAxes(_transMesh);
        case Mode::Rotate:
            return renderPlanes(_rotMesh);
        case Mode::Scale:
            return renderAxes(_scaleMesh);
        case Mode::Grab:
            break;
        }
       
        return {};
    }

    TransformGizmo::Mode TransformGizmo::getMode() const noexcept
    {
        return _mode;
    }

    void TransformGizmo::setMode(Mode mode) noexcept
    {
        _mode = mode;
    }

    expected<void, std::string> CameraGizmo::init(Camera& cam, Scene& scene, ISceneGizmoDelegate& delegate) noexcept
    {
        _scene = scene;
        _delegate = delegate;
        return {};
    }

    expected<void, std::string> CameraGizmo::shutdown() noexcept
    {
        _scene.reset();
        _delegate.reset();
        return {};
    }

    expected<void, std::string> CameraGizmo::render(bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept
    {
        if(!_delegate)
        {
            return unexpected<std::string>{"delegate not initialized"};
        }
        if (!_scene)
        {
            return unexpected<std::string>{"scene not initialized"};
        }
        auto layout = _delegate->getGizmoVertexLayout();
        if (layout.getStride() == 0)
        {
            return unexpected<std::string>{"empty vertex layout"};
        }
        auto entity = _delegate->getSelectedEntity();
        auto cam = _scene->getComponent<Camera>(entity);
        if (!cam)
        {
            return {};
        }
        MeshData meshData{ Frustum{ cam->getProjectionMatrix() }, Mesh::Definition::FillOutline };
        auto meshResult = meshData.createMesh(layout, { .type = Mesh::Definition::Transient });
        if (!meshResult)
        {
            return unexpected{ std::move(meshResult).error() };
        }
        return _delegate->renderMesh(entity, meshResult.value(), Colors::red(), Material::Definition::Line);
    }   

    expected<void, std::string> BoundingBoxGizmo::init(Camera& cam, Scene& scene, ISceneGizmoDelegate& delegate) noexcept
    {
        _scene = scene;
        _delegate = delegate;
        return {};
    }

    expected<void, std::string> BoundingBoxGizmo::shutdown() noexcept
    {
        _scene.reset();
        _delegate.reset();
        return {};
    }

    BoundingBox BoundingBoxGizmo::getSelectedBoundingBox() const noexcept
    {
        if (!_delegate)
        {
            return {};
        }

        auto entityId = _delegate->getSelectedEntityId();
        return _delegate->getSceneDefinition().getEntityBounds(entityId);
    }

    expected<void, std::string> BoundingBoxGizmo::render(bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept
    {
        if (!_delegate)
        {
            return unexpected<std::string>{"delegate not initialized"};
        }
        if (!_scene)
        {
            return unexpected<std::string>{"scene not initialized"};
        }

        auto bbox = getSelectedBoundingBox();
        
        if (bbox.empty())
        {
            return {};
        }
        auto layout = _delegate->getGizmoVertexLayout();
        if (layout.getStride() == 0)
        {
            return unexpected<std::string>{"empty vertex layout"};
        }
        MeshData meshData{ bbox, Mesh::Definition::FillOutline };
        auto meshResult = meshData.createMesh(layout, { .type = Mesh::Definition::Transient });
        if (!meshResult)
        {
            return unexpected{ std::move(meshResult).error() };
        }
        return _delegate->renderMesh(_delegate->getSelectedEntity(), meshResult.value(), Colors::yellow(), Material::Definition::Line);
    }

    SceneGizmosRenderer::SceneGizmosRenderer(EditorSceneView& view, const ConstSceneDefinitionWrapper& sceneDef, IEditorSceneViewDelegate& delegate) noexcept
        : _view{ view }
        , _delegate{ delegate }
        , _sceneDef{ sceneDef }
    {
    }

    expected<void, std::string> SceneGizmosRenderer::init(Camera& cam, Scene& scene, App& app) noexcept
    {
        _cam = cam;
        _scene = scene;

        auto progResult = StandardProgramLoader::load(Program::Standard::ForwardBasic);
        if (!progResult)
        {
            return unexpected{ std::move(progResult).error() };
        }
        _program = progResult.value();

        std::vector<std::string> errors;
        for (auto& gizmo : _gizmos)
        {
            auto result = gizmo->init(cam, scene, *this);
            if (!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        return StringUtils::joinExpectedErrors(errors);
    }

    expected<void, std::string> SceneGizmosRenderer::update(float deltaTime) noexcept
    {
        std::vector<std::string> errors;
        for (auto& gizmo : _gizmos)
        {
            auto result = gizmo->update(deltaTime);
            if (!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        return StringUtils::joinExpectedErrors(errors);
    }
    
    expected<void, std::string> SceneGizmosRenderer::shutdown() noexcept
    {
        std::vector<std::string> errors;
        for (auto& gizmo : _gizmos)
        {
            auto result = gizmo->shutdown();
            if (!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        _cam.reset();
        _scene.reset();
        return StringUtils::joinExpectedErrors(errors);
    }

    expected<bgfx::ViewId, std::string> SceneGizmosRenderer::renderReset(bgfx::ViewId viewId) noexcept
    {
        _viewId = viewId;
        if (_cam)
        {
            _cam->configureView(viewId, "Editor Gizmos");
        }
        // bgfx::setViewMode(viewId, bgfx::ViewMode::Sequential);
        return ++viewId;
    }

    expected<void, std::string> SceneGizmosRenderer::render() noexcept
    {
        if (!_viewId)
        {
            return unexpected<std::string>{"view not configured"};
        }
        std::vector<std::string> errors;
        _encoder = bgfx::begin();
        if (_cam)
        {
            _cam->setViewTransform(*_viewId);
        }
        for (auto& gizmo : _gizmos)
        {
            auto result = gizmo->render(*_viewId, *_encoder);
            if (!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        bgfx::end(_encoder.ptr());
        return StringUtils::joinExpectedErrors(errors);
    }

    expected<void, std::string> SceneGizmosRenderer::add(std::unique_ptr<ISceneGizmo> gizmo) noexcept
    {
        if(_cam && _scene)
        {
            auto result = gizmo->init(*_cam, *_scene, *this);
            if(!result)
            {
                return result;
            }
        }
        _gizmos.push_back(std::move(gizmo));
        return {};
    }

    bgfx::VertexLayout SceneGizmosRenderer::getGizmoVertexLayout() const noexcept
    {
        if(_program)
        {
            return _program->getVertexLayout();
        }
        return {};
    }

    EntityId SceneGizmosRenderer::getSelectedEntityId() const noexcept
    {
        return _delegate.getSelectedEntity();
    }

    glm::vec2 SceneGizmosRenderer::getViewportSize() const noexcept
    {
        return _view.getViewportSize();
    }

    glm::vec2 SceneGizmosRenderer::getViewportMousePosition() const noexcept
    {
        return _view.getViewportMousePosition();
    }

    SceneViewMouseMode SceneGizmosRenderer::getMouseMode() const noexcept
    {
        return _view.getMouseMode();
    }

    bool SceneGizmosRenderer::checkInputEvents(const InputEvents& events) const noexcept
    {
        return _delegate.checkInputEvents(events);
    }

    const ConstSceneDefinitionWrapper& SceneGizmosRenderer::getSceneDefinition() const noexcept
    {
        return _sceneDef;
    }

    Entity SceneGizmosRenderer::getEntity(EntityId entityId) const noexcept
    {
        return _delegate.getEntity(entityId);
    }

    glm::vec3 SceneGizmosRenderer::snapPosition(const glm::vec3& pos) const noexcept
    {
        return _view.snapPosition(pos);
    }

    glm::quat SceneGizmosRenderer::snapRotation(const glm::quat& rot) const noexcept
    {
        return _view.snapRotation(rot);
    }

    glm::vec3 SceneGizmosRenderer::snapScale(const glm::vec3& scale) const noexcept
    {
        return _view.snapScale(scale);
    }

    expected<void, std::string> SceneGizmosRenderer::updateEntityTransform(EntityId entityId, const Transform& trans) noexcept
    {
        return _delegate.updateEntityTransform(entityId, trans);
    }

    expected<void, std::string> SceneGizmosRenderer::renderMesh(Entity entity, const Mesh& mesh, const Material& material, std::optional<glm::mat4> transform) noexcept
    {
        if (!_encoder || !_viewId || !_program)
        {
            return unexpected<std::string>{"renderer not initialized"};
        }
        if (_cam)
        {
            _cam->setEntityTransform(entity, *_encoder, transform);
        }
        auto result = mesh.render(*_encoder);
        if (!result)
        {
            return result;
        }
        material.renderBind(*_encoder);
        _encoder->setState(material.getRenderState());
        if (_cam)
        {
            _cam->beforeRenderSubmit({*_viewId, *_encoder});
        }
        _encoder->submit(*_viewId, _program->getHandle());
        return {};
    }

    const std::string EditorSceneView::_windowName = "Scene View";

    EditorSceneView::EditorSceneView(IEditorSceneViewDelegate& delegate) noexcept
        : _delegate{ delegate }
        , _mouseMode{ MouseMode::None }
        , _focused{ false }
        , _snapToGrid{ false }
        , _gridSize{ 1.f }
        , _selectedEntity{ entt::null }
    {
    }

    expected<void, std::string> EditorSceneView::init(std::shared_ptr<Scene> scene, const ConstSceneDefinitionWrapper& sceneDef, Camera& cam) noexcept
    {
        DARMOK_TRY_VALUE(_gizmos, cam.addComponent<SceneGizmosRenderer>(*this, sceneDef, _delegate));
        DARMOK_TRY_VALUE(_transformGizmo, _gizmos->add<TransformGizmo>());
        DARMOK_TRY(_gizmos->add<CameraGizmo>());
        DARMOK_TRY(_gizmos->add<BoundingBoxGizmo>());
        DARMOK_TRY(_gizmos->add<LightGizmo>());

        _scene = scene;
        _sceneDef = sceneDef;
        _cam = cam;
        
        return {};
    }

    expected<void, std::string> EditorSceneView::addGizmo(std::unique_ptr<ISceneGizmo> gizmo) noexcept
    {
        if (!_gizmos)
        {
            return unexpected{ "not initialized" };
        }
        return _gizmos->add(std::move(gizmo));
    }
    
    expected<void, std::string> EditorSceneView::shutdown() noexcept
    {
        _gizmos.reset();
        _scene.reset();
        _cam.reset();
        _focused = false;
        _mouseMode = MouseMode::None;
        _transformGizmo.reset();
        _sceneDef.reset();
        return {};
    }

    EditorSceneView& EditorSceneView::selectEntity(Entity entity) noexcept
    {
        _selectedEntity = entity;
        return *this;
    }

    bool EditorSceneView::focusEntity(Entity entity) noexcept
    {
        if (!_scene || !_cam)
        {
            return false;
        }
        entity = entity == entt::null ? _selectedEntity : entity;
        auto trans = _scene->getComponent<Transform>(entity);
        if (!trans)
        {
            return false;
        }
        auto camEntity = _scene->getEntity(*_cam);
        auto camTrans = _scene->getComponent<Transform>(camEntity);
        if (!camTrans)
        {
            return false;
        }

        static constexpr float distance = 3.0f;
        static constexpr float height = 0.5f;
        
        auto pos = trans->getWorldPosition();

        glm::vec3 camPos{ pos - camTrans->getForward() * distance + glm::vec3{ 0, height, 0 } };
        camTrans->setPosition(camPos);
        return true;
    }

    EditorSceneView::MouseMode EditorSceneView::getMouseMode() const noexcept
    {
        return _mouseMode;
    }

    EditorSceneView::TransformMode EditorSceneView::getTransformMode() const noexcept
    {
        if (_transformGizmo)
        {
            return _transformGizmo->getMode();
        }
        return TransformMode::Grab;
    }

    EditorSceneView& EditorSceneView::setTransformMode(TransformMode mode) noexcept
    {
        if (_transformGizmo)
        {
            _transformGizmo->setMode(mode);
        }
        return *this;
    }

    bool EditorSceneView::getSnapToGrid() const noexcept
    {
        return _snapToGrid;
    }

    EditorSceneView& EditorSceneView::setSnapToGrid(bool enabled) noexcept
    {
        _snapToGrid = enabled;
        return *this;
    }

    float EditorSceneView::getGridSize() const noexcept
    {
        return _gridSize;
    }

    EditorSceneView& EditorSceneView::setGridSize(float size) noexcept
    {
        _gridSize = std::max(size, 0.001f);
        return *this;
    }

    glm::vec3 EditorSceneView::snapPosition(const glm::vec3& pos) const noexcept
    {
        if (!_snapToGrid)
        {
            return pos;
        }
        return glm::round(pos / _gridSize) * _gridSize;
    }

    glm::vec2 EditorSceneView::getViewportSize() const noexcept
    {
        return _viewportSize;
    }

    glm::vec2 EditorSceneView::getViewportMousePosition() const noexcept
    {
        return _delegate.getMousePosition() - _viewportMin;
    }

    glm::quat EditorSceneView::snapRotation(const glm::quat& rot) const noexcept
    {
        if (!_snapToGrid)
        {
            return rot;
        }
        static const float step = glm::radians(15.f);
        auto euler = glm::eulerAngles(rot);
        return glm::quat{ glm::round(euler / step) * step };
    }

    glm::vec3 EditorSceneView::snapScale(const glm::vec3& scale) const noexcept
    {
        if (!_snapToGrid)
        {
            return scale;
        }
        static const float step = 0.1f;
        return glm::max(glm::round(scale / step) * step, glm::vec3{ step });
    }

    const std::string& EditorSceneView::getWindowName() noexcept
    {
        return _windowName;
    }

    expected<void, std::string> EditorSceneView::updateSize(const glm::uvec2& size) noexcept
    {
        if (!_cam)
        {
            return {};
        }
        auto result = _cam->setRenderOutputSize(size);
        if (!result)
        {
            return unexpected{ std::move(result).error() };
        }
        if (result.value())
        {
            _delegate.requestRenderReset();
        }
        return {};
    }

    void EditorSceneView::updateCamera(float deltaTime) noexcept
    {
        if (!_cam)
        {
            return;
        }
        auto trans = _cam->getTransform();
        if (!trans)
        {
            return;
        }

        auto getAxis = [this](auto& v, const std::array<InputAxis, 2>& axes)
        {
            for (glm::length_t i = 0; i < 2; ++i)
            {
                v[i] = _delegate.getInputAxis(axes[i]);
            }
        };

        // TODO: could be configured
        static const std::array<InputAxis, 2> lookAxis = {
            InputAxis{
                { Mouse::createInputDir(Input::Definition::DirLeft) },
                { Mouse::createInputDir(Input::Definition::DirRight) },
            },
            InputAxis{
                { Mouse::createInputDir(Input::Definition::DirDown) },
                { Mouse::createInputDir(Input::Definition::DirUp) },
            }
        };
        static const std::array<InputAxis, 2> moveAxis = {
            InputAxis{
                { Keyboard::createInputDir(Keyboard::Definition::KeyLeft) },
                { Keyboard::createInputDir(Keyboard::Definition::KeyRight) },
            },
            InputAxis{
                { Keyboard::createInputDir(Keyboard::Definition::KeyDown), Mouse::createInputDir(Input::Definition::DirUp, Mouse::Definition::AnalogScroll) },
                { Keyboard::createInputDir(Keyboard::Definition::KeyUp), Mouse::createInputDir(Input::Definition::DirDown, Mouse::Definition::AnalogScroll) }
            }
        };
        static const float lookSensitivity = 2.F;
        static const float dragSensitivity = 0.2F;
        static const float moveSensitivity = 0.05F;

        auto rot = trans->getRotation();

        glm::vec2 look;
        getAxis(look, lookAxis);
        look.y = Math::clamp(look.y, -90.F, 90.F);
        look = glm::radians(look) * lookSensitivity;

        if (_mouseMode == MouseMode::Look)
        {
            rot = glm::quat(glm::vec3(0, look.x, 0)) * rot * glm::quat(glm::vec3(look.y, 0, 0));
            trans->setRotation(rot);
        }
        if (_mouseMode == MouseMode::Drag && getTransformMode() == TransformMode::Grab)
        {
            glm::vec2 drag;
            getAxis(drag, lookAxis);
            drag *= dragSensitivity;
            auto dir = rot * glm::vec3(-drag.x, -drag.y, 0.F);
            trans->setPosition(trans->getPosition() + dir);
        }

        if (_focused)
        {
            glm::vec2 move;
            getAxis(move, moveAxis);
            move *= moveSensitivity;
            auto dir = rot * glm::vec3(move.x, 0.F, move.y);
            trans->setPosition(trans->getPosition() + dir);
        }
    }

    void EditorSceneView::updateSelectedEntity() noexcept
    {
        static const InputEvents clickEvents{ Mouse::createInputEvent(MouseButton::Mouse_Button_ButtonLeft, true) };
        if (!_focused || !_cam || !_sceneDef || !_delegate.checkInputEvents(clickEvents))
        {
            return;
        }

        auto pos = getViewportMousePosition();
        if (glm::any(glm::lessThan(pos, glm::vec2{ 0.f })) || glm::any(glm::greaterThan(pos, _viewportSize)))
        {
            return;
        }
        auto ray = _cam->screenPointToRay({pos, 0.f});

        auto hits = _sceneDef->raycastAll(ray);
        if (hits.empty())
        {
            _lastPickPosition.reset();
            if (_delegate.getSelectedEntity())
            {
                _delegate.selectEntity(nullEntityId);
            }
            return;
        }

        static const float cycleDistance = 4.f;
        auto selected = _delegate.getSelectedEntity();
        size_t index = 0;
        if (_lastPickPosition && glm::distance(*_lastPickPosition, pos) <= cycleDistance)
        {
            auto itr = std::find_if(hits.begin(), hits.end(),
                [selected](const auto& hit) { return hit.entity == selected; });
            if (itr != hits.end())
            {
                index = (std::distance(hits.begin(), itr) + 1) % hits.size();
            }
        }
        _lastPickPosition = pos;
        _delegate.selectEntity(hits[index].entity);
    }

    expected<void, std::string> EditorSceneView::update(float deltaTime) noexcept
    {
        updateCamera(deltaTime);
        updateSelectedEntity();
        return {};
    }

    expected<void, std::string> EditorSceneView::beforeRender() noexcept
    {
        return {};
    }

    expected<void, std::string> EditorSceneView::render() noexcept
    {
        if (ImGui::Begin(_windowName.c_str()))
        {
            auto size = ImguiUtils::getAvailableContentRegion();
            auto sizeResult = updateSize(size);
            if (!sizeResult)
            {
                return sizeResult;
            }

            if (_cam && _cam->getRenderOutput())
            {
                ImguiUtils::drawBuffer(*_cam->getRenderOutput());
                _viewportMin = convert<glm::vec2>(ImGui::GetItemRectMin());
                _viewportSize = convert<glm::vec2>(ImGui::GetItemRectSize());
            }

            _focused = ImGui::IsWindowFocused();
            if (ImGui::IsWindowHovered())
            {
                if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
                {
                    _mouseMode = MouseMode::Drag;
                }
                else if (ImGui::IsMouseDown(ImGuiMouseButton_Right))
                {
                    _mouseMode = MouseMode::Look;
                }
                else if (ImGui::IsMouseDown(ImGuiMouseButton_Middle))
                {
                    _mouseMode = MouseMode::Drag;
                }
                else
                {
                    _mouseMode = MouseMode::None;
                }
            }
            else
            {
                _mouseMode = MouseMode::None;
            }
        }
        ImGui::End();
        return {};
    }
}
