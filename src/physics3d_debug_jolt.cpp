
#include "detail/physics3d_debug_jolt.hpp"
#include <bgfx/bgfx.h>
#include <bgfx/defines.h>
#include <cstdint>
#include <darmok/color.hpp>
#include <darmok/color_fwd.hpp>
#include <darmok/convert.hpp>
#include <darmok/expected.hpp>
#include <darmok/mesh_core.hpp>
#include <darmok/physics3d_debug.hpp>
#include <format>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <mutex>
#include <unordered_set>
#include <utility>
#include <vector>

#if defined(_DEBUG) && defined(JPH_DEBUG_RENDERER)

#include "detail/physics3d_jolt.hpp"
#include <darmok/app.hpp>
#include <darmok/asset.hpp>
#include <darmok/camera.hpp>
#include <darmok/input.hpp>
#include <darmok/program.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/stream.hpp>
#include <darmok/string.hpp>
#include <darmok/text.hpp>
#include <darmok/texture.hpp>
#include <darmok/vertex.hpp>

#include <Jolt/Physics/Body/BodyManager.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <glm/gtc/type_ptr.hpp>
#include <utility>

namespace darmok::physics3d
{
    JoltMeshBatch::JoltMeshBatch(std::unique_ptr<Mesh>&& mesh) noexcept
        : mesh{std::move(mesh)}
    {
    }

    void JoltMeshBatch::AddRef() noexcept
    {
        JPH::RefTarget<JoltMeshBatch>::AddRef();
    }

    void JoltMeshBatch::Release() noexcept
    {
        if(--mRefCount == 0 && mesh != nullptr)
        {
            mesh.reset();
        }
    }

    JoltPhysicsDebugRenderer::JoltPhysicsDebugRenderer() noexcept
        : _colorUniform{"u_baseColorFactor", bgfx::UniformType::Vec4}, _solidMeshData{Mesh::Definition::Transient}, _wireMeshData{Mesh::Definition::Transient}
    {
        if(auto result = StandardProgramLoader::load(Program::Standard::ForwardBasic))
        {
            _program = *result;
        }
        Initialize();
    }

    std::weak_ptr<JoltPhysicsDebugRenderer> JoltPhysicsDebugRenderer::_instance;
    std::mutex JoltPhysicsDebugRenderer::_instanceLock;

    std::shared_ptr<JoltPhysicsDebugRenderer> JoltPhysicsDebugRenderer::get() noexcept
    {
        const std::scoped_lock lock{_instanceLock};
        if(auto ptr = _instance.lock())
        {
            return ptr;
        }
        auto ptr = std::shared_ptr<JoltPhysicsDebugRenderer>(new JoltPhysicsDebugRenderer);
        _instance = ptr;
        return ptr;
    }

