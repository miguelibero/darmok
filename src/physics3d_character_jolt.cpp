#include "detail/physics3d_character_jolt.hpp"
#include "detail/physics3d_jolt.hpp"
#include <Jolt/Physics/PhysicsSystem.h>
#include <cstdint>
#include <darmok/convert.hpp>
#include <darmok/expected.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/physics3d.hpp>
#include <darmok/physics3d_character.hpp>
#include <darmok/scene_fwd.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/shape.hpp>
#include <darmok/stream.hpp>
#include <darmok/string.hpp>
#include <darmok/transform.hpp>
#include <entt/entity/entity.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/fwd.hpp>
#include <glm/trigonometric.hpp>
#include <memory>
#include <string>
#include <utility>

namespace darmok::physics3d
{
    CharacterControllerImpl::CharacterControllerImpl(Definition def) noexcept
        : _def{std::move(def)}, _jolt{nullptr}
    {
    }

    CharacterControllerImpl::~CharacterControllerImpl() noexcept
    {
        shutdown();
    }

    PhysicsSystemImpl& CharacterControllerImpl::getSystemImpl() noexcept
    {
        return _system->getImpl();
    }

    expected<void, std::string> CharacterControllerImpl::init(Entity entity, CharacterController& ctrl, PhysicsSystem& system) noexcept
    {
        if(_system)
        {
            shutdown();
        }
        _system = system;
        _ctrl = ctrl;
        _entity = entity;
        return doLoad(entity);
    }

    void CharacterControllerImpl::rebind(CharacterController& ctrl) noexcept
    {
        if(!_ctrl)
        {
            return;
        }
        _ctrl = ctrl;
        if(_jolt != nullptr)
        {
            _jolt->SetUserData(reinterpret_cast<uint64_t>(&ctrl));
        }
    }

    expected<void, std::string> CharacterControllerImpl::load(const Definition& def, Entity entity) noexcept
    {
        _def = def;
        return doLoad(entity);
    }

    expected<void, std::string> CharacterControllerImpl::doLoad(Entity entity) noexcept
    {
        if(entity != entt::null)
        {
            return update(entity, 0.F);
        }
        return {};
    }

    void CharacterControllerImpl::shutdown() noexcept
    {
        _jolt = nullptr;
        _system.reset();
        _ctrl.reset();
    }

    bool CharacterControllerImpl::isGrounded() const noexcept
    {
        auto const state = getGroundState();
        return state == GroundState::Grounded;
    }

    GroundState CharacterControllerImpl::getGroundState() const noexcept
    {
        if(_jolt == nullptr)
        {
            return GroundState::NotSupported;
        }
        return static_cast<GroundState>(_jolt->GetGroundState());
    }

    glm::vec3 CharacterControllerImpl::getPosition() const noexcept
    {
        if(_jolt == nullptr)
        {
            return glm::vec3(0);
        }
        return convert<glm::vec3>(_jolt->GetPosition());
    }

    void CharacterControllerImpl::setPosition(const glm::vec3& pos) noexcept
    {
        auto const rb = getPhysicsBody();
        if(rb && rb->isEnabled())
        {
            rb->setPosition(pos);
        }
        if(_jolt != nullptr)
        {
            _jolt->SetPosition(convert<JPH::Vec3>(pos));
        }
    }

    void CharacterControllerImpl::setLinearVelocity(const glm::vec3& velocity) noexcept
    {
        auto const rb = getPhysicsBody();
        if(rb && rb->isEnabled())
        {
            rb->setLinearVelocity(velocity);
        }
        if(_jolt != nullptr)
        {
            _jolt->SetLinearVelocity(convert<JPH::Vec3>(velocity));
        }
    }

    glm::vec3 CharacterControllerImpl::getLinearVelocity() const noexcept
    {
        if(_jolt == nullptr)
        {
            return glm::vec3(0);
        }
        return convert<glm::vec3>(_jolt->GetLinearVelocity());
    }

    glm::quat CharacterControllerImpl::getRotation() const noexcept
    {
        if(_jolt == nullptr)
        {
            return glm::vec3(0);
        }
        return convert<glm::quat>(_jolt->GetRotation());
    }

    void CharacterControllerImpl::setRotation(const glm::quat& rot) noexcept
    {
        auto const rb = getPhysicsBody();
        if(rb && rb->isEnabled())
        {
            rb->setRotation(rot);
        }
        if(_jolt != nullptr)
        {
            _jolt->SetRotation(convert<JPH::Quat>(rot));
        }
    }

    glm::vec3 CharacterControllerImpl::getGroundVelocity() const noexcept
    {
        if(_jolt == nullptr)
        {
            return glm::vec3(0);
        }
        return convert<glm::vec3>(_jolt->GetGroundVelocity());
    }

