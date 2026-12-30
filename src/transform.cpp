#include <darmok/glm_serialize.hpp>
#include <darmok/math.hpp>
#include <darmok/protobuf/scene.pb.h>
#include <darmok/scene.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/transform.hpp>

#include <cstdlib>
#include <darmok/convert.hpp>
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/scene_fwd.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_projection.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/euler_angles.hpp>
#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtx/norm.hpp>
#include <glm/gtx/rotate_vector.hpp>
#include <glm/gtx/string_cast.hpp>
#include <glm/matrix.hpp>
#include <string>

using namespace entt::literals;

namespace darmok
{
    ConstTransformDefinitionWrapper::ConstTransformDefinitionWrapper(const Definition& def) noexcept
        : _def{def}
    {
    }

    glm::mat4 ConstTransformDefinitionWrapper::getLocalMatrix() noexcept
    {
        return Math::transform(
            convert<glm::vec3>(_def.position()),
            convert<glm::quat>(_def.rotation()),
            convert<glm::vec3>(_def.scale()));
    }

    TransformDefinitionWrapper::TransformDefinitionWrapper(Definition& def) noexcept
        : ConstTransformDefinitionWrapper(def), _def{def}
    {
    }

    TransformDefinitionWrapper& TransformDefinitionWrapper::setLocalMatrix(const glm::mat4& mat) noexcept
    {
        glm::vec3 pos;
        glm::quat rot;
        glm::vec3 scale;
        Math::decompose(mat, pos, rot, scale);
        *_def.mutable_position() = convert<protobuf::Vec3>(pos);
        *_def.mutable_rotation() = convert<protobuf::Quat>(rot);
        *_def.mutable_scale() = convert<protobuf::Vec3>(scale);
        return *this;
    }

    TransformDefinitionWrapper& TransformDefinitionWrapper::setParent(EntityId parentEntity) noexcept
    {
        _def.set_parent(parentEntity);
        return *this;
    }

    TransformDefinitionWrapper& TransformDefinitionWrapper::setName(const std::string& name) noexcept
    {
        _def.set_name(name);
        return *this;
    }

    Transform::Transform(const glm::mat4& mat, const OptionalRef<Transform>& parent) noexcept
        : _position{}, _rotation{}, _scale{1.F}, _localMatrix{1.F}, _localInverse{1.F}, _worldMatrix{1.F}, _worldInverse{1.F}, _matrixChanged{false}, _parentChanged{false}
    {
        setParent(parent);
        setLocalMatrix(mat);
    }

    Transform::Transform(const glm::vec3& position, const glm::quat& rotation, const glm::vec3& scale, const OptionalRef<Transform>& parent) noexcept
        : _position{position}, _rotation{rotation}, _scale{scale}, _localMatrix{1.F}, _localInverse{1.F}, _worldMatrix{1.F}, _worldInverse{1.F}, _matrixChanged{true}, _parentChanged{false}
    {
        setParent(parent);
    }

    Transform::~Transform() noexcept
    {
        if(_parent)
        {
            _parent->_children.erase(*this);
        }
        for(const auto& child : Children{_children})
        {
            child.get().setParent(nullptr);
        }
    }

    Transform& Transform::operator=(const Transform& other) noexcept
    {
        if(this != &other)
        {
            _name = other._name;
            _position = other._position;
            _rotation = other._rotation;
            _scale = other._scale;
            setMatrixChanged();
        }
        return *this;
    }

    void Transform::reset() noexcept
    {
        _position = glm::vec3{};
        _rotation = glm::quat{};
        _scale = glm::vec3{1.F};
        _localMatrix = glm::mat4{1.F};
        _localInverse = glm::mat4{1.F};
        _matrixChanged = true;
    }

    std::string Transform::toString() const noexcept
    {
        std::string str = glm::to_string(_localMatrix);
        if(!_name.empty())
        {
            str = _name + " " + str;
        }
        return str;
    }

    const std::string& Transform::getName() const noexcept
    {
        return _name;
    }

