#include <cstdint>

#include "detail/render_samplers.hpp"
#include "generated/shaders/core/shadow.h"
#include <algorithm>
#include <array>
#include <bgfx/bgfx.h>
#include <bgfx/defines.h>
#include <cstddef>
#include <darmok/camera.hpp>
#include <darmok/convert.hpp>
#include <darmok/easing.hpp>
#include <darmok/expected.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/light.hpp>
#include <darmok/material.hpp>
#include <darmok/math.hpp>
#include <darmok/mesh.hpp>
#include <darmok/mesh_core.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/program.hpp>
#include <darmok/program_core.hpp>
#include <darmok/render_scene.hpp>
#include <darmok/scene.hpp>
#include <darmok/scene_filter.hpp>
#include <darmok/scene_fwd.hpp>
#include <darmok/shadow.hpp>
#include <darmok/shape.hpp>
#include <darmok/stream.hpp>
#include <darmok/string.hpp>
#include <darmok/texture.hpp>
#include <darmok/transform.hpp>
#include <darmok/vertex.hpp>
#include <entt/entity/entity.hpp>
#include <entt/entity/fwd.hpp>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/scalar_constants.hpp>
#include <glm/ext/vector_uint2.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/matrix.hpp>
#include <memory>
#include <string>
#include <utility>

namespace darmok
{
    ShadowRenderPass::ShadowRenderPass()
    {
    }

    void ShadowRenderPass::configure(Entity entity, uint8_t part) noexcept
    {
        if(_lightEntity == entity && _part == part)
        {
            return;
        }
        _lightEntity = entity;
        _part = part;
        configureView();
    }

    void ShadowRenderPass::init(ShadowRenderer& renderer, uint16_t index) noexcept
    {
        _renderer = renderer;

        bgfx::Attachment attach{};
        attach.init(renderer.getTextureHandle(), bgfx::Access::Write, index);
        _fb = bgfx::createFrameBuffer(1, &attach);
    }

    void ShadowRenderPass::shutdown() noexcept
    {
        if(isValid(_fb))
        {
            bgfx::destroy(_fb);
            _fb.idx = bgfx::kInvalidHandle;
        }
        _renderer.reset();
        _viewId.reset();
    }

    bgfx::ViewId ShadowRenderPass::renderReset(bgfx::ViewId viewId) noexcept
    {
        if(!_renderer)
        {
            return viewId;
        }
        _viewId = viewId;
        configureView();
        return ++viewId;
    }

    void ShadowRenderPass::configureView() noexcept
    {
        StreamUtils::tryLog([&]
        {
            if(!_viewId)
            {
                return;
            }
            auto const viewId = *_viewId;
            std::string name = "Shadow light ";
            if(_lightEntity == entt::null)
            {
                name += "(not used)";
            }
            else
            {
                name += std::to_string(_lightEntity);
                if(_part > 0)
                {
                    name += " part " + std::to_string(_part);
                }
            }
            if(auto const cam = _renderer->getCamera())
            {
                name = cam->getViewName(name);
            }
            bgfx::setViewName(viewId, name.c_str());

            auto const size = _renderer->getDefinition().map_size();
            bgfx::setViewRect(viewId, 0, 0, size, size);
            bgfx::setViewFrameBuffer(viewId, _fb);
            bgfx::setViewClear(viewId, BGFX_CLEAR_DEPTH);
        });
    }

