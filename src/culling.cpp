#include <darmok/camera.hpp>
#include <darmok/culling.hpp>
#include <darmok/mesh.hpp>
#include <darmok/program.hpp>
#include <darmok/render_chain.hpp>
#include <darmok/scene.hpp>
#include <darmok/scene_filter.hpp>
#include <darmok/shape.hpp>
#include <darmok/stream.hpp>
#include <darmok/transform.hpp>

#ifdef DARMOK_JOLT
#include <darmok/physics3d.hpp>
#endif

#include <algorithm>
#include <bgfx/bgfx.h>
#include <bgfx/defines.h>
#include <cstdint>
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/render_scene.hpp>
#include <darmok/scene_fwd.hpp>
#include <darmok/string.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace darmok
{
    struct CullingUtils final
    {
        static std::optional<BoundingBox> getEntityBounds(Scene& scene, Entity& entity) noexcept
        {
            if(auto const bbox = scene.getComponent<BoundingBox>(entity))
            {
                return *bbox;
            }
#ifdef DARMOK_JOLT
            if(auto const body = scene.getComponent<physics3d::PhysicsBody>(entity))
            {
                return body->getLocalBounds();
            }
#endif
            return std::nullopt;
        }

        static bool canSee(Scene& scene, Entity entity, const BoundingBox& bounds, const Frustum& camFrust) noexcept
        {
            Frustum frust = camFrust;
            // same transform that is used when rendering the entity
            if(auto const trans = scene.getComponentInParent<const Transform>(entity))
            {
                frust *= trans->getWorldInverse();
            }
            return frust.canSee(bounds);
        }

        static const EntityFilter& getEntityFilter() noexcept
        {
            static const EntityFilter filter = EntityFilter::create<Renderable>() & (EntityFilter::create<BoundingBox>()
#ifdef DARMOK_JOLT
                                                                                     | EntityFilter::create<physics3d::PhysicsBody>()
#endif
                                                                                    );
            return filter;
        }
    };

    OcclusionCuller::Definition OcclusionCuller::createDefinition() noexcept
    {
        Definition def;
        def.set_occluder_scale(0.5F);
        def.set_grace_period(3);
        def.set_hide_delay(3);
        return def;
    }

    OcclusionCuller::OcclusionCuller(Definition def) noexcept
        : _def{std::move(def)}
    {
    }

    OcclusionCuller::~OcclusionCuller() noexcept
    {
        clearQueries();
    }

    expected<void, std::string> OcclusionCuller::init(Camera& cam, Scene& scene, App& /*app*/) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            _cam = cam;
            _scene = scene;
            auto progResult = StandardProgramLoader::load(Program::Standard::Shadow);
            if(!progResult)
            {
                return unexpected{std::move(progResult).error()};
            }
            _prog = progResult.value();
            auto boxResult = MeshData{Cube{}}.createMesh(_prog->getVertexLayout());
            if(!boxResult)
            {
                return unexpected{std::move(boxResult).error()};
            }
            _boxMesh = std::make_unique<Mesh>(std::move(boxResult).value());
            scene.onDestroyComponent<Renderable>().connect<&OcclusionCuller::onRenderableDestroyed>(*this);
            return {};
        });
    }

    expected<void, std::string> OcclusionCuller::load(const Definition& def) noexcept
    {
        _def = def;
        return {};
    }

    void OcclusionCuller::onRenderableDestroyed(EntityRegistry& /*registry*/, Entity entity) noexcept
    {
        auto const itr = _queries.find(entity);
        if(itr != _queries.end())
        {
            _freeQueries.push_back(itr->second.handle);
            _queries.erase(itr);
        }
    }

    expected<bgfx::ViewId, std::string> OcclusionCuller::renderReset(bgfx::ViewId viewId) noexcept
    {
        return catchExceptions([&] -> expected<bgfx::ViewId, std::string>
        {
            _viewId.reset();
            if(!_cam)
            {
                _frameBuffer.reset();
                return viewId;
            }
            _viewId = viewId;
            _cam->configureView(viewId, "Occlusion Culling");

            auto const vp = _cam->getCombinedViewport();
            auto const size = vp.origin + vp.size;
            if(!_frameBuffer || _frameBuffer->getSize() != size)
            {
                auto fbResult = FrameBuffer::load(size);
                if(!fbResult)
                {
                    return unexpected{std::move(fbResult).error()};
                }
                _frameBuffer = std::make_unique<FrameBuffer>(std::move(fbResult).value());
            }
            _frameBuffer->configureView(viewId);

            return ++viewId;
        });
    }

    expected<void, std::string> OcclusionCuller::shutdown() noexcept
    {
        if(_scene)
        {
            _scene->onDestroyComponent<Renderable>().disconnect<&OcclusionCuller::onRenderableDestroyed>(*this);
            _scene.reset();
        }
        _cam.reset();
        _viewId.reset();
        _prog.reset();
        _boxMesh.reset();
        clearQueries();
        return {};
    }

    void OcclusionCuller::clearQueries() noexcept
    {
        for(auto& [entity, data] : _queries)
        {
            bgfx::destroy(data.handle);
        }
        _queries.clear();
        for(auto const& query : _freeQueries)
        {
            bgfx::destroy(query);
        }
        _freeQueries.clear();
    }

    expected<void, std::string> OcclusionCuller::render() noexcept
    {
        return updateQueries();
    }

    expected<void, std::string> OcclusionCuller::updateQueries() noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(!_scene || !_viewId || !_cam || !_cam->isEnabled())
            {
                return {};
            }
            if((bgfx::getCaps()->supported & BGFX_CAPS_OCCLUSION_QUERY) == 0U)
            {
                return unexpected<std::string>{"occlusion queries are not supported by the renderer"};
            }

            // Boxes are used as occluders too, so the depth written by an entity
            // is a shrunk version of its bounds (_def.occluder_scale()) to avoid hiding visible entities behind it.
            // The query box is not culled so that it also counts when the camera is inside of it.
            static const uint64_t queryState = BGFX_STATE_DEPTH_TEST_LEQUAL;
            static const uint64_t occluderState = BGFX_STATE_DEPTH_TEST_LEQUAL | BGFX_STATE_WRITE_Z | BGFX_STATE_CULL_CW;

            auto const viewId = _viewId.value();
            auto& encoder = *bgfx::begin();
            auto& scene = _scene.value();
            _cam->setViewTransform(viewId);
            auto const view = _cam->getViewMatrix();
            const Frustum camFrust{_cam->getViewProjectionMatrix()};

            // sort the entities from near to far so that the near ones occlude the far ones
            struct Candidate
            {
                Entity entity;
                BoundingBox bounds;
                float depth;
            };
            std::vector<Candidate> candidates;
            for(auto entity : _cam->getEntities(CullingUtils::getEntityFilter()))
            {
                if(auto bounds = CullingUtils::getEntityBounds(scene, entity))
                {
                    if(!CullingUtils::canSee(scene, entity, bounds.value(), camFrust))
                    {
                        // out of the frustum the query result is meaningless, it will not be valid
                        // for a few frames after the entity is back in view
                        if(auto const itr = _queries.find(entity); itr != _queries.end())
                        {
                            itr->second.graceFrames = _def.grace_period();
                            itr->second.invisibleFrames = 0;
                        }
                        continue;
                    }
                    glm::mat4 world{1.F};
                    if(auto const trans = scene.getComponentInParent<const Transform>(entity))
                    {
                        world = trans->getWorldMatrix();
                    }
                    auto const center = glm::vec3{view * world * glm::vec4{((bounds->min + bounds->max) * 0.5F), 1.F}};
                    candidates.push_back({.entity = entity, .bounds = bounds.value(), .depth = center.z});
                }
            }
            std::ranges::sort(candidates, [](auto& a, auto& b)
            {
                return a.depth < b.depth;
            });

            std::vector<std::string> errors;
            for(auto const& candidate : candidates)
            {
                auto& query = getQuery(candidate.entity);
                updateQueryState(query);
                auto queryResult = submitBox(encoder, viewId, candidate.entity, candidate.bounds, queryState, query.handle);
                if(!queryResult)
                {
                    errors.push_back(std::move(queryResult).error());
                    continue;
                }
                auto const center = (candidate.bounds.min + candidate.bounds.max) * 0.5F;
                auto const size = candidate.bounds.size() * _def.occluder_scale();
                BoundingBox const occluder{center - size * 0.5F, center + size * 0.5F};
                auto occluderResult = submitBox(encoder, viewId, candidate.entity, occluder, occluderState);
                if(!occluderResult)
                {
                    errors.push_back(std::move(occluderResult).error());
                }
            }

            bgfx::end(&encoder);
            return StringUtils::joinExpectedErrors(errors);
        });
    }

    expected<void, std::string> OcclusionCuller::submitBox(bgfx::Encoder& encoder, bgfx::ViewId viewId, Entity entity,
                                                           const BoundingBox& bounds, uint64_t state, std::optional<bgfx::OcclusionQueryHandle> query) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(!_boxMesh)
            {
                return unexpected<std::string>{"box mesh not loaded"};
            }
            // the unit box is moved and scaled to the bounds instead of creating a mesh per entity
            auto boxTrans = glm::translate(glm::mat4{1.F}, (bounds.min + bounds.max) * 0.5F) * glm::scale(glm::mat4{1.F}, bounds.size());
            _cam->setEntityTransform(entity, encoder, boxTrans);
            auto renderResult = _boxMesh->render(encoder);
            if(!renderResult)
            {
                return renderResult;
            }
            encoder.setState(state);
            auto const prog = _prog->getHandle();
            if(query)
            {
                encoder.submit(viewId, prog, query.value());
            }
            else
            {
                encoder.submit(viewId, prog);
            }
            return {};
        });
    }

    OcclusionCuller::QueryData& OcclusionCuller::getQuery(Entity entity) noexcept
    {
        auto const itr = _queries.find(entity);
        if(itr != _queries.end())
        {
            return itr->second;
        }
        bgfx::OcclusionQueryHandle handle{};
        if(!_freeQueries.empty())
        {
            handle = _freeQueries.back();
            _freeQueries.pop_back();
        }
        else
        {
            handle = bgfx::createOcclusionQuery();
        }
        // new queries have no valid result yet
        return _queries.emplace(entity, QueryData{.handle = handle, .graceFrames = _def.grace_period(), .invisibleFrames = 0}).first->second;
    }

    void OcclusionCuller::updateQueryState(QueryData& query) noexcept
    {
        // results are delayed a few frames, ignore them for a while after a query is (re)started
        if(query.graceFrames > 0)
        {
            --query.graceFrames;
            query.invisibleFrames = 0;
            return;
        }
        if(bgfx::getResult(query.handle) == bgfx::OcclusionQueryResult::Invisible)
        {
            ++query.invisibleFrames;
            return;
        }
        query.invisibleFrames = 0;
    }

    bool OcclusionCuller::shouldEntityBeCulled(Entity entity) noexcept
    {
        // only hide entities that have been reported as occluded for a few frames in a row
        auto const itr = _queries.find(entity);
        return itr != _queries.end() && itr->second.invisibleFrames >= _def.hide_delay();
    }

    FrustumCuller::Definition FrustumCuller::createDefinition() noexcept
    {
        Definition def;
        return def;
    }

    expected<void, std::string> FrustumCuller::init(Camera& cam, Scene& scene, App& /*app*/) noexcept
    {
        _cam = cam;
        _scene = scene;
        return {};
    }

    expected<void, std::string> FrustumCuller::load(const Definition& /*def*/) noexcept
    {
        return {};
    }

    expected<void, std::string> FrustumCuller::shutdown() noexcept
    {
        _cam.reset();
        _scene.reset();
        return {};
    }

    expected<void, std::string> FrustumCuller::update(float /*deltaTime*/) noexcept
    {
        updateCulled();
        return {};
    }

    void FrustumCuller::updateCulled() noexcept
    {
        StreamUtils::tryLog([&]
        {
            auto& scene = *_scene;
            auto const entities = _cam->getEntities(CullingUtils::getEntityFilter());
            const Frustum camFrust{_cam->getViewProjectionMatrix()};
            _culled.clear();
            for(auto entity : entities)
            {
                if(auto bounds = CullingUtils::getEntityBounds(scene, entity))
                {
                    if(!CullingUtils::canSee(scene, entity, *bounds, camFrust))
                    {
                        _culled.insert(entity);
                    }
                }
            }
        });
    }

    bool FrustumCuller::shouldEntityBeCulled(Entity entity) noexcept
    {
        return _culled.contains(entity);
    }

    CullingDebugRenderer::CullingDebugRenderer(const OptionalRef<const Camera>& mainCam) noexcept
        : _mainCam{mainCam}
    {
    }

    CullingDebugRenderer::Definition CullingDebugRenderer::createDefinition() noexcept
    {
        Definition def;
        return def;
    }

    expected<void, std::string> CullingDebugRenderer::init(Camera& cam, Scene& scene, App& app) noexcept
    {
        _cam = cam;
        _scene = scene;
        return _debugRender.init(app);
    }

    expected<void, std::string> CullingDebugRenderer::load(const Definition& /*def*/) noexcept
    {
        return {};
    }

    expected<void, std::string> CullingDebugRenderer::shutdown() noexcept
    {
        _cam.reset();
        _scene.reset();
        return _debugRender.shutdown();
    }

    expected<void, std::string> CullingDebugRenderer::afterRender(const RenderContext& ctx) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            uint8_t debugColor = 0;
            MeshData meshData;

            auto const mainCam = _mainCam ? _mainCam : _cam;
            if(mainCam)
            {
                const Frustum frust{mainCam->getViewProjectionMatrix()};
                for(auto const& plane : frust.getPlanes())
                {
                    meshData += MeshData{plane, Mesh::Definition::FillOutline};
                    auto renderResult = _debugRender.renderMesh(meshData, ctx.viewId, ctx.encoder, debugColor, false);
                    if(!renderResult)
                    {
                        return unexpected{std::move(renderResult).error()};
                    }
                    ++debugColor;
                }
            }

            if(_cam && _scene)
            {
                auto& scene = _scene.value();
                auto const entities = _cam->getEntities(CullingUtils::getEntityFilter());
                for(auto entity : entities)
                {
                    if(auto bbox = CullingUtils::getEntityBounds(scene, entity))
                    {
                        meshData += MeshData{Cube{*bbox}, Mesh::Definition::FillOutline};
                        _cam->setEntityTransform(entity, ctx.encoder);
                        auto renderResult = _debugRender.renderMesh(meshData, ctx.viewId, ctx.encoder, debugColor, true);
                        if(!renderResult)
                        {
                            return unexpected{std::move(renderResult).error()};
                        }
                        ++debugColor;
                    }
                }
            }
            return {};
        });
    }
} // namespace darmok