    Transform& Transform::setName(const std::string& name) noexcept
    {
        _name = name;
        return *this;
    }

    const glm::vec3& Transform::getPosition() const noexcept
    {
        return _position;
    }

    const glm::quat& Transform::getRotation() const noexcept
    {
        return _rotation;
    }

    const glm::vec3& Transform::getScale() const noexcept
    {
        return _scale;
    }

    OptionalRef<Transform> Transform::getParent() const noexcept
    {
        return _parent;
    }

    Transform& Transform::setParent(const OptionalRef<Transform>& parent) noexcept
    {
        if(_parent == parent)
        {
            return *this;
        }

        if(_parent)
        {
            _parent->_children.erase(*this);
        }
        if(parent == this)
        {
            _parent.reset();
        }
        else
        {
            _parent = parent;
        }
        if(_parent)
        {
            _parent->_children.emplace(*this);
        }
        setParentChanged();
        return *this;
    }

    const Transform::Children& Transform::getChildren() const noexcept
    {
        return _children;
    }

    void Transform::setMatrixChanged() noexcept
    {
        _matrixChanged = true;
        setChildrenParentChanged();
    }

    void Transform::setParentChanged() noexcept
    {
        _parentChanged = true;
        setChildrenParentChanged();
    }

    void Transform::setChildrenParentChanged() noexcept
    {
        for(const auto& child : Children{_children})
        {
            child.get().setParentChanged();
        }
    }

    Transform& Transform::setPosition(const glm::vec3& v) noexcept
    {
        if(v != _position)
        {
            _position = v;
            setMatrixChanged();
        }
        return *this;
    }

    Transform& Transform::setForward(const glm::vec3& v) noexcept
    {
        auto up = glm::vec3{0, 1, 0};
        if(glm::length2(v) > 0.F && std::abs(glm::dot(glm::normalize(v), up)) > 0.999F)
        {
            // looking straight up or down, the up vector can not be used
            up = {0, 0, 1};
        }
        return lookDir(v, up);
    }

    Transform& Transform::lookDir(const glm::vec3& v, const glm::vec3& up) noexcept
    {
        if(glm::length2(v) <= 0.F)
        {
            return *this;
        }
        return setRotation(glm::quatLookAt(glm::normalize(v), up));
    }

    Transform& Transform::lookAt(const glm::vec3& v, const glm::vec3& up) noexcept
    {
        return lookDir(v - _position, up);
    }

    glm::vec3 Transform::getEulerAngles() const noexcept
    {
        return glm::eulerAngles(getRotation());
    }

    glm::vec3 Transform::getForward() const noexcept
    {
        static const glm::vec3 dir{0.F, 0.F, 1.F};
        return getRotation() * dir;
    }

    glm::vec3 Transform::getRight() const noexcept
    {
        static const glm::vec3 dir{1.F, 0.F, 0.F};
        return getRotation() * dir;
    }

    glm::vec3 Transform::getUp() const noexcept
    {
        static const glm::vec3 dir{0.F, 1.F, 0.F};
        return getRotation() * dir;
    }

    Transform& Transform::setEulerAngles(const glm::vec3& v) noexcept
    {
        setRotation(glm::quat{v});
        return *this;
    }

    Transform& Transform::rotate(const glm::vec3& v) noexcept
    {
        setRotation(getRotation() * glm::quat{v});
        return *this;
    }

    Transform& Transform::rotateAround(const glm::vec3& point, const glm::vec3& axis, float angle) noexcept
    {
        auto const pos = _position - point;
        auto const quat = glm::angleAxis(angle, glm::normalize(axis));
        setPosition((quat * pos) + point);
        setRotation(quat * _rotation);
        return *this;
    }

    Transform& Transform::setScale(const glm::vec3& v) noexcept
    {
        if(v != _scale)
        {
            _scale = v;
            setMatrixChanged();
        }
        return *this;
    }