    void ShadowRenderPass::render(bgfx::Encoder& encoder, OptionalRef<MaterialAppComponent> materials) noexcept
    {
        StreamUtils::tryLog([&]
        {
            if(!_viewId)
            {
                return;
            }
            auto const viewId = *_viewId;
            encoder.touch(viewId);

            if(_lightEntity == entt::null || !_renderer || !_renderer->isEnabled())
            {
                return;
            }
            auto const scene = _renderer->getScene();
            if(!scene)
            {
                return;
            }

            auto const lightTrans = scene->getComponent<const Transform>(_lightEntity);
            auto view = _renderer->getLightViewMatrix(lightTrans);
            glm::mat4 proj(1.F);

            if(scene->hasComponent<DirectionalLight>(_lightEntity))
            {
                proj = _renderer->getDirLightProjMatrix(lightTrans, _part);
            }
            else if(auto const spotLight = scene->getComponent<SpotLight>(_lightEntity))
            {
                proj = _renderer->getSpotLightProjMatrix(*spotLight);
            }
            else if(auto const pointLight = scene->getComponent<PointLight>(_lightEntity))
            {
                proj = _renderer->getPointLightProjMatrix(pointLight.value(), _part);
            }
            bgfx::setViewTransform(viewId, glm::value_ptr(view), glm::value_ptr(proj));

            renderEntities(viewId, encoder, materials);
        });
    }

    void ShadowRenderPass::renderEntities(bgfx::ViewId viewId, bgfx::Encoder& encoder, OptionalRef<MaterialAppComponent> materials) noexcept
    {
        static const uint64_t renderState =
            BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS | BGFX_STATE_CULL_CW;

        auto const scene = _renderer->getScene();
        auto const cam = _renderer->getCamera();

        auto const entities = cam->getEntities<Renderable>();
        for(auto const entity : entities)
        {
            if(entity == _lightEntity)
            {
                continue;
            }
            auto const renderable = scene->getComponent<const Renderable>(entity);
            if(!renderable->valid())
            {
                continue;
            }
            if(renderable->getMaterial()->primitiveType == Material::Definition::Line)
            {
                continue;
            }
            cam->setEntityTransform(entity, encoder);
            if(!renderable->render(encoder))
            {
                continue;
            }

            auto prog = _renderer->getProgramHandle();

            if(auto const material = renderable->getMaterial())
            {
                prog = _renderer->getProgramHandle(*material);
                if(materials)
                {
                    materials->shadowRenderBind(encoder, *material);
                }
            }

            encoder.setState(renderState);
            encoder.submit(viewId, prog);
        }
    }

    ShadowRenderer::Definition ShadowRenderer::createDefinition() noexcept
    {
        Definition def;
        def.set_map_size(1024);
        def.set_cascade_margin(0.02F);
        def.set_cascade_easing(Easing::Definition::QuadraticIn);
        def.set_max_pass_amount(20);
        def.set_cascade_amount(3);
        def.set_bias(0.005F);
        def.set_normal_bias(0.02F);
        def.set_near_plane(0.1F);
        return def;
    }

