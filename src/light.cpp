#include <darmok/light.hpp>
#include <darmok/transform.hpp>
#include <darmok/program.hpp>
#include <darmok/camera.hpp>
#include <darmok/material.hpp>
#include <darmok/vertex.hpp>
#include <darmok/scene.hpp>
#include <darmok/math.hpp>
#include <darmok/shadow.hpp>
#include <darmok/scene_filter.hpp>
#include <darmok/glm_serialize.hpp>
#include <glm/gtx/matrix_operation.hpp>
#include <glm/gtx/component_wise.hpp>
#include "detail/render_samplers.hpp"
#include <darmok/color.hpp>
#include <darmok/color_fwd.hpp>
#include <darmok/convert.hpp>
#include <darmok/expected.hpp>
#include <darmok/protobuf/light.pb.h>
#include <darmok/scene_fwd.hpp>
#include <bgfx/bgfx.h>
#include <bgfx/defines.h>
#include <cstddef>
#include <cstdint>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <string>
#include <vector>

namespace darmok
{
    PointLight::PointLight(float intensity, const Color3& color, float range) noexcept
        : _intensity{ intensity }
        , _color{ color }
        , _range{ range }
        , _shadow{ LightDefinition::NoShadow }
    {
    }

    PointLight& PointLight::setIntensity(float intensity) noexcept
    {
        _intensity = intensity;
        return *this;
    }

    PointLight& PointLight::setRange(float range) noexcept
    {
        _range = range;
        return *this;
    }

    PointLight& PointLight::setColor(const Color3& color) noexcept
    {
        _color = color;
        return *this;
    }

    PointLight& PointLight::setShadowType(ShadowType type) noexcept
    {
        _shadow = type;
        return *this;
    }

    float PointLight::getIntensity() const noexcept
    {
        return _intensity;
    }

    float PointLight::getRange() const noexcept
    {
        return _range;
    }

    const Color3& PointLight::getColor() const noexcept
    {
        return _color;
    }

    ShadowType PointLight::getShadowType() const noexcept
    {
        return _shadow;
    }

    expected<void, std::string> PointLight::load(const Definition& def)
    {
		setIntensity(def.intensity());
		setColor(convert<Color3>(def.color()));
		setRange(def.range());
		setShadowType(def.shadow_type());
        return {};
    }

    PointLight::Definition PointLight::createDefinition() noexcept
    {
        Definition def;
        def.set_intensity(1.F);
        *def.mutable_color() = convert<protobuf::Color3>(Colors::white3());
        return def;
    }

    DirectionalLight::DirectionalLight(float intensity) noexcept
        : _intensity{ intensity }
        , _color{ Colors::white3() }
        , _shadow{ LightDefinition::NoShadow }
    {
    }

    DirectionalLight& DirectionalLight::setIntensity(float intensity) noexcept
    {
        _intensity = intensity;
        return *this;
    }

    DirectionalLight& DirectionalLight::setColor(const Color3& color) noexcept
    {
        _color = color;
        return *this;
    }

    DirectionalLight& DirectionalLight::setShadowType(ShadowType type) noexcept
    {
        _shadow = type;
        return *this;
    }

    const Color3& DirectionalLight::getColor() const noexcept
    {
        return _color;
    }

    float DirectionalLight::getIntensity() const noexcept
    {
        return _intensity;
    }

    ShadowType DirectionalLight::getShadowType() const noexcept
    {
        return _shadow;
    }

    expected<void, std::string> DirectionalLight::load(const Definition& def)
    {
        setIntensity(def.intensity());
        setColor(convert<Color3>(def.color()));
        setShadowType(def.shadow_type());
        return {};
    }

    DirectionalLight::Definition DirectionalLight::createDefinition() noexcept
    {
        Definition def;
        def.set_intensity(1.F);
        *def.mutable_color() = convert<protobuf::Color3>(Colors::white3());
        return def;
    }

    AmbientLight::AmbientLight(float intensity) noexcept
        : _intensity(intensity)
        , _color(Colors::white3())
    {
    }

    AmbientLight& AmbientLight::setIntensity(float intensity) noexcept
    {
        _intensity = intensity;
        return *this;
    }