    bool Transform::update() noexcept
    {
        if(_matrixChanged)
        {
            _localMatrix = Math::transform(_position, _rotation, _scale);
            _localInverse = glm::inverse(_localMatrix);
        }
        auto changed = _parentChanged || _matrixChanged;
        if(changed)
        {
            _worldMatrix = _localMatrix;
            _worldInverse = _localInverse;
            if(_parent != nullptr)
            {
                _parent->update();
                _worldMatrix = _parent->getWorldMatrix() * _worldMatrix;
                _worldInverse = _worldInverse * _parent->getWorldInverse();
            }
            changed = true;
        }
        _matrixChanged = false;
        _parentChanged = false;
        return changed;
    }

    Transform& Transform::setRotation(const glm::quat& v) noexcept
    {
        if(v != _rotation)
        {
            _rotation = v;
            setMatrixChanged();
        }
        return *this;
    }

    Transform& Transform::setLocalMatrix(const glm::mat4& v) noexcept
    {
        if(_localMatrix != v)
        {
            Math::decompose(v, _position, _rotation, _scale);
            // TODO: optimize calculating inverse in next update
            _localMatrix = v;
            _localInverse = glm::inverse(_localMatrix);
            setParentChanged();
        }

        return *this;
    }

    glm::vec3 Transform::getWorldPosition() const noexcept
    {
        return glm::vec3{_worldMatrix[3]};
    }

    glm::vec3 Transform::getWorldScale() const noexcept
    {
        return {
            glm::length(glm::vec3{_worldMatrix[0]}),
            glm::length(glm::vec3{_worldMatrix[1]}),
            glm::length(glm::vec3{_worldMatrix[2]})};
    }

    glm::quat Transform::getWorldRotation() const noexcept
    {
        return glm::quat_cast(_worldMatrix);
    }

    glm::vec3 Transform::getWorldDirection() const noexcept
    {
        static const glm::vec3 forward{0.F, 0.F, 1.F};
        return getWorldRotation() * forward;
    }

    glm::vec3 Transform::worldToLocalPoint(const glm::vec3& point) const noexcept
    {
        return _worldInverse * glm::vec4{point, 1.F};
    }

    glm::vec3 Transform::localToWorldPoint(const glm::vec3& point) const noexcept
    {
        return _worldMatrix * glm::vec4{point, 1.F};
    }

    const glm::mat4& Transform::getLocalMatrix() const noexcept
    {
        return _localMatrix;
    }

    const glm::mat4& Transform::getLocalInverse() const noexcept
    {
        return _localInverse;
    }

    const glm::mat4& Transform::getWorldMatrix() const noexcept
    {
        return _worldMatrix;
    }

    const glm::mat4& Transform::getWorldInverse() const noexcept
    {
        return _worldInverse;
    }

    expected<void, std::string> Transform::load(const Definition& def, IComponentLoadContext& ctxt)
    {
        setName(def.name());
        setPosition(convert<glm::vec3>(def.position()));
        setRotation(convert<glm::quat>(def.rotation()));
        setScale(convert<glm::vec3>(def.scale()));
        auto const parentEntity = ctxt.getEntity(def.parent());
        auto const parentTrans = ctxt.getScene().getComponent<Transform>(parentEntity);
        setParent(parentTrans);
        return {};
    }

    Transform& Transform::setPositionRotationScale(const Definition& def) noexcept
    {
        _position = convert<glm::vec3>(def.position());
        _rotation = convert<glm::quat>(def.rotation());
        _scale = convert<glm::vec3>(def.scale());
        setMatrixChanged();
        return *this;
    }

    Transform::Definition Transform::createDefinition() noexcept
    {
        Transform::Definition def;
        *def.mutable_scale() = convert<protobuf::Vec3>(glm::vec3{1.F});
        return def;
    }

    Transform::Definition Transform::getDefinition() const noexcept
    {
        Definition def;
        def.set_name(_name);
        *def.mutable_position() = convert<protobuf::Vec3>(_position);
        *def.mutable_rotation() = convert<protobuf::Quat>(_rotation);
        *def.mutable_scale() = convert<protobuf::Vec3>(_scale);
        return def;
    }
} // namespace darmok