    ShadowRenderer::ShadowRenderer(Definition def) noexcept
        : _def{std::move(def)}, _crop{1}
    {
        _shadowTransLayout.begin()
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color1, 4, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color2, 4, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color3, 4, bgfx::AttribType::Float)
            .end();
    }

    expected<void, std::string> ShadowRenderer::load(const Definition& def) noexcept
    {
        _def = def;
        return doLoad();
    }

    expected<void, std::string> ShadowRenderer::init(Camera& cam, Scene& scene, App& app) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            _cam = cam;
            _scene = scene;
            _app = app;

            const auto* caps = bgfx::getCaps();
            const float sy = caps->originBottomLeft ? 0.5F : -0.5F;
            const float sz = caps->homogeneousDepth ? 0.5F : 1.0F;
            const float tz = caps->homogeneousDepth ? 0.5F : 0.0F;
            _crop = {
                0.5F,
                0.0F,
                0.0F,
                0.0F,
                0.0F,
                sy,
                0.0F,
                0.0F,
                0.0F,
                0.0F,
                sz,
                0.0F,
                0.5F,
                0.5F,
                tz,
                1.0F,
            };

            auto progResult = Program::loadStaticMem(darmok_program_shadow);
            if(!progResult)
            {
                return unexpected{std::move(progResult).error()};
            }
            _program = std::make_unique<Program>(std::move(progResult).value());

            auto defResult = doLoad();
            if(!defResult)
            {
                return defResult;
            }

            _shadowMapUniform = {"s_shadowMap", bgfx::UniformType::Sampler};
            _shadowData1Uniform = {"u_shadowData1", bgfx::UniformType::Vec4};
            _shadowData2Uniform = {"u_shadowData2", bgfx::UniformType::Vec4};
            _shadowTransBuffer = {1, _shadowTransLayout, BGFX_BUFFER_COMPUTE_READ | BGFX_BUFFER_ALLOW_RESIZE};

            return {};
        });
    }

    expected<void, std::string> ShadowRenderer::doLoad() noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            glm::uvec2 const size{_def.map_size()};
            if(!_tex || _tex->getSize() != size)
            {
                Texture::Config texConfig;
                *texConfig.mutable_size() = convert<protobuf::Uvec2>(size);
                texConfig.set_layers(_def.max_pass_amount());
                texConfig.set_format(Texture::Definition::D16);
                texConfig.set_type(Texture::Definition::Texture2D);

                auto texResult = Texture::load(texConfig,
                                               BGFX_TEXTURE_RT | BGFX_SAMPLER_COMPARE_LEQUAL |
                                                   BGFX_SAMPLER_MAG_POINT |
                                                   // BGFX_SAMPLER_MAG_ANISOTROPIC |
                                                   BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP |
                                                   BGFX_SAMPLER_U_BORDER | BGFX_SAMPLER_V_BORDER | BGFX_SAMPLER_BORDER_COLOR(2));
                if(!texResult)
                {
                    return unexpected{std::move(texResult).error()};
                }
                _tex = std::make_unique<Texture>(std::move(texResult).value());
            }

            for(auto& pass : _passes)
            {
                pass.shutdown();
            }
            _passes.clear();
            _passes.reserve(_def.max_pass_amount());
            for(uint16_t index = 0; index < _def.max_pass_amount(); ++index)
            {
                auto& pass = _passes.emplace_back();
                pass.init(*this, index);
            }

            return {};
        });
    }

    expected<void, std::string> ShadowRenderer::shutdown() noexcept
    {
        for(auto& pass : _passes)
        {
            pass.shutdown();
        }
        _passes.clear();
        _shadowMapUniform.reset();
        _shadowData1Uniform.reset();
        _shadowData2Uniform.reset();
        _shadowTransBuffer.reset();
        _program.reset();
        _cam.reset();
        _scene.reset();
        _app.reset();

        return {};
    }

    expected<void, std::string> ShadowRenderer::update(float /*deltaTime*/) noexcept
    {
        updateLights();
        updateCamera();
        updateBuffers();

        return {};
    }

    bool ShadowRenderer::isEnabled() const noexcept
    {
        return _cam && _cam->isEnabled();
    }

    const size_t ShadowRenderer::_pointLightFaceAmount = 6;

    void ShadowRenderer::updateLights() noexcept
    {
        if(!_cam || !_scene)
        {
            return;
        }

        size_t passIdx = 0;
        _dirAmount = 0;
        _spotAmount = 0;
        _pointAmount = 0;

        auto const configurePasses = [this, &passIdx](Entity entity, size_t passAmount) -> bool
        {
            if(passAmount > _passes.size() || passIdx > _passes.size() - passAmount)
            {
                return false;
            }
            for(auto i = 0; std::cmp_less(i, passAmount); ++i)
            {
                _passes[passIdx].configure(entity, i);
                ++passIdx;
            }
            return true;
        };

        for(auto const entity : _cam->getEntities<DirectionalLight>())
        {
            auto const light = _scene->getComponent<const DirectionalLight>(entity);
            if(light->getShadowType() == LightDefinition::NoShadow)
            {
                continue;
            }
            if(!configurePasses(entity, _def.cascade_amount()))
            {
                break;
            }
            ++_dirAmount;
        }
        for(auto const entity : _cam->getEntities<PointLight>())
        {
            auto const light = _scene->getComponent<const PointLight>(entity);
            if(light->getShadowType() == LightDefinition::NoShadow)
            {
                continue;
            }
            if(!configurePasses(entity, _pointLightFaceAmount))
            {
                break;
            }
            ++_pointAmount;
        }
        for(auto const entity : _cam->getEntities<SpotLight>())
        {
            auto const light = _scene->getComponent<const SpotLight>(entity);
            if(light->getShadowType() == LightDefinition::NoShadow)
            {
                continue;
            }
            if(!configurePasses(entity, 1))
            {
                break;
            }
            ++_spotAmount;
        }
        for(; passIdx < _passes.size(); ++passIdx)
        {
            _passes[passIdx].configure();
        }
    }

    void ShadowRenderer::updateCamera() noexcept
    {
        if(!_cam)
        {
            return;
        }

        auto const view = _cam->getViewMatrix();
        Frustum const frust{_cam->getProjectionInverse(), true};

        auto const step = 1.F / static_cast<float>(_def.cascade_amount());
        auto const easing = _def.cascade_easing();
        auto const cascSliceDistri = [step, easing](int casc)
        {
            float const v = step * casc;
            return Easing::apply(easing, v, 0.F, 1.F);
        };

        _camProjs.clear();
        auto const margin = _def.cascade_margin();
        for(auto casc = 0; casc < _def.cascade_amount(); ++casc)
        {
            auto nearFactor = cascSliceDistri(casc);
            auto farFactor = cascSliceDistri(casc + 1);
            nearFactor = std::max(nearFactor - margin, 0.F);
            farFactor = std::min(farFactor + margin, 1.F);

            auto const cascFrust = frust.getSlice(nearFactor, farFactor);
            auto cascProj = cascFrust.getAlignedProjectionMatrix();
            cascProj *= view;
            _camProjs.emplace_back(cascProj);
        }
    }

    size_t ShadowRenderer::getShadowMapAmount() const noexcept
    {
        return (_dirAmount * _def.cascade_amount()) + _spotAmount + (_pointAmount * _pointLightFaceAmount);
    }

    enum class ShadowLightType
    {
        Dir,
        Spot,
        Point,
    };

    uint32_t ShadowRenderer::getDirectionalLightShadowMapIndex(entt::entity entity) const
    {
        auto const itr = _dirShadowMapIndices.find(entity);
        return itr == _dirShadowMapIndices.end() ? 0 : itr->second;
    }

    uint32_t ShadowRenderer::getPointLightShadowMapIndex(entt::entity entity) const
    {
        auto const itr = _pointShadowMapIndices.find(entity);
        return itr == _pointShadowMapIndices.end() ? 0 : itr->second;
    }

    uint32_t ShadowRenderer::getSpotLightShadowMapIndex(entt::entity entity) const
    {
        auto const itr = _spotShadowMapIndices.find(entity);
        return itr == _spotShadowMapIndices.end() ? 0 : itr->second;
    }

    void ShadowRenderer::updateBuffers() noexcept
    {
        StreamUtils::tryLog([&]
        {
            auto const amount = static_cast<uint32_t>(getShadowMapAmount());
            VertexDataWriter transWriter{_shadowTransLayout, amount};

            uint32_t index = 0;

            _dirShadowMapIndices.clear();
            _pointShadowMapIndices.clear();
            _spotShadowMapIndices.clear();

            // in glsl the mul macro swaps the operands (see darmok.inc.slang)
            // so the buffer matrices must not be transposed like in the other renderers
            auto const rendererType = bgfx::getCaps()->rendererType;
            auto const glsl = rendererType == bgfx::RendererType::OpenGL || rendererType == bgfx::RendererType::OpenGLES;

            auto const addElement = [&transWriter, &index, glsl](Entity /*entity*/, const glm::mat4& mtx, ShadowLightType /*lightType*/, ShadowType /*shadowType*/)
            {
                // the shader reads the data by rows
                auto tmtx = glsl ? mtx : glm::transpose(mtx);
                transWriter.write(bgfx::Attrib::Color0, index, tmtx[0]);
                transWriter.write(bgfx::Attrib::Color1, index, tmtx[1]);
                transWriter.write(bgfx::Attrib::Color2, index, tmtx[2]);
                transWriter.write(bgfx::Attrib::Color3, index, tmtx[3]);

                ++index;
            };

            for(auto const entity : _cam->getEntities<DirectionalLight>())
            {
                auto const light = _scene->getComponent<const DirectionalLight>(entity);
                auto const shadowType = light->getShadowType();
                if(shadowType == LightDefinition::NoShadow)
                {
                    continue;
                }
                _dirShadowMapIndices[entity] = index;
                auto const lightTrans = _scene->getComponent<const Transform>(entity);
                for(auto casc = 0; casc < _def.cascade_amount(); ++casc)
                {
                    auto const mtx = getDirLightMapMatrix(lightTrans, casc);
                    addElement(entity, mtx, ShadowLightType::Dir, shadowType);
                }
            }
            for(auto const entity : _cam->getEntities<PointLight>())
            {
                auto const light = _scene->getComponent<const PointLight>(entity);
                auto const shadowType = light->getShadowType();
                if(shadowType == LightDefinition::NoShadow)
                {
                    continue;
                }
                _pointShadowMapIndices[entity] = index;
                auto const lightTrans = _scene->getComponent<const Transform>(entity);
                for(auto face = 0; std::cmp_less(face, _pointLightFaceAmount); ++face)
                {
                    auto const mtx = getPointLightMapMatrix(*light, lightTrans, face);
                    addElement(entity, mtx, ShadowLightType::Point, shadowType);
                }
            }
            for(auto const entity : _cam->getEntities<SpotLight>())
            {
                auto const light = _scene->getComponent<const SpotLight>(entity);
                auto const shadowType = light->getShadowType();
                if(shadowType == LightDefinition::NoShadow)
                {
                    continue;
                }
                _spotShadowMapIndices[entity] = index;
                auto const lightTrans = _scene->getComponent<const Transform>(entity);
                auto const mtx = getSpotLightMapMatrix(*light, lightTrans);
                addElement(entity, mtx, ShadowLightType::Spot, shadowType);
            }

            auto const data = transWriter.finish();
            if(!data.empty())
            {
                bgfx::update(_shadowTransBuffer, 0, data.copyMem());
            }
        });
    }

    const ShadowRenderer::Definition& ShadowRenderer::getDefinition() const noexcept
    {
        return _def;
    }

    ProgramHandle ShadowRenderer::getProgramHandle() const noexcept
    {
        return _program->getHandle();
    }

    ProgramHandle ShadowRenderer::getProgramHandle(const Material& material) const noexcept
    {
        if(material.opacityType == Material::Definition::Mask)
        {
            auto handle = _program->getHandle({"ALPHA_MASK_ENABLED"});
            if(handle.valid())
            {
                return handle;
            }
        }
        return getProgramHandle();
    }

    TextureHandle ShadowRenderer::getTextureHandle() const noexcept
    {
        return _tex->getHandle();
    }

    OptionalRef<Camera> ShadowRenderer::getCamera() noexcept
    {
        return _cam;
    }

    OptionalRef<Scene> ShadowRenderer::getScene() noexcept
    {
        return _scene;
    }

    OptionalRef<const Camera> ShadowRenderer::getCamera() const noexcept
    {
        return _cam;
    }

    OptionalRef<const Scene> ShadowRenderer::getScene() const noexcept
    {
        return _scene;
    }

    glm::mat4 ShadowRenderer::getLightViewMatrix(const OptionalRef<const Transform>& lightTrans) const noexcept
    {
        if(lightTrans)
        {
            return lightTrans->getWorldInverse();
        }
        return glm::mat4{1.F};
    }

    // https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps
    // https://learn.microsoft.com/en-us/windows/win32/dxtecharts/cascaded-shadow-maps

    glm::mat4 ShadowRenderer::getCameraProjMatrix(uint8_t cascade) const noexcept
    {
        if(_camProjs.empty())
        {
            return glm::mat4{1.F};
        }
        return _camProjs[cascade % _camProjs.size()];
    }

    glm::mat4 ShadowRenderer::getDirLightProjMatrix(const OptionalRef<const Transform>& lightTrans, uint8_t cascade) const noexcept
    {
        auto mtx = getCameraProjMatrix(cascade);
        if(lightTrans)
        {
            mtx *= lightTrans->getWorldMatrix();
        }
        auto const frust = Frustum{mtx};
        auto const center = frust.getCenter();

        float radius = 0.F;
        for(auto const& corner : frust.corners)
        {
            radius = glm::max(radius, glm::distance(center, corner));
        }

        auto const snapSize = static_cast<float>(_def.map_size());
        auto const texelSize = (2.F * radius) / snapSize;
        auto const snappedX = glm::round(center.x / texelSize) * texelSize;
        auto const snappedY = glm::round(center.y / texelSize) * texelSize;

        auto bb = frust.getBoundingBox();
        bb.min.x = snappedX - radius;
        bb.max.x = snappedX + radius;
        bb.min.y = snappedY - radius;
        bb.max.y = snappedY + radius;
        bb.min.z -= radius * 2.F;
        return bb.getOrtho();
    }

    glm::mat4 ShadowRenderer::getDirLightMatrix(const OptionalRef<const Transform>& lightTrans, uint8_t cascade) const noexcept
    {
        auto const proj = getDirLightProjMatrix(lightTrans, cascade);
        auto const view = getLightViewMatrix(lightTrans);
        return proj * view;
    }

    glm::mat4 ShadowRenderer::getDirLightMapMatrix(const OptionalRef<const Transform>& lightTrans, uint8_t cascade) const noexcept
    {
        return _crop * getDirLightMatrix(lightTrans, cascade);
    }

    glm::mat4 ShadowRenderer::getSpotLightMatrix(const SpotLight& light, const OptionalRef<const Transform>& lightTrans) const noexcept
    {
        auto const proj = getSpotLightProjMatrix(light);
        auto const view = getLightViewMatrix(lightTrans);
        return proj * view;
    }

    glm::mat4 ShadowRenderer::getSpotLightProjMatrix(const SpotLight& light) const noexcept
    {
        return Math::perspective(light.getConeAngle() * 2.F, 1.F, _def.near_plane(), light.getRange());
    }

    glm::mat4 ShadowRenderer::getSpotLightMapMatrix(const SpotLight& light, const OptionalRef<const Transform>& lightTrans) const noexcept
    {
        return _crop * getSpotLightMatrix(light, lightTrans);
    }

    glm::mat4 ShadowRenderer::getPointLightMatrix(const PointLight& light, const OptionalRef<const Transform>& lightTrans, uint8_t face) const noexcept
    {
        auto const proj = getPointLightProjMatrix(light, face);
        auto const view = getLightViewMatrix(lightTrans);
        return proj * view;
    }

    glm::mat4 ShadowRenderer::getPointLightProjMatrix(const PointLight& light, uint8_t face) const noexcept
    {
        static const std::array<glm::quat, _pointLightFaceAmount> rots{
            glm::vec3{0.F, 0.F, 0.F},
            glm::vec3{0.F, glm::pi<float>(), 0.F},
            glm::vec3{0.F, glm::half_pi<float>(), 0.F},
            glm::vec3{0.F, -glm::half_pi<float>(), 0.F},
            glm::vec3{glm::half_pi<float>(), 0.F, 0.F},
            glm::vec3{-glm::half_pi<float>(), 0.F, 0.F},
        };
        auto proj = Math::perspective(glm::half_pi<float>(), 1.F, _def.near_plane(), light.getRange());
        proj *= glm::mat4_cast(rots[face]);
        return proj;
    }

    glm::mat4 ShadowRenderer::getPointLightMapMatrix(const PointLight& light, const OptionalRef<const Transform>& lightTrans, uint8_t face) const noexcept
    {
        return _crop * getPointLightMatrix(light, lightTrans, face);
    }

    expected<bgfx::ViewId, std::string> ShadowRenderer::renderReset(bgfx::ViewId viewId) noexcept
    {
        for(auto& pass : _passes)
        {
            viewId = pass.renderReset(viewId);
        }
        return viewId;
    }

    expected<void, std::string> ShadowRenderer::render() noexcept
    {
        auto const materials = _app->getComponent<MaterialAppComponent>();
        auto* encoder = bgfx::begin();
        for(auto& pass : _passes)
        {
            pass.render(*encoder, materials);
        }
        bgfx::end(encoder);

        return {};
    }

    expected<void, std::string> ShadowRenderer::beforeRenderLight(const RenderContext& ctx) noexcept
    {
        configureUniforms(ctx.encoder);
        return {};
    }

    void ShadowRenderer::configureUniforms(bgfx::Encoder& encoder) const noexcept
    {
        encoder.setBuffer(RenderSamplers::SHADOW_TRANS, _shadowTransBuffer, bgfx::Access::Read);
        encoder.setTexture(RenderSamplers::SHADOW_MAP, _shadowMapUniform, getTextureHandle());

        auto const texelSize = 1.F / _def.map_size();
        auto shadowData = glm::vec4{texelSize, _def.cascade_amount(), _def.bias(), _def.normal_bias()};
        encoder.setUniform(_shadowData1Uniform, glm::value_ptr(shadowData));
        shadowData = glm::vec4{_dirAmount, _spotAmount, _pointAmount, getShadowMapAmount()};
        encoder.setUniform(_shadowData2Uniform, glm::value_ptr(shadowData));
    }

    ShadowDebugRenderer::Definition ShadowDebugRenderer::createDefinition() noexcept
    {
        Definition def;
        return def;
    }

    ShadowDebugRenderer::ShadowDebugRenderer(const OptionalRef<const Camera>& mainCam) noexcept
        : _mainCam{mainCam}
    {
    }

    expected<void, std::string> ShadowDebugRenderer::init(Camera& cam, Scene& scene, App& app) noexcept
    {
        _scene = scene;
        _cam = cam;
        return _debugRender.init(app);
    }

    expected<void, std::string> ShadowDebugRenderer::load(const Definition& /*def*/) noexcept
    {
        return {};
    }

    expected<void, std::string> ShadowDebugRenderer::shutdown() noexcept
    {
        _scene.reset();
        return _debugRender.shutdown();
    }

    expected<void, std::string> ShadowDebugRenderer::afterRender(const RenderContext& ctx) noexcept
    {
        if(!_scene || !_cam)
        {
            return unexpected<std::string>{"renderer not initialized"};
        }
        auto const mainCam = _mainCam ? _mainCam : _cam;
        auto const renderer = mainCam->getComponent<ShadowRenderer>();
        if(!renderer)
        {
            return {};
        }
        MeshData meshData;
        meshData.type = Mesh::Definition::Transient;
        uint8_t debugColor = 0;

        auto const cascadeAmount = renderer->getDefinition().cascade_amount();

        for(uint8_t casc = 0; casc < cascadeAmount; ++casc)
        {
            auto const cascProjView = renderer->getCameraProjMatrix(casc);
            meshData += MeshData{Frustum{cascProjView}, Mesh::Definition::FillOutline};
        }
        auto renderResult = _debugRender.renderMesh(meshData, ctx.viewId, ctx.encoder, debugColor, true);
        if(!renderResult)
        {
            return renderResult;
        }
        ++debugColor;

        auto const entities = mainCam->getEntities<DirectionalLight>();
        for(auto const entity : entities)
        {
            meshData.clear();
            auto const lightTrans = _scene->getComponent<const Transform>(entity);
            for(auto casc = 0; std::cmp_less(casc, cascadeAmount); ++casc)
            {
                auto const mtx = renderer->getDirLightMatrix(lightTrans, casc);
                meshData += MeshData{Frustum{mtx}, Mesh::Definition::FillOutline};
            }

            glm::vec3 lightPos;
            if(lightTrans)
            {
                lightPos = lightTrans->getWorldPosition();
            }
            meshData += MeshData{Sphere{0.01F, lightPos}, 8};

            renderResult = _debugRender.renderMesh(meshData, ctx.viewId, ctx.encoder, debugColor, true);
            if(!renderResult)
            {
                return renderResult;
            }
            ++debugColor;
        }
        return {};
    }
} // namespace darmok