    AmbientLight& AmbientLight::setColor(const Color3& color) noexcept
    {
        _color = color;
        return *this;
    }

    const Color3& AmbientLight::getColor() const noexcept
    {
        return _color;
    }

    float AmbientLight::getIntensity() const noexcept
    {
        return _intensity;
    }

    expected<void, std::string> AmbientLight::load(const Definition& def)
    {
        setIntensity(def.intensity());
        setColor(convert<Color3>(def.color()));
        return {};
    }

    AmbientLight::Definition AmbientLight::createDefinition() noexcept
    {
        Definition def;
        def.set_intensity(1.F);
        *def.mutable_color() = convert<protobuf::Color3>(Colors::white3());
        return def;
    }

    SpotLight::SpotLight(float intensity, const Color3& color, float range) noexcept
        : _intensity{intensity}, _color{color}, _range{range}, _coneAngle{glm::radians(30.F)}, _innerConeAngle{0.F}, _shadow{LightDefinition::NoShadow}
    {
    }

    SpotLight& SpotLight::setIntensity(float intensity) noexcept
    {
        _intensity = intensity;
        return *this;
    }

    SpotLight& SpotLight::setColor(const Color3& color) noexcept
    {
        _color = color;
        return *this;
    }

    SpotLight& SpotLight::setRange(float range) noexcept
    {
        _range = range;
        return *this;
    }

    SpotLight& SpotLight::setConeAngle(float angle) noexcept
    {
        _coneAngle = angle;
        return *this;
    }

    SpotLight& SpotLight::setInnerConeAngle(float angle) noexcept
    {
        _innerConeAngle = angle;
        return *this;
    }

    SpotLight& SpotLight::setShadowType(ShadowType type) noexcept
    {
        _shadow = type;
        return *this;
    }

    const Color3& SpotLight::getColor() const noexcept
    {
        return _color;
    }

    float SpotLight::getIntensity() const noexcept
    {
        return _intensity;
    }

    float SpotLight::getRange() const noexcept
    {
        return _range;
    }

    float SpotLight::getConeAngle() const noexcept
    {
        return _coneAngle;
    }

    float SpotLight::getInnerConeAngle() const noexcept
    {
        return _innerConeAngle;
    }

    ShadowType SpotLight::getShadowType() const noexcept
    {
        return _shadow;
    }

    expected<void, std::string> SpotLight::load(const Definition& def)
    {
        setIntensity(def.intensity());
        setColor(convert<Color3>(def.color()));
        setRange(def.range());
        setInnerConeAngle(def.inner_cone_angle());
        setConeAngle(def.cone_angle());
        setShadowType(def.shadow_type());
        return {};
    }

    SpotLight::Definition SpotLight::createDefinition() noexcept
    {
        Definition def;
        def.set_intensity(1.F);
        *def.mutable_color() = convert<protobuf::Color3>(Colors::white3());
        return def;
    }

    LightingRenderComponent::Definition LightingRenderComponent::createDefinition() noexcept
    {
        Definition def;
        return def;
    }

    LightingRenderComponent::LightingRenderComponent() noexcept
        : _lightCount{ 0 }
        , _ambientLightData{ 0 }
        , _camPos{ 0 }
    {

       _dirLightsLayout.begin()
            .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 3, bgfx::AttribType::Uint8)
            .add(bgfx::Attrib::Color1, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color2, 3, bgfx::AttribType::Float)
            .end();