    glm::vec3 CharacterControllerImpl::getGroundNormal() const noexcept
    {
        if(_jolt == nullptr)
        {
            return glm::vec3(0);
        }
        return convert<glm::vec3>(_jolt->GetGroundNormal());
    }

    glm::vec3 CharacterControllerImpl::getGroundPosition() const noexcept
    {
        if(_jolt == nullptr)
        {
            return glm::vec3(0);
        }
        return convert<glm::vec3>(_jolt->GetGroundPosition());
    }

    PhysicsShape CharacterControllerImpl::getShape() const noexcept
    {
        return darmok::convert<PhysicsShape>(_def.shape());
    }

    void CharacterControllerImpl::setDelegate(Delegate& dlg) noexcept
    {
        _delegate = dlg;
        _delegatePointer.reset();
    }

    void CharacterControllerImpl::setDelegate(std::unique_ptr<Delegate>&& dlg) noexcept
    {
        _delegate = *dlg;
        _delegatePointer = std::move(dlg);
    }

    OptionalRef<CharacterControllerImpl::Delegate> CharacterControllerImpl::getDelegate() const noexcept
    {
        return _delegate;
    }

    OptionalRef<PhysicsBody> CharacterControllerImpl::getPhysicsBody() const noexcept
    {
        if(!_ctrl || !_system)
        {
            return nullptr;
        }
        auto const scene = _system->getScene();
        if(!scene)
        {
            return nullptr;
        }
        // the component address can change when the storage grows, so use the stored entity
        auto const entity = _entity != entt::null ? _entity : scene->getEntity(*_ctrl);
        return scene->getComponent<PhysicsBody>(entity);
    }

    void CharacterControllerImpl::OnAdjustBodyVelocity(const JPH::CharacterVirtual* /*character*/, const JPH::Body& body2, JPH::Vec3& linearVelocity, JPH::Vec3& angularVelocity) noexcept
    {
        StreamUtils::tryLog([&]
        {
            if(!_delegate || !_ctrl || !_system)
            {
                return;
            }

            auto const body = getSystemImpl().getPhysicsBody(body2);
            if(!body)
            {
                return;
            }
            auto linv = convert<glm::vec3>(linearVelocity);
            auto angv = convert<glm::vec3>(angularVelocity);
            auto result = _delegate->onAdjustBodyVelocity(*_ctrl, *body, linv, angv);
            if(!result)
            {
                _pendingErrors.push_back("onAdjustBodyVelocity: " + result.error());
            }
            linearVelocity = convert<JPH::Vec3>(linv);
            angularVelocity = convert<JPH::Vec3>(angv);
        });
    }

    bool CharacterControllerImpl::OnContactValidate(const JPH::CharacterVirtual* /*inCharacter*/, const JPH::CharacterContact& inContact) noexcept
    {
        if(!_delegate || !_ctrl || !_system)
        {
            return true;
        }
        auto const body = getSystemImpl().getPhysicsBody(inContact.mBodyB);
        if(!body)
        {
            return true;
        }
        auto result = _delegate->onContactValidate(*_ctrl, body.value());
        if(!result)
        {
            _pendingErrors.push_back("onContactValidate: " + result.error());
            return true;
        }
        return *result;
    }

    void CharacterControllerImpl::OnContactAdded(const JPH::CharacterVirtual* /*inCharacter*/, const JPH::CharacterContact& inContact, JPH::CharacterContactSettings& ioSettings) noexcept
    {
        StreamUtils::tryLog([&]
        {
            if(!_delegate || !_ctrl || !_system)
            {
                return;
            }
            auto const body = getSystemImpl().getPhysicsBody(inContact.mBodyB);
            if(!body)
            {
                return;
            }

            Contact const contact{.position = convert<glm::vec3>(inContact.mPosition), .normal = convert<glm::vec3>(inContact.mContactNormal)};
            CharacterContactSettings darmokSettings{
                .canPushCharacter = ioSettings.mCanPushCharacter,
                .canReceiveImpulses = ioSettings.mCanReceiveImpulses,
            };
            auto result = _delegate->onContactAdded(*_ctrl, *body, contact, darmokSettings);
            if(!result)
            {
                _pendingErrors.push_back("onContactAdded: " + result.error());
            }
            ioSettings.mCanPushCharacter = darmokSettings.canPushCharacter;
            ioSettings.mCanReceiveImpulses = darmokSettings.canReceiveImpulses;
        });
    }

