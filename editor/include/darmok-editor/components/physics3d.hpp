#pragma once

#include <darmok-editor/editor.hpp>
#include <darmok/physics3d.hpp>
#include <darmok/physics3d_character.hpp>
#ifdef _DEBUG
#include <darmok/physics3d_debug.hpp>
#endif

struct aiScene;

namespace darmok::editor
{
    enum class Physics3dShapeType
    {
        Cube,
        Sphere,
        Capsule,
        Polygon,
        BoundingBox,
    };

    class Physics3dShapeInspectorEditor final : public ObjectEditor<physics3d::PhysicsBody::ShapeDefinition>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(Object& shape) noexcept override;
    public:
        RenderResult renderCube(Object& shape) noexcept;
        RenderResult renderSphere(Object& shape) noexcept;
        RenderResult renderCapsule(Object& shape) noexcept;
        RenderResult renderPolygon(Object& shape) noexcept;
        RenderResult renderBoundingBox(Object& shape) noexcept;
    };

    class Physics3dBodyInspectorEditor final : public EntityComponentObjectEditor<physics3d::PhysicsBody>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(physics3d::PhysicsBody::Definition& def) noexcept override;
    };

    class Physics3dCharacterControllerInspectorEditor final : public EntityComponentObjectEditor<physics3d::CharacterController>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(physics3d::CharacterController::Definition& def) noexcept override;
    };

    class Physics3dSystemInspectorEditor final : public SceneComponentObjectEditor<physics3d::PhysicsSystem>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(physics3d::PhysicsSystem::Definition& def) noexcept override;
    private:
        std::string _newLayerName;
    };

#ifdef _DEBUG
    class Physics3dDebugRendererInspectorEditor final : public CameraComponentObjectEditor<physics3d::PhysicsDebugRenderer>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(physics3d::PhysicsDebugRenderer::Definition& def) noexcept override;
    };
#endif
}