        _pointLightsLayout.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color1, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color2, 3, bgfx::AttribType::Float)
            .end();

        _spotLightsLayout.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 3, bgfx::AttribType::Uint8)
            .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color1, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Weight, 3, bgfx::AttribType::Float)
            .end();

        createHandles();
    }

    LightingRenderComponent::~LightingRenderComponent() noexcept
    {
        destroyHandles();
    }

    expected<void, std::string> LightingRenderComponent::init(Camera& cam, Scene& scene, App& app) noexcept
    {
        _scene = scene;
        _cam = cam;
        // shutdown destroys the handles, init can run again on the same component
        destroyHandles();
        createHandles();
        return {};
    }

    expected<void, std::string> LightingRenderComponent::load(const Definition& def) noexcept
    {
        return {};
    }

    void LightingRenderComponent::createHandles() noexcept
    {
        _pointLightBuffer = { 1, _pointLightsLayout, BGFX_BUFFER_COMPUTE_READ | BGFX_BUFFER_ALLOW_RESIZE };
        _dirLightBuffer = { 1, _dirLightsLayout, BGFX_BUFFER_COMPUTE_READ | BGFX_BUFFER_ALLOW_RESIZE };
        _spotLightBuffer = { 1, _spotLightsLayout, BGFX_BUFFER_COMPUTE_READ | BGFX_BUFFER_ALLOW_RESIZE };
        _lightCountUniform = { "u_lightCountVec", bgfx::UniformType::Vec4 };
        _ambientLightUniform = {"u_ambientLight", bgfx::UniformType::Vec4};
        _normalMatrixUniform = { "u_normalMatrix", bgfx::UniformType::Mat3 };
    }

    void LightingRenderComponent::destroyHandles() noexcept
    {
        _lightCountUniform.reset();
        _ambientLightUniform.reset();
        _normalMatrixUniform.reset();
        _pointLightBuffer.reset();
        _dirLightBuffer.reset();
        _spotLightBuffer.reset();
    }

    expected<void, std::string> LightingRenderComponent::shutdown() noexcept
    {
        destroyHandles();
        return {};
    }

    
    struct LightShadowBufferElement final
    {
        ShadowType shadowType = protobuf::Light::NoShadow;
        uint32_t shadowMapIndex = -1;
    };

    struct DirectionalLightBufferElement final
    {
        glm::vec3 dir{0.F};
        glm::vec3 color{1.F};
        LightShadowBufferElement shadow;
    };

    size_t LightingRenderComponent::updateDirLights() noexcept
    {
        std::vector<DirectionalLightBufferElement> elms;
        auto const shadow = _cam->getComponent<ShadowRenderer>();
        for(auto const entity : _cam->getEntities<DirectionalLight>())
        {
            auto& elm = elms.emplace_back();
            auto const trans = _scene->getComponent<const Transform>(entity);
            if (trans)
            {
                // elm.dir = -glm::normalize(trans->getWorldPosition());
                elm.dir = trans->getWorldDirection();
            }
            const auto& light = _scene->getComponent<const DirectionalLight>(entity).value();
            auto const intensity = light.getIntensity();
            elm.color = Colors::normalize(light.getColor()) * intensity;
            elm.shadow.shadowType = light.getShadowType();
            if (shadow)
            {
                elm.shadow.shadowMapIndex = shadow->getDirectionalLightShadowMapIndex(entity);
            }
        }

        if(!elms.empty())
        {
            const auto* data = bgfx::copy(&elms.front(), sizeof(DirectionalLightBufferElement) * elms.size());
            bgfx::update(_dirLightBuffer, 0, data);
        }

        return elms.size();
    }

    struct PointLightBufferElement final
    {
        glm::vec3 pos{0.F};
        glm::vec3 intensity{1.F};
        float range = 0.F;
        LightShadowBufferElement shadow;
    };

    size_t LightingRenderComponent::updatePointLights() noexcept
    {
        std::vector<PointLightBufferElement> elms;
        auto const shadow = _cam->getComponent<ShadowRenderer>();
        for(auto const entity : _cam->getEntities<PointLight>())
        {
            auto& elm = elms.emplace_back();
            const auto& light = _scene->getComponent<const PointLight>(entity).value();
            auto const trans = _scene->getComponent<const Transform>(entity);
            float scale = 1.F;
            if (trans)
            {
                elm.pos = trans->getWorldPosition();
                scale = glm::compMax(trans->getWorldScale());
            }
            elm.intensity = Colors::normalize(light.getColor()) * light.getIntensity();
            elm.range = light.getRange() * scale;
            elm.shadow.shadowType = light.getShadowType();
            if(shadow)
            {
                elm.shadow.shadowMapIndex = shadow->getPointLightShadowMapIndex(entity);
            }
        }

        if (!elms.empty())
        {
            const auto* data = bgfx::copy(&elms.front(), sizeof(PointLightBufferElement) * elms.size());
            bgfx::update(_pointLightBuffer, 0, data);
        }

        return elms.size();
    }

    struct SpotLightBufferElement final
    {
        glm::vec3 pos{0.F};
        glm::vec3 direction{0.F, 0.F, 1.F};
        glm::vec3 intensity;
        float range = 0.F;
        float coneAngle = 0.F;
        float innerConeAngle = 0.F;
        LightShadowBufferElement shadow;
    };

    size_t LightingRenderComponent::updateSpotLights() noexcept
    {
        std::vector<SpotLightBufferElement> elms;
        auto const shadow = _cam->getComponent<ShadowRenderer>();
        for(auto const entity : _cam->getEntities<SpotLight>())
        {
            auto& elm = elms.emplace_back();
            const auto& light = _scene->getComponent<const SpotLight>(entity).value();
            auto const trans = _scene->getComponent<const Transform>(entity);
            float scale = 1.F;
            if (trans)
            {
                elm.pos = trans->getWorldPosition();
                scale = glm::compMax(trans->getWorldScale());
                elm.direction = trans->getWorldDirection();
            }
            elm.intensity = Colors::normalize(light.getColor()) * light.getIntensity();
            elm.range = light.getRange() * scale;
            elm.coneAngle = light.getConeAngle();
            elm.innerConeAngle = light.getInnerConeAngle();
            elm.shadow.shadowType = light.getShadowType();
            if(shadow)
            {
                elm.shadow.shadowMapIndex = shadow->getSpotLightShadowMapIndex(entity);
            }
        }

        if(!elms.empty())
        {
            const auto* data = bgfx::copy(&elms.front(), sizeof(SpotLightBufferElement) * elms.size());
            bgfx::update(_spotLightBuffer, 0, data);
        }

        return elms.size();
    }

    void LightingRenderComponent::updateAmbientLights() noexcept
    {
        auto const entities = _cam->getEntities<AmbientLight>();
        _ambientLightData = glm::vec4{0.F};
        for(auto const entity : entities)
        {
            const auto& ambientLight = _scene->getComponent<const AmbientLight>(entity).value();
            auto const c = Colors::normalize(ambientLight.getColor()) * ambientLight.getIntensity();
            _ambientLightData += glm::vec4{c, 0.F};
        }
    }

    expected<void, std::string> LightingRenderComponent::update(float deltaTime) noexcept
    {
        if (!_scene)
        {
            return unexpected<std::string>{ "scene not loaded" };
        }

        _lightCount.x = static_cast<float>(updateDirLights());
        _lightCount.y = static_cast<float>(updatePointLights());
        _lightCount.z = static_cast<float>(updateSpotLights());
        updateAmbientLights();
        return {};
    }

    expected<void, std::string> LightingRenderComponent::beforeRenderEntity(Entity entity, const RenderContext& ctx) noexcept
    {
        glm::mat3 normalMatrix{1.F};
        if(auto const trans = _scene->getComponent<Transform>(entity))
        {
            normalMatrix = glm::transpose(glm::adjugate(glm::mat3(trans->getWorldMatrix())));
        }
        ctx.encoder.setUniform(_normalMatrixUniform, glm::value_ptr(normalMatrix));

        return {};
    }

    expected<void, std::string> LightingRenderComponent::beforeRenderLight(const RenderContext& ctx) noexcept
    {
        ctx.encoder.setBuffer(RenderSamplers::LIGHTS_POINT, _pointLightBuffer, bgfx::Access::Read);
        ctx.encoder.setBuffer(RenderSamplers::LIGHTS_DIR, _dirLightBuffer, bgfx::Access::Read);
        ctx.encoder.setBuffer(RenderSamplers::LIGHTS_SPOT, _spotLightBuffer, bgfx::Access::Read);

        ctx.encoder.setUniform(_lightCountUniform, glm::value_ptr(_lightCount));
        ctx.encoder.setUniform(_ambientLightUniform, glm::value_ptr(_ambientLightData));

        return {};
    }

}