    void CharacterControllerImpl::OnContactSolve(const JPH::CharacterVirtual* /*character*/, const JPH::BodyID& bodyID2, const JPH::SubShapeID& /*subShapeID2*/, JPH::RVec3Arg contactPosition, JPH::Vec3Arg contactNormal, JPH::Vec3Arg contactVelocity, const JPH::PhysicsMaterial* /*contactMaterial*/, JPH::Vec3Arg characterVelocity, JPH::Vec3& newCharacterVelocity) noexcept
    {
        StreamUtils::tryLog([&]
        {
            if(!_delegate || !_ctrl || !_system)
            {
                return;
            }
            auto const body = getSystemImpl().getPhysicsBody(bodyID2);
            if(!body)
            {
                return;
            }
            Contact const contact{.position = convert<glm::vec3>(contactPosition), .normal = convert<glm::vec3>(contactNormal), .velocity = convert<glm::vec3>(contactVelocity)};
            auto charVel = convert<glm::vec3>(characterVelocity);
            auto result = _delegate->onContactSolve(*_ctrl, *body, contact, charVel);
            if(!result)
            {
                _pendingErrors.push_back("onContactSolve: " + result.error());
            }
            newCharacterVelocity = convert<JPH::Vec3>(charVel);
        });
    }

    expected<void, std::string> CharacterControllerImpl::tryCreateCharacter(Transform& trans) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(_jolt != nullptr)
            {
                return {};
            }
            if(!_system)
            {
                return unexpected<std::string>{"uninitialized"};
            }
            auto const joltSystem = getSystemImpl().getJolt();
            if(!joltSystem)
            {
                return unexpected<std::string>{"missing jolt system"};
            }
            auto transResult = getSystemImpl().tryLoadTransform(trans);
            if(!transResult)
            {
                return unexpected{std::move(transResult).error()};
            }
            auto const joltTrans = std::move(transResult).value();
            auto convertResult = JoltUtils::convert(convert<PhysicsShape>(_def.shape()), joltTrans.scale);
            if(!convertResult)
            {
                return unexpected{std::move(convertResult).error()};
            }

            const JPH::Ref<JPH::CharacterVirtualSettings> settings = new JPH::CharacterVirtualSettings();
            settings->mMaxSlopeAngle = _def.max_slope_angle();
            settings->mMaxStrength = _def.max_strength();
            settings->mShape = convertResult.value();
            settings->mBackFaceMode = static_cast<JPH::EBackFaceMode>(_def.back_face_mode());
            settings->mCharacterPadding = _def.padding();
            settings->mPenetrationRecoverySpeed = _def.penetration_recovery_speed();
            settings->mPredictiveContactDistance = _def.predictive_contact_distance();
            settings->mSupportingVolume = convert<JPH::Plane>(convert<Plane>(_def.supporting_plane()));
            settings->mUp = convert<JPH::Vec3>(darmok::convert<glm::vec3>(_def.up()));

