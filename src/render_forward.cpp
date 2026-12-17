#include "detail/render_samplers.hpp"
#include <bgfx/bgfx.h>
#include <darmok/camera.hpp>
#include <darmok/expected.hpp>
#include <darmok/light.hpp>
#include <darmok/material.hpp>
#include <darmok/mesh.hpp>
#include <darmok/program.hpp>
#include <darmok/program_core.hpp>
#include <darmok/render_forward.hpp>
#include <darmok/render_scene.hpp>
#include <darmok/scene.hpp>
#include <darmok/scene_filter.hpp>
#include <darmok/scene_fwd.hpp>
#include <darmok/shadow.hpp>
#include <darmok/skeleton.hpp>
#include <darmok/string.hpp>
#include <darmok/texture.hpp>
#include <darmok/transform.hpp>
#include <string>
#include <utility>
#include <vector>

namespace darmok
{
    ForwardRenderer::Definition ForwardRenderer::createDefinition() noexcept
    {
        Definition def;
        def.set_pbr(true);
        return def;
    }

    ForwardRenderer::ForwardRenderer(bool pbr, std::string name) noexcept
        : _pbr{pbr}, _name{std::move(name)}
    {
    }

    ForwardRenderer::~ForwardRenderer() noexcept = default;

    bgfx::VertexLayout ForwardRenderer::getVertexLayout() const noexcept
    {
        if(_prog)
        {
            return _prog->getVertexLayout();
        }
        return {};
    }

    expected<void, std::string> ForwardRenderer::init(Camera& cam, Scene& scene, App& app) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            _cam = cam;
            _scene = scene;
            _app = app;
            auto result = app.getOrAddComponent<MaterialAppComponent>(Material::RenderConfig::createDefault(_pbr));
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }
            _materials = result.value().get();

            auto progResult = StandardProgramLoader::load(_pbr ? Program::Standard::Forward : Program::Standard::ForwardBasic);
            if(!progResult)
            {
                return unexpected{"failed to load forward program: " + std::move(progResult).error()};
            }
            _prog = std::move(progResult).value();
            return {};
        });
    }

    expected<void, std::string> ForwardRenderer::load(const Definition& /*def*/) noexcept
    {
        return {};
    }

    expected<bgfx::ViewId, std::string> ForwardRenderer::renderReset(bgfx::ViewId viewId) noexcept
    {
        _viewId.reset();
        if(!_cam)
        {
            return unexpected<std::string>{"camera not loaded"};
        }
        _cam->configureView(viewId, _name);
        _viewId = viewId;
        return ++viewId;
    }

    expected<void, std::string> ForwardRenderer::shutdown() noexcept
    {
        _cam.reset();
        _scene.reset();
        _app.reset();
        _materials.reset();
        _prog.reset();
        return {};
    }

    expected<void, std::string> ForwardRenderer::render() noexcept
    {
        if(!_viewId)
        {
            return {};
        }
        if(!_cam)
        {
            return unexpected<std::string>{"camera not loaded"};
        }
        auto const entitiesView = _cam->getEntities<Renderable>();
        std::vector<Entity> entities;
        // TODO: check why the constructor of the vector is not working with the view
        for(auto const entity : entitiesView)
        {
            entities.push_back(entity);
        }
        auto& encoder = *bgfx::begin();
        RenderContext const ctx{.viewId = *_viewId, .encoder = encoder};
        auto result = render(entities, ctx);
        bgfx::end(&encoder);
        return result;
    }

    expected<void, std::string> ForwardRenderer::render(const std::vector<Entity>& entities, const RenderContext& ctx) noexcept
    {
        if(!_scene)
        {
            return unexpected<std::string>{"scene not loaded"};
        }
        if(!_cam)
        {
            return unexpected<std::string>{"camera not loaded"};
        }

        ProgramDefines defines;
        if(_cam->hasComponent<ShadowRenderer>())
        {
            defines.insert("SHADOW_ENABLED");
        }
        if(_cam->hasComponent<SkeletalAnimationRenderComponent>())
        {
            defines.insert("SKINNING_ENABLED");
        }
        auto const prog = _prog->getHandle(defines);
        std::vector<std::string> errors;
        for(auto const entity : entities)
        {
            auto const renderable = _scene->getComponent<const Renderable>(entity);
            if(!renderable->valid())
            {
                continue;
            }
            if(_cam->shouldEntityBeCulled(entity))
            {
                continue;
            }
            auto result = _cam->beforeRenderEntity(entity, ctx);
            if(!result)
            {
                errors.push_back(std::move(result).error());
                continue;
            }
            auto const material = renderable->getMaterial();
            if(material && material->shadingModel != Material::Definition::Unlit)
            {
                auto lightResult = _cam->beforeRenderLight(ctx);
                if(!lightResult)
                {
                    errors.push_back(std::move(lightResult).error());
                    continue;
                }
            }
            if(!renderable->render(ctx.encoder))
            {
                continue;
            }
            ProgramDefines const defines;
            if(material)
            {
                _materials->renderBind(ctx.encoder, *material);
                ctx.encoder.setState(material->getRenderState());
            }
            _cam->beforeRenderSubmit(ctx);
            ctx.encoder.submit(ctx.viewId, prog);
        }

        auto afterResult = _cam->afterRender(ctx);
        if(!afterResult)
        {
            errors.push_back(std::move(afterResult).error());
        }

        return StringUtils::joinExpectedErrors(errors);
    }
} // namespace darmok