    expected<void, std::string> JoltPhysicsDebugRenderer::render(const Definition& def, std::shared_ptr<IFont> font, JPH::PhysicsSystem& joltSystem, bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept
    {
        const std::scoped_lock lock{_instanceLock};
        _def = def;
        _font = std::move(font);
        return doRender(joltSystem, viewId, encoder);
    }

    expected<void, std::string> JoltPhysicsDebugRenderer::doRender(JPH::PhysicsSystem& joltSystem, bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept
    {
        _encoder = encoder;
        _viewId = viewId;

        JPH::BodyManager::DrawSettings settings;
        settings.mDrawShape = true;
        settings.mDrawShapeWireframe = true;
        settings.mDrawWorldTransform = true;
        // settings.mDrawSleepStats = true;

        joltSystem.DrawBodies(settings, this, nullptr);

        std::vector<std::string> errors;

        auto result = renderMesh(_wireMeshData, EDrawMode::Wireframe);
        if(!result)
        {
            errors.push_back(std::move(result).error());
        }
        result = renderMesh(_solidMeshData, EDrawMode::Solid);
        if(!result)
        {
            errors.push_back(std::move(result).error());
        }
        result = renderText();
        if(!result)
        {
            errors.push_back(std::move(result).error());
        }

        NextFrame();

        return StringUtils::joinExpectedErrors(errors);
    }

    expected<void, std::string> JoltPhysicsDebugRenderer::renderMeshBatch(MeshData& meshData, EDrawMode mode) noexcept
    {
        if(meshData.vertices.size() < _def.mesh_batch_size())
        {
            return {};
        }
        return renderMesh(meshData, mode);
    }

    expected<void, std::string> JoltPhysicsDebugRenderer::renderMesh(MeshData& meshData, EDrawMode mode, const Color& color) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(meshData.empty())
            {
                return {};
            }

            auto meshResult = meshData.createMesh(_program->getVertexLayout());
            if(!meshResult)
            {
                return unexpected{std::move(meshResult).error()};
            }

            meshData.clear();
            return renderMesh(meshResult.value(), mode, color);
        });
    }

    expected<void, std::string> JoltPhysicsDebugRenderer::renderText() noexcept
    {
        if(!_font)
        {
            return {};
        }
        std::unordered_set<char32_t> chars;
        for(auto& textData : _textData)
        {
            chars.insert(textData.content.begin(), textData.content.end());
        }
        auto updateResult = _font->update(chars);
        if(!updateResult)
        {
            return updateResult;
        }

        MeshData meshData;
        meshData.type = Mesh::Definition::Transient;
        for(auto const& textData : _textData)
        {
            auto textMeshData = Text::createMeshData(textData.content, *_font);
            textMeshData *= textData.color;
            textMeshData *= glm::translate(glm::mat4(textData.height), textData.position);

            meshData += textMeshData;
            auto error = renderMeshBatch(meshData, EDrawMode::Solid);
            if(!error)
            {
                return error;
            }
        }
        _textData.clear();
        return renderMesh(meshData, EDrawMode::Solid);
    }

    bool PhysicsDebugRendererImpl::isEnabled() const noexcept
    {
        return _enabled;
    }

    void PhysicsDebugRendererImpl::setEnabled(bool enabled) noexcept
    {
        _enabled = enabled;
    }

    expected<void, std::string> JoltPhysicsDebugRenderer::renderMesh(const Mesh& mesh, EDrawMode mode, const Color& color) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(!_encoder)
            {
                return {};
            }
            auto& encoder = _encoder.value();
            if(mesh.render(encoder))
            {
                return renderSubmit(mode, color);
            }
            return {};
        });
    }

    expected<void, std::string> JoltPhysicsDebugRenderer::renderSubmit(EDrawMode mode, const Color& color) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(!_encoder)
            {
                return unexpected<std::string>{"missing encoder"};
            }
            if(!_viewId)
            {
                return unexpected<std::string>{"missing view id"};
            }
            auto v = Colors::normalize(color);
            _encoder->setUniform(_colorUniform, glm::value_ptr(v));

            uint64_t state = BGFX_STATE_DEFAULT;
            if(mode == EDrawMode::Wireframe)
            {
                state |= BGFX_STATE_PT_LINES;
            }

            _encoder->setState(state);
            _encoder->submit(_viewId.value(), _program->getHandle());
            return {};
        });
    }

    void JoltPhysicsDebugRenderer::DrawLine(JPH::RVec3Arg from, JPH::RVec3Arg to, JPH::ColorArg color) noexcept
    {
        MeshData data(Line(convert<glm::vec3>(from), convert<glm::vec3>(to)));
        data *= convert<Color>(color);
        _wireMeshData += data;
        auto result = renderMeshBatch(_wireMeshData, EDrawMode::Wireframe);
        if(!result)
        {
            onError("DrawLine", result.error());
        }
    }

    void JoltPhysicsDebugRenderer::onError(std::string_view prefix, std::string_view message) noexcept
    {
        StreamUtils::log(StringUtils::format("JoltPhysicsDebugRenderer::{}: {}", prefix, message), true);
    }

    void JoltPhysicsDebugRenderer::DrawTriangle(JPH::RVec3Arg v1, JPH::RVec3Arg v2, JPH::RVec3Arg v3, JPH::ColorArg color, ECastShadow castShadow) noexcept
    {
        MeshData data(darmok::Triangle(convert<glm::vec3>(v1), convert<glm::vec3>(v2), convert<glm::vec3>(v3)));
        data *= convert<Color>(color);
        expected<void, std::string> result;
        if(castShadow == ECastShadow::On)
        {
            _solidMeshData += data;
            result = renderMeshBatch(_solidMeshData, EDrawMode::Solid);
        }
        else
        {
            _wireMeshData += data;
            result = renderMeshBatch(_wireMeshData, EDrawMode::Wireframe);
        }
        if(!result)
        {
            onError("DrawTriangle", result.error());
        }
    }

    void JoltPhysicsDebugRenderer::DrawText3D(JPH::RVec3Arg pos, const std::string_view& str, JPH::ColorArg color, float height) noexcept
    {
        auto contentResult = StringUtils::toUtf32(str);
        if(!contentResult)
        {
            return;
        }
        auto const& content = *contentResult;
        if(content.empty())
        {
            return;
        }

        _textData.push_back(TextData{
            .position = convert<glm::vec3>(pos),
            .content = content,
            .color = convert<Color>(color),
            .height = height,
        });
    }

    JPH::DebugRenderer::Batch JoltPhysicsDebugRenderer::CreateTriangleBatch(const JPH::DebugRenderer::Triangle* triangles, int triangleCount) noexcept
    {
        MeshData data;
        for(int i = 0; i < triangleCount; i++)
        {
            for(auto vert : triangles[i].mV)
            {
                data.vertices.emplace_back(
                    convert<glm::vec3>(vert.mPosition),
                    convert<glm::vec2>(vert.mUV),
                    convert<glm::vec3>(vert.mNormal),
                    convert<Color>(vert.mColor));
            }
        }
        auto meshResult = data.createMesh(_program->getVertexLayout());
        if(!meshResult)
        {
            return nullptr;
        }

        return new JoltMeshBatch{std::make_unique<Mesh>(*std::move(meshResult))};
    }

    JPH::DebugRenderer::Batch JoltPhysicsDebugRenderer::CreateTriangleBatch(const JPH::DebugRenderer::Vertex* vertices, int vertexCount, const JPH::uint32* indices, int indexCount) noexcept
    {
        MeshData data;
        for(int i = 0; i < vertexCount; i++)
        {
            auto const vert = vertices[i];
            data.vertices.emplace_back(
                convert<glm::vec3>(vert.mPosition),
                convert<glm::vec2>(vert.mUV),
                convert<glm::vec3>(vert.mNormal),
                convert<Color>(vert.mColor));
        }
        for(int i = 0; i < indexCount; i++)
        {
            data.indices.emplace_back(indices[i]);
        }
        auto meshResult = data.createMesh(_program->getVertexLayout());
        if(!meshResult)
        {
            return nullptr;
        }

        return new JoltMeshBatch{std::make_unique<Mesh>(*std::move(meshResult))};
    }

    void JoltPhysicsDebugRenderer::DrawGeometry(JPH::RMat44Arg modelMatrix, const JPH::AABox& /*worldSpaceBounds*/, float /*inLODScaleSq*/, JPH::ColorArg modelColor, const GeometryRef& geometry, ECullMode /*cullMode*/, ECastShadow /*castShadow*/, EDrawMode drawMode) noexcept
    {
        if((geometry == nullptr) || geometry->mLODs.empty())
        {
            return;
        }
        // TODO: decide lod
        auto const& lod = geometry->mLODs[0];
        auto& batch = *static_cast<JoltMeshBatch*>(lod.mTriangleBatch.GetPtr());

        auto transMtx = convert<glm::mat4>(modelMatrix);
        _encoder->setTransform(glm::value_ptr(transMtx));

        auto result = batch.mesh->render(*_encoder);
        static constexpr std::string_view logPrefix = "DrawGeometry";
        if(!result)
        {
            onError(logPrefix, result.error());
        }
        result = renderMesh(*batch.mesh, drawMode, convert<Color>(modelColor));
        if(!result)
        {
            onError(logPrefix, result.error());
        }
    }

    PhysicsDebugRendererImpl::PhysicsDebugRendererImpl(Definition def) noexcept
        : _def{std::move(def)}
    {
    }

    expected<void, std::string> PhysicsDebugRendererImpl::load(const Definition& def, IComponentLoadContext& context) noexcept
    {
        if(_app)
        {
            _app->getInput().removeListener(*this);
        }
        auto& scene = context.getScene();
        if(!_cam)
        {
            for(auto const entity : scene.getComponents<Camera>())
            {
                _cam = scene.getComponent<Camera>(entity);
                break;
            }
        }
        if(!_cam)
        {
            return unexpected<std::string>{"missing camera for physics debug renderer"};
        }
        _def = def;
        return doInit();
    }

    expected<void, std::string> PhysicsDebugRendererImpl::doInit() noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(!_app)
            {
                return unexpected<std::string>{"missing app ref"};
            }
            _app->getInput().addListener("enable", _def.enable_events(), *this);
            const auto& fontPath = _def.font_path();
            if(!fontPath.empty())
            {
                auto fontResult = _app->getAssets().getFontLoader().load(fontPath);
                if(!fontResult)
                {
                    return unexpected<std::string>{StringUtils::format("failed to load font '{}': {}", fontPath, fontResult.error())};
                }
                _font = fontResult.value();
            }
            return {};
        });
    }

    expected<void, std::string> PhysicsDebugRendererImpl::init(Camera& cam, Scene& scene, App& app) noexcept
    {
        _cam = cam;
        _scene = scene;
        _app = app;
        _jolt = JoltPhysicsDebugRenderer::get();
        return doInit();
    }

    expected<void, std::string> PhysicsDebugRendererImpl::shutdown() noexcept
    {
        if(_app)
        {
            _app->getInput().removeListener(*this);
        }
        _cam.reset();
        _scene.reset();
        _app.reset();
        _font.reset();
        _jolt.reset();
        return {};
    }

    expected<void, std::string> PhysicsDebugRendererImpl::afterRender(const CameraRenderContext& ctx) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(!_enabled)
            {
                return {};
            }
            if(!_jolt)
            {
                return unexpected<std::string>{"missing jolt debug renderer"};
            }
            auto const system = _scene->getSceneComponent<PhysicsSystem>();
            if(!system)
            {
                return unexpected<std::string>{"missing physics system scene component"};
            }
            auto const joltSystem = system->getImpl().getJolt();
            if(!joltSystem)
            {
                return unexpected<std::string>{"uninitialized jolt system"};
            }

            return _jolt->render(_def, _font, joltSystem.value(), ctx.viewId, ctx.encoder);
        });
    }

    expected<void, std::string> PhysicsDebugRendererImpl::onInputEvent(const std::string& /*tag*/) noexcept
    {
        setEnabled(!_enabled);
        return {};
    }

    PhysicsDebugRenderer::PhysicsDebugRenderer(const Definition& def) noexcept
        : _impl{std::make_unique<PhysicsDebugRendererImpl>(def)}
    {
    }

    PhysicsDebugRenderer::~PhysicsDebugRenderer() noexcept = default;

    PhysicsDebugRenderer::Definition PhysicsDebugRenderer::createDefinition() noexcept
    {
        Definition def;
        def.mutable_enable_events()->Add(Keyboard::createInputEvent(Keyboard::Definition::KeyF8));
        def.set_mesh_batch_size(32 * 1024);
        def.set_alpha(0.3F);
        return def;
    }

    expected<void, std::string> PhysicsDebugRenderer::load(const Definition& def, IComponentLoadContext& context) noexcept
    {
        return _impl->load(def, context);
    }

    expected<void, std::string> PhysicsDebugRenderer::init(Camera& cam, Scene& scene, App& app) noexcept
    {
        return _impl->init(cam, scene, app);
    }

    expected<void, std::string> PhysicsDebugRenderer::shutdown() noexcept
    {
        return _impl->shutdown();
    }

    bool PhysicsDebugRenderer::isEnabled() const noexcept
    {
        return _impl->isEnabled();
    }

    PhysicsDebugRenderer& PhysicsDebugRenderer::setEnabled(bool enabled) noexcept
    {
        _impl->setEnabled(enabled);
        return *this;
    }

    expected<void, std::string> PhysicsDebugRenderer::afterRender(const RenderContext& ctx) noexcept
    {
        return _impl->afterRender(ctx);
    }
} // namespace darmok::physics3d

#elif defined(_DEBUG)

namespace darmok::physics3d
{
    PhysicsDebugRenderer::PhysicsDebugRenderer(const Definition& def) noexcept
        : _impl{std::make_unique<PhysicsDebugRendererImpl>()}
    {
    }

    PhysicsDebugRenderer::~PhysicsDebugRenderer() noexcept = default;

    expected<void, std::string> PhysicsDebugRenderer::init(Camera& cam, Scene& scene, App& app) noexcept
    {
        return {};
    }

    expected<void, std::string> PhysicsDebugRenderer::shutdown() noexcept
    {
        return {};
    }

    bool PhysicsDebugRenderer::isEnabled() const noexcept
    {
        return false;
    }

    PhysicsDebugRenderer& PhysicsDebugRenderer::setEnabled(bool enabled) noexcept
    {
        return *this;
    }

    expected<void, std::string> PhysicsDebugRenderer::afterRender(bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept
    {
        return {};
    }

    expected<void, std::string> PhysicsDebugRenderer::load(const Definition& def) noexcept
    {
        return {};
    }
} // namespace darmok::physics3d

#endif