            auto const userData = (uint64_t)_ctrl.ptr();
            _jolt = new JPH::CharacterVirtual(settings, joltTrans.position, joltTrans.rotation, userData, joltSystem.ptr());
            _jolt->SetListener(this);
            return {};
        });
    }

    expected<void, std::string> CharacterControllerImpl::update(Entity entity, float deltaTime) noexcept
    {
        if(!_pendingErrors.empty())
        {
            auto err = StringUtils::joinErrors(_pendingErrors);
            _pendingErrors.clear();
            return unexpected{std::move(err)};
        }
        if(!_system)
        {
            return unexpected<std::string>{"missing system"};
        }
        auto& scene = *_system->getScene();
        auto& trans = scene.getOrAddComponent<Transform>(entity);

        auto createResult = tryCreateCharacter(trans);
        if(!createResult)
        {
            return createResult;
        }
        if(_jolt == nullptr)
        {
            return unexpected<std::string>{"missing jolt controller"};
        }

        auto const joltSystem = getSystemImpl().getJolt();
        if(!joltSystem)
        {
            return unexpected<std::string>{"missing jolt system"};
        }

        JPH::IgnoreMultipleBodiesFilter bodyFilter;

        auto const rb = getPhysicsBody();
        if(rb)
        {
            const auto& bodyId = rb->getImpl().getBodyId();
            bodyFilter.IgnoreBody(bodyId);
        }
        JPH::CharacterVirtual::ExtendedUpdateSettings const updateSettings;

        auto const layer = _def.layer();

        auto const gravity = -_jolt->GetUp() * joltSystem->GetGravity().Length();
        _jolt->ExtendedUpdate(deltaTime, gravity, updateSettings,
                              joltSystem->GetDefaultBroadPhaseLayerFilter(layer),
                              joltSystem->GetDefaultLayerFilter(layer),
                              bodyFilter, {}, getSystemImpl().getTempAllocator());

        // the controller drives the rigid body, so that sensors and contacts see the character
        if(rb && rb->isEnabled())
        {
            auto& iface = joltSystem->GetBodyInterface();
            const auto& bodyId = rb->getImpl().getBodyId();
            iface.SetPositionAndRotation(bodyId, _jolt->GetPosition(), _jolt->GetRotation(), JPH::EActivation::Activate);
            iface.SetLinearVelocity(bodyId, _jolt->GetLinearVelocity());
        }

        // if the entity has a rigid body, that component will update the transform
        if(!getPhysicsBody())
        {
            getSystemImpl().updateTransform(trans, _jolt->GetWorldTransform());
        }

        return {};
    }

    CharacterController::CharacterController() noexcept
        : _impl{std::make_unique<CharacterControllerImpl>(createDefinition())}
    {
    }

    CharacterController::CharacterController(const Definition& def) noexcept
        : _impl{std::make_unique<CharacterControllerImpl>(def)}
    {
    }

    CharacterController::CharacterController(const PhysicsShape& shape) noexcept
    {
        auto def = createDefinition();
        *def.mutable_shape() = convert<protobuf::PhysicsShape>(shape);
        _impl = std::make_unique<CharacterControllerImpl>(def);
    }

    CharacterController::~CharacterController() noexcept = default;
    // the registry moves components around, the jolt character and the impl point to the component
    CharacterController::CharacterController(CharacterController&& other) noexcept
        : _impl{std::move(other._impl)}
    {
        if(_impl)
        {
            _impl->rebind(*this);
        }
    }

    CharacterController& CharacterController::operator=(CharacterController&& other) noexcept
    {
        if(this != &other)
        {
            _impl = std::move(other._impl);
            if(_impl)
            {
                _impl->rebind(*this);
            }
        }
        return *this;
    }

    expected<void, std::string> CharacterController::load(const Definition& def, IComponentLoadContext& context) noexcept
    {
        auto const entity = context.getScene().getEntity(*this);
        return _impl->load(def, entity);
    }

    CharacterControllerImpl& CharacterController::getImpl() noexcept
    {
        return *_impl;
    }

    const CharacterControllerImpl& CharacterController::getImpl() const noexcept
    {
        return *_impl;
    }

    bool CharacterController::isGrounded() const noexcept
    {
        return _impl->isGrounded();
    }

    GroundState CharacterController::getGroundState() const noexcept
    {
        return _impl->getGroundState();
    }

    std::string CharacterController::getGroundStateName(GroundState state) noexcept
    {
        return JPH::CharacterBase::sToString(static_cast<JPH::CharacterBase::EGroundState>(state));
    }

    CharacterController::Definition CharacterController::createDefinition() noexcept
    {
        Definition def;
        *def.mutable_shape() = PhysicsBody::createCharacterShapeDefinition();
        *def.mutable_supporting_plane() = PhysicsBody::createSupportingPlaneDefinition();
        def.mutable_up()->set_y(1.0F);
        def.set_max_slope_angle(glm::radians(50.F));

        def.set_max_strength(100.0F);
        def.set_back_face_mode(Definition::CollideWithBackFaces);
        def.set_padding(0.02F);
        def.set_penetration_recovery_speed(1.0F);
        def.set_predictive_contact_distance(0.1F);
        return def;
    }

    CharacterController& CharacterController::setLinearVelocity(const glm::vec3& velocity) noexcept
    {
        _impl->setLinearVelocity(velocity);
        return *this;
    }

    glm::vec3 CharacterController::getLinearVelocity() const noexcept
    {
        return _impl->getLinearVelocity();
    }

    CharacterController& CharacterController::setPosition(const glm::vec3& pos) noexcept
    {
        _impl->setPosition(pos);
        return *this;
    }

    glm::vec3 CharacterController::getPosition() const noexcept
    {
        return _impl->getPosition();
    }

    CharacterController& CharacterController::setRotation(const glm::quat& rot) noexcept
    {
        _impl->setRotation(rot);
        return *this;
    }

    glm::quat CharacterController::getRotation() const noexcept
    {
        return _impl->getRotation();
    }

    glm::vec3 CharacterController::getGroundNormal() const noexcept
    {
        return _impl->getGroundNormal();
    }

    glm::vec3 CharacterController::getGroundPosition() const noexcept
    {
        return _impl->getGroundPosition();
    }

    glm::vec3 CharacterController::getGroundVelocity() const noexcept
    {
        return _impl->getGroundVelocity();
    }

    PhysicsShape CharacterController::getShape() const noexcept
    {
        return _impl->getShape();
    }

    CharacterController& CharacterController::setDelegate(Delegate& dlg) noexcept
    {
        _impl->setDelegate(dlg);
        return *this;
    }

    CharacterController& CharacterController::setDelegate(std::unique_ptr<Delegate>&& dlg) noexcept
    {
        _impl->setDelegate(std::move(dlg));
        return *this;
    }

    OptionalRef<CharacterControllerImpl::Delegate> CharacterController::getDelegate() const noexcept
    {
        return _impl->getDelegate();
    }
} // namespace darmok::physics3d
