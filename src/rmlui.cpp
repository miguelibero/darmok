#include <algorithm>
#include <darmok/asset.hpp>
#include <darmok/camera.hpp>
#include <darmok/glm.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/image.hpp>
#include <darmok/math.hpp>
#include <darmok/mesh.hpp>
#include <darmok/program.hpp>
#include <darmok/program_core.hpp>
#include <darmok/rmlui.hpp>
#include <darmok/scene.hpp>
#include <darmok/scene_filter.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/shape.hpp>
#include <darmok/stream.hpp>
#include <darmok/texture.hpp>
#include <darmok/texture_atlas.hpp>
#include <darmok/transform.hpp>

#include "detail/rmlui.hpp"
#include <filesystem>
#include <glm/gtc/type_ptr.hpp>

#include <cstdint>

#include "generated/shaders/rmlui/rmlui.h"
#include <RmlUi/Config/Config.h>
#include <RmlUi/Core/BaseXMLParser.h>
#include <RmlUi/Core/Colour.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/DataTypeRegister.h>
#include <RmlUi/Core/EventListener.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/Input.h>
#include <RmlUi/Core/Math.h>
#include <RmlUi/Core/RenderInterface.h>
#include <RmlUi/Core/ScrollTypes.h>
#include <RmlUi/Core/Span.h>
#include <RmlUi/Core/Spritesheet.h>
#include <RmlUi/Core/Types.h>
#include <RmlUi/Core/Unit.h>
#include <RmlUi/Core/Vertex.h>
#include <algorithm>
#include <bgfx/bgfx.h>
#include <bgfx/defines.h>
#include <bx/bx.h>
#include <cstddef>
#include <cstdio>
#include <darmok/color.hpp>
#include <darmok/color_fwd.hpp>
#include <darmok/convert.hpp>
#include <darmok/expected.hpp>
#include <darmok/input.hpp>
#include <darmok/mesh_core.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/render_chain.hpp>
#include <darmok/rmlui_fwd.hpp>
#include <darmok/scene_fwd.hpp>
#include <darmok/string.hpp>
#include <darmok/utils.hpp>
#include <entt/entity/entity.hpp>
#include <format>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_projection.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/ext/vector_int2.hpp>
#include <glm/geometric.hpp>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace darmok
{
    Color Converter<Color, Rml::Colourf>::run(const Rml::Colourf& v) noexcept
    {
        auto const f = static_cast<float>(Colors::getMaxValue());
        using V = Color::value_type;
        return Color(static_cast<V>(v.red * f), static_cast<V>(v.green * f), static_cast<V>(v.blue * f), static_cast<V>(v.alpha * f));
    }

    Color Converter<Color, Rml::Colourb>::run(const Rml::Colourb& v) noexcept
    {
        return Color(v.red, v.green, v.blue, v.alpha);
    }

    Rml::Colourf Converter<Rml::Colourf, Color>::run(const Color& v) noexcept
    {
        auto const f = static_cast<float>(Colors::getMaxValue());
        return Rml::Colourf(static_cast<float>(v.r) / f, static_cast<float>(v.g) / f, static_cast<float>(v.b) / f, static_cast<float>(v.a) / f);
    }

    Rml::Colourb Converter<Rml::Colourb, Color>::run(const Color& v) noexcept
    {
        return Rml::Colourb(v.r, v.g, v.b, v.a);
    }

    glm::mat4 Converter<glm::mat4, Rml::Matrix4f>::run(const Rml::Matrix4f& v) noexcept
    {
        return {
            convert<glm::vec4>(v.GetColumn(0)),
            convert<glm::vec4>(v.GetColumn(1)),
            convert<glm::vec4>(v.GetColumn(2)),
            convert<glm::vec4>(v.GetColumn(3))};
    }

    Rectangle Converter<Rectangle, Rml::Rectanglef>::run(const Rml::Rectanglef& v) noexcept
    {
        return Rectangle{convert<glm::vec2>(v.Size()), convert<glm::vec2>(v.Position())};
    }

    RmluiRenderInterface::RmluiRenderInterface(App& app, RmluiCanvasImpl& canvas) noexcept
        : _app(app), _canvas(canvas), _scissor(0), _trans(1.F), _textureUniform{"s_texColor", bgfx::UniformType::Sampler}, _dataUniform{"u_rmluiData", bgfx::UniformType::Vec4}, _gradientUniform{"u_rmluiGradient", bgfx::UniformType::Vec4}, _maskUniform{"s_texMask", bgfx::UniformType::Sampler}
    {
        if(auto result = Program::loadStaticMem(darmok_program_rmlui))
        {
            _program = std::make_unique<Program>(*std::move(result));
        }
    }

    void RmluiRenderInterface::onError(std::string_view prefix, std::string_view msg) noexcept
    {
        StreamUtils::log(StringUtils::format("RmluiRenderInterface::{}: {}", prefix, msg), true);
    }

    Rml::CompiledGeometryHandle RmluiRenderInterface::CompileGeometry(Rml::Span<const Rml::Vertex> vertices, Rml::Span<const int> indices) noexcept
    {
        DataView const vertData{vertices.data(), sizeof(Rml::Vertex) * vertices.size()};
        DataView const idxData{indices.data(), sizeof(int) * indices.size()};
        MeshConfig meshConfig;
        meshConfig.index32 = true;
        auto meshResult = Mesh::load(_program->getVertexLayout(), vertData, idxData, meshConfig);
        if(!meshResult)
        {
            onError("CompileGeometry", meshResult.error());
            return 0;
        }
        auto mesh = std::make_unique<Mesh>(*std::move(meshResult));
        Rml::CompiledGeometryHandle const handle = mesh->getVertexHandleIndex() + 1;
        _meshes.emplace(handle, std::move(mesh));
        return handle;
    }

    void RmluiRenderInterface::RenderGeometry(Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation, Rml::TextureHandle texture) noexcept
    {
        if(!_encoder)
        {
            return;
        }
        auto const meshItr = _meshes.find(geometry);
        if(meshItr == _meshes.end())
        {
            return;
        }

        auto& encoder = *_encoder;
        auto renderResult = meshItr->second->render(encoder);
        if(!renderResult)
        {
            onError("RenderGeometry", renderResult.error());
            return;
        }
        auto const position = convert<glm::vec2>(translation);

        OptionalRef<Texture> tex;
        auto const texItr = _textures.find(texture);
        if(texItr != _textures.end())
        {
            tex = texItr->second.get();
        }

        submit(position, tex);
    }

    void RmluiRenderInterface::ReleaseGeometry(Rml::CompiledGeometryHandle handle) noexcept
    {
        auto const itr = _meshes.find(handle);
        if(itr != _meshes.end())
        {
            _meshes.erase(itr);
        }
    }

    expected<void, std::string> RmluiRenderInterface::renderSprite(const Rml::Sprite& sprite, const glm::vec2& position) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            auto const texture = getSpriteTexture(sprite);
            if(!texture)
            {
                return unexpected<std::string>{"missing sprite texture"};
            }
            auto const rect = convert<Rectangle>(sprite.rectangle);
            auto const atlasElm = TextureAtlasUtils::createElement(TextureAtlasBounds{.size = rect.size, .offset = rect.origin});

            TextureAtlasMeshConfig config;
            config.type = Mesh::Definition::Transient;
            auto meshResult = TextureAtlasUtils::createSprite(atlasElm, _program->getVertexLayout(), texture->getSize(), config);
            if(!meshResult)
            {
                return unexpected{std::move(meshResult).error()};
            }

            auto& encoder = _encoder.value();
            auto renderResult = meshResult.value()->render(encoder);
            if(!renderResult)
            {
                return unexpected{std::move(renderResult).error()};
            }
            submit(position, texture);

            return {};
        });
    }

    void RmluiRenderInterface::submit(const glm::vec2& position, const OptionalRef<Texture>& texture) noexcept
    {
        static const glm::vec4 data{0};

        if(!_encoder)
        {
            return;
        }

        auto const layer = getCurrentLayer();
        if(!layer)
        {
            return;
        }

        auto& encoder = *_encoder;

        auto trans = getTransformMatrix(position);
        encoder.setTransform(glm::value_ptr(trans));

        ProgramDefines defines{"TEXTURE_DISABLE"};
        if(texture)
        {
            encoder.setTexture(0, _textureUniform, texture->getHandle());
            defines.clear();
        }

        encoder.setUniform(_dataUniform, glm::value_ptr(data));

        static const uint64_t state = 0 | BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_MSAA | BGFX_STATE_BLEND_ALPHA;

        auto const viewId = layer->viewId;
        encoder.setState(state);
        encoder.submit(viewId, _program->getHandle(defines));
    }

    Rml::TextureHandle RmluiRenderInterface::LoadTexture(Rml::Vector2i& dimensions, const Rml::String& source) noexcept
    {
        auto* const file = Rml::GetFileInterface();
        const auto fileHandle = file->Open(source);

        if(fileHandle == 0U)
        {
            onError("LoadTexture", "empty file handle");
            return 0U;
        }

        auto& alloc = _app.getAssets().getAllocator();
        Data data(file->Length(fileHandle), alloc);
        file->Read(data.ptr(), data.size(), fileHandle);
        file->Close(fileHandle);

        auto imgResult = Image::load(data, alloc);
        if(!imgResult)
        {
            onError("LoadTexture", imgResult.error());
            return 0;
        }
        auto const img = *std::move(imgResult);
        auto const size = img.getSize();
        dimensions.x = static_cast<int>(size.x);
        dimensions.y = static_cast<int>(size.y);
        auto const flags = _canvas.getTextureFlags(source);
        auto texResult = Texture::load(img, flags);
        if(!texResult)
        {
            onError("LoadTexture", texResult.error());
            return 0;
        }
        auto texture = std::make_unique<Texture>(*std::move(texResult));
        Rml::TextureHandle const handle = texture->getHandle().idx() + 1;
        _textureSources.emplace(source, *texture);
        _textures.emplace(handle, std::move(texture));
        return handle;
    }

    Rml::TextureHandle RmluiRenderInterface::GenerateTexture(Rml::Span<const Rml::byte> source, Rml::Vector2i dimensions) noexcept
    {
        auto const size = 4 * sizeof(Rml::byte) * dimensions.x * dimensions.y;
        Texture::Config config;
        config.set_format(Texture::Definition::RGBA8);
        *config.mutable_size() = convert<protobuf::Uvec2>(glm::uvec2{dimensions.x, dimensions.y});

        DataView const data{source.data(), size};
        uint64_t const flags = _canvas.getDefaultTextureFlags();
        auto texResult = Texture::load(data, config, flags);
        if(!texResult)
        {
            onError("GenerateTexture", texResult.error());
            return 0;
        }
        auto texture = std::make_unique<Texture>(*std::move(texResult));
        Rml::TextureHandle const handle = texture->getHandle().idx() + 1;
        _textures.emplace(handle, std::move(texture));
        return handle;
    }

    void RmluiRenderInterface::ReleaseTexture(Rml::TextureHandle handle) noexcept
    {
        auto const itr = _textures.find(handle);
        if(itr != _textures.end())
        {
            auto* ptr = itr->second.get();
            auto const itr2 = std::ranges::find_if(_textureSources,
                                                   [ptr](auto& elm)
            {
                return &elm.second.get() == ptr;
            });
            if(itr2 != _textureSources.end())
            {
                _textureSources.erase(itr2);
            }
            _textures.erase(itr);
        }
    }

    void RmluiRenderInterface::SetTransform(const Rml::Matrix4f* transform) noexcept
    {
        _trans = glm::mat4(1.F);
        if(transform != nullptr)
        {
            _trans *= convert<glm::mat4>(*transform);
        }
    }

    void RmluiRenderInterface::EnableClipMask(bool enable) noexcept
    {
        if(!_encoder)
        {
            return;
        }

        auto& encoder = *_encoder;

        if(!enable)
        {
            encoder.setStencil(BGFX_STENCIL_NONE);
            return;
        }

        encoder.setStencil(
            BGFX_STENCIL_TEST_EQUAL | BGFX_STENCIL_FUNC_REF(1) | BGFX_STENCIL_FUNC_RMASK(0xff) | BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP | BGFX_STENCIL_OP_PASS_Z_KEEP);
    }

    void RmluiRenderInterface::RenderToClipMask(Rml::ClipMaskOperation operation, Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation) noexcept
    {
        if(!_encoder)
        {
            return;
        }

        auto const layer = getCurrentLayer();
        if(!layer)
        {
            onError("RenderToClipMask", "No active layer");
            return;
        }

        auto const meshItr = _meshes.find(geometry);
        if(meshItr == _meshes.end())
        {
            return;
        }

        auto& encoder = *_encoder;

        auto renderResult = meshItr->second->render(encoder);
        if(!renderResult)
        {
            onError("RenderToClipMask", renderResult.error());
            return;
        }

        const auto position = convert<glm::vec2>(translation);
        const auto trans = getTransformMatrix(position);

        encoder.setTransform(glm::value_ptr(trans));

        uint32_t stencil = 0;
        auto const viewId = layer->viewId;

        switch(operation)
        {
        case Rml::ClipMaskOperation::Set:
            stencil =
                BGFX_STENCIL_TEST_ALWAYS | BGFX_STENCIL_FUNC_REF(1) | BGFX_STENCIL_FUNC_RMASK(0xff) | BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP | BGFX_STENCIL_OP_PASS_Z_REPLACE;
            break;

        case Rml::ClipMaskOperation::SetInverse:
            encoder.setStencil(
                BGFX_STENCIL_TEST_ALWAYS | BGFX_STENCIL_FUNC_REF(1) | BGFX_STENCIL_FUNC_RMASK(0xff) | BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP | BGFX_STENCIL_OP_PASS_Z_REPLACE);

            encoder.setState(
                BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);

            encoder.submit(viewId, _program->getHandle());

            return;

        case Rml::ClipMaskOperation::Intersect:
            stencil =
                BGFX_STENCIL_TEST_EQUAL | BGFX_STENCIL_FUNC_REF(1) | BGFX_STENCIL_FUNC_RMASK(0xff) | BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP | BGFX_STENCIL_OP_PASS_Z_INCR;
            break;
        }

        encoder.setStencil(stencil);

        encoder.setState(
            BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_MSAA);

        encoder.submit(viewId, _program->getHandle());
    }

    Rml::LayerHandle RmluiRenderInterface::PushLayer() noexcept
    {
        Rml::LayerHandle const handle = _layers.size();
        Layer layer;
        const size_t newDepth = _layers.size() + 1;

        layer.viewId = _baseViewId + static_cast<bgfx::ViewId>(_layers.size());

        // Each pushed layer beyond the base needs its own offscreen framebuffer
        // so it can be composited back onto the layer below
        auto const size = _canvas.getCurrentSize();
        auto fbResult = FrameBuffer::load(size);
        if(fbResult)
        {
            layer.framebuffer = *std::move(fbResult);
            layer.framebuffer.configureView(layer.viewId);
        }
        else
        {
            _canvas.configureView(layer.viewId);
        }

        if(newDepth > _maxLayerDepth)
        {
            _maxLayerDepth = newDepth;
            _app.requestRenderReset();
        }

        _layers.push_back(std::move(layer));
        return handle;
    }

    void RmluiRenderInterface::CompositeLayers(Rml::LayerHandle source, Rml::LayerHandle destination, Rml::BlendMode blendMode, Rml::Span<const Rml::CompiledFilterHandle> filters) noexcept
    {
        StreamUtils::tryLog([&]
        {
            if(!_encoder)
            {
                return;
            }
            if(_layers.size() <= source)
            {
                onError("CompositeLayers", "invalid source layer");
                return;
            }
            if(_layers.size() <= destination)
            {
                onError("CompositeLayers", "invalid destination layer");
                return;
            }
            auto const& src = _layers[source];
            auto const& dst = _layers.at(destination);

            const auto sourceTexture = src.framebuffer.getTexture();

            if(!sourceTexture)
            {
                onError("CompositeLayers", "source layer does not have a texture");
                return;
            }

            auto meshData = MeshData{Rectangle{_canvas.getCurrentSize()}};
            meshData.type = Mesh::Definition::Transient;
            auto meshResult = meshData.createMesh(_program->getVertexLayout());
            if(!meshResult)
            {
                onError("CompositeLayers", meshResult.error());
                return;
            }

            auto& encoder = *_encoder;

            encoder.setTexture(0, _textureUniform, sourceTexture->getHandle());

            uint64_t state =
                BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_MSAA;

            switch(blendMode)
            {
            case Rml::BlendMode::Blend:
                state |= BGFX_STATE_BLEND_ALPHA;
                break;

            case Rml::BlendMode::Replace:
                break;
            }

            encoder.setState(state);

            auto renderResult = (*meshResult).render(encoder);
            if(!renderResult)
            {
                onError("CompositeLayers", renderResult.error());
                return;
            }

            // Check for mask-image filter
            ProgramDefines defines;
            for(const auto filterHandle : filters)
            {
                auto const it = _filters.find(filterHandle);
                if(it == _filters.end())
                {
                    continue;
                }
                if(it->second.type == FilterData::Type::MaskImage)
                {
                    auto const maskTexture = it->second.framebuffer.getTexture();
                    if(maskTexture)
                    {
                        encoder.setTexture(1, _maskUniform, maskTexture->getHandle());
                        defines.insert("MASK");
                    }
                }
            }

            encoder.submit(dst.viewId, _program->getHandle(defines));
        });
    }

    void RmluiRenderInterface::PopLayer() noexcept
    {
        _layers.pop_back();
    }

    Rml::TextureHandle RmluiRenderInterface::SaveLayerAsTexture() noexcept
    {
        auto const layer = getCurrentLayer();
        if(!layer)
        {
            return 0;
        }
        // PushLayer already created a framebuffer; reuse it to preserve rendered content
        if(layer->framebuffer)
        {
            auto const texture = layer->framebuffer.getTexture();
            if(texture)
            {
                return texture->getHandle().idx() + 1;
            }
        }
        auto const size = _canvas.getCurrentSize();
        auto fbResult = FrameBuffer::load(size);
        if(!fbResult)
        {
            onError("SaveLayerAsTexture", fbResult.error());
            return 0;
        }
        layer->framebuffer = *std::move(fbResult);
        layer->framebuffer.configureView(layer->viewId);
        return layer->framebuffer.getTexture()->getHandle().idx() + 1;
    }

    Rml::CompiledFilterHandle RmluiRenderInterface::SaveLayerAsMaskImage() noexcept
    {
        auto const layer = getCurrentLayer();
        if(!layer || !layer->framebuffer)
        {
            return 0;
        }
        if(!layer->framebuffer.getTexture())
        {
            return 0;
        }
        Rml::CompiledFilterHandle const handle = _nextFilterHandle++;
        FilterData data;
        data.type = FilterData::Type::MaskImage;
        data.framebuffer = std::move(layer->framebuffer); // transfer ownership to keep texture alive past PopLayer
        _filters.emplace(handle, std::move(data));
        return handle;
    }

    Rml::CompiledFilterHandle RmluiRenderInterface::CompileFilter(const Rml::String& /*name*/, const Rml::Dictionary& /* params */) noexcept
    {
        // Return 0 for unsupported filters (RmlUI treats 0 as "unsupported, skip filter")
        // mask-image filter is handled via SaveLayerAsMaskImage(), not here
        return 0;
    }

    void RmluiRenderInterface::ReleaseFilter(Rml::CompiledFilterHandle filter) noexcept
    {
        _filters.erase(filter);
    }

    Rml::CompiledShaderHandle RmluiRenderInterface::CompileShader(const Rml::String& name, const Rml::Dictionary& params) noexcept
    {
        ShaderData data;

        if(name == "linear-gradient" || name == "repeating-linear-gradient")
        {
            data.type = ShaderData::Type::LinearGradient;
            data.repeating = (name == "repeating-linear-gradient");

            auto const p0It = params.find("p0");
            if(p0It != params.end())
            {
                data.p0 = convert<glm::vec2>(p0It->second.Get<Rml::Vector2f>());
            }
            auto const p1It = params.find("p1");
            if(p1It != params.end())
            {
                data.p1 = convert<glm::vec2>(p1It->second.Get<Rml::Vector2f>());
            }

            std::vector<GradientStop> stops;
            auto const stopsIt = params.find("stop_colors");
            if(stopsIt != params.end() && stopsIt->second.GetType() == Rml::Variant::COLORSTOPLIST)
            {
                const float gradientLength = glm::length(data.p1 - data.p0);
                const auto& colorStops = stopsIt->second.GetReference<Rml::ColorStopList>();
                for(const auto& cs : colorStops)
                {
                    GradientStop stop;
                    float const maxVal = 255.F;
                    stop.color = glm::vec4(static_cast<float>(cs.color.red) / maxVal, static_cast<float>(cs.color.green) / maxVal, static_cast<float>(cs.color.blue) / maxVal, static_cast<float>(cs.color.alpha) / maxVal);
                    if(cs.position.unit == Rml::Unit::PERCENT)
                    {
                        stop.position = cs.position.number * 0.01F;
                    }
                    else if(cs.position.unit == Rml::Unit::PX && gradientLength > 0.F)
                    {
                        stop.position = cs.position.number / gradientLength;
                    }
                    else
                    {
                        stop.position = cs.position.number;
                    }
                    stops.push_back(stop);
                }
            }

            data.gradientTexture = bakeGradientTexture(stops, data.repeating);
            if(!data.gradientTexture)
            {
                return 0;
            }
        }
        else
        {
            // Unsupported shader - return 0 to tell RmlUI to skip it
            return 0;
        }

        Rml::CompiledShaderHandle const handle = _nextShaderHandle++;
        _shaders.emplace(handle, std::move(data));
        return handle;
    }

    void RmluiRenderInterface::RenderShader(Rml::CompiledShaderHandle shader, Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation, Rml::TextureHandle /* texture */) noexcept
    {
        if(!_encoder)
        {
            return;
        }

        auto const layer = getCurrentLayer();
        if(!layer)
        {
            onError("RenderShader", "No active layer");
            return;
        }

        auto const meshItr = _meshes.find(geometry);
        if(meshItr == _meshes.end())
        {
            return;
        }

        auto const shaderItr = _shaders.find(shader);
        if(shaderItr == _shaders.end())
        {
            return;
        }
        const auto& shaderData = shaderItr->second;

        auto& encoder = *_encoder;

        auto renderResult = meshItr->second->render(encoder);
        if(!renderResult)
        {
            onError("RenderShader", renderResult.error());
            return;
        }

        const auto position = convert<glm::vec2>(translation);
        const auto trans = getTransformMatrix(position);
        encoder.setTransform(glm::value_ptr(trans));

        static const uint64_t state = 0 | BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_MSAA | BGFX_STATE_BLEND_ALPHA;

        if(shaderData.type == ShaderData::Type::LinearGradient && shaderData.gradientTexture)
        {
            encoder.setTexture(0, _textureUniform, shaderData.gradientTexture->getHandle());
            const glm::vec4 gradientData{shaderData.p0.x, shaderData.p0.y, shaderData.p1.x, shaderData.p1.y};
            encoder.setUniform(_gradientUniform, glm::value_ptr(gradientData));
            encoder.setState(state);
            encoder.submit(layer->viewId, _program->getHandle(ProgramDefines{"GRADIENT"}));
        }
    }

    void RmluiRenderInterface::ReleaseShader(Rml::CompiledShaderHandle shader) noexcept
    {
        _shaders.erase(shader);
    }

    std::unique_ptr<Texture> RmluiRenderInterface::bakeGradientTexture(
        const std::vector<GradientStop>& stops, bool /* repeating */) noexcept
    {
        static const int kWidth = 256;
        std::vector<uint8_t> pixels(kWidth * 4, 0);

        if(!stops.empty())
        {
            for(int i = 0; i < kWidth; ++i)
            {
                float const t = (static_cast<float>(i) + 0.5F) / static_cast<float>(kWidth);
                glm::vec4 color;

                if(t <= stops.front().position)
                {
                    color = stops.front().color;
                }
                else if(t >= stops.back().position)
                {
                    color = stops.back().color;
                }
                else
                {
                    for(size_t j = 1; j < stops.size(); ++j)
                    {
                        if(t <= stops[j].position)
                        {
                            const float range = stops[j].position - stops[j - 1].position;
                            const float s = range > 0 ? (t - stops[j - 1].position) / range : 0;
                            color = glm::mix(stops[j - 1].color, stops[j].color, s);
                            break;
                        }
                    }
                }

                pixels[(i * 4) + 0] = static_cast<uint8_t>(glm::clamp(color.r, 0.F, 1.F) * 255);
                pixels[(i * 4) + 1] = static_cast<uint8_t>(glm::clamp(color.g, 0.F, 1.F) * 255);
                pixels[(i * 4) + 2] = static_cast<uint8_t>(glm::clamp(color.b, 0.F, 1.F) * 255);
                pixels[(i * 4) + 3] = static_cast<uint8_t>(glm::clamp(color.a, 0.F, 1.F) * 255);
            }
        }

        Texture::Config config;
        config.set_format(Texture::Definition::RGBA8);
        *config.mutable_size() = convert<protobuf::Uvec2>(glm::uvec2{kWidth, 1});

        DataView const data{pixels.data(), pixels.size()};
        auto texResult = Texture::load(data, config,
                                       BGFX_TEXTURE_NONE | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        if(!texResult)
        {
            return nullptr;
        }
        return std::make_unique<Texture>(*std::move(texResult));
    }

    glm::mat4 RmluiRenderInterface::getTransformMatrix(const glm::vec2& position) noexcept
    {
        return glm::translate(_trans, glm::vec3(position, 0.F));
    }

    void RmluiRenderInterface::EnableScissorRegion(bool enable) noexcept
    {
        if(!_encoder)
        {
            return;
        }
        _scissorEnabled = enable;
        auto const layer = getCurrentLayer();
        if(!layer)
        {
            return;
        }
        auto const viewId = layer->viewId;

        if(enable)
        {
            bgfx::setViewScissor(viewId, _scissor.x, _scissor.y, _scissor.z, _scissor.w);
        }
        else
        {
            bgfx::setViewScissor(viewId);
        }
    }

    void RmluiRenderInterface::SetScissorRegion(Rml::Rectanglei region) noexcept
    {
        _scissor = glm::ivec4(convert<glm::ivec2>(region.Position()), convert<glm::ivec2>(region.Size()));
        if(_scissorEnabled)
        {
            EnableScissorRegion(true);
        }
    }

    bgfx::ViewId RmluiRenderInterface::renderReset(bgfx::ViewId viewId) noexcept
    {
        _baseViewId = viewId;

        // Restore the base layer, clearing transient layers left over from rendering
        if(_layers.empty())
        {
            _layers.resize(1);
        }
        else
        {
            _layers.resize(1);
        }

        // Pre-allocate viewIds for the maximum layer depth we've seen so far
        for(size_t i = 0; i < _maxLayerDepth; ++i)
        {
            auto const vid = viewId + static_cast<bgfx::ViewId>(i);
            _canvas.configureView(vid);
        }

        // Assign viewId to the base layer (and any currently active layers)
        for(size_t i = 0; i < _layers.size(); ++i)
        {
            auto& layer = _layers[i];
            layer.viewId = viewId + static_cast<bgfx::ViewId>(i);
            if(layer.framebuffer)
            {
                layer.framebuffer.configureView(layer.viewId);
            }
        }

        return viewId + static_cast<bgfx::ViewId>(_maxLayerDepth);
    }

    expected<void, std::string> RmluiRenderInterface::renderCanvas(bgfx::Encoder& encoder) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            _encoder = encoder;
            _trans = glm::mat4(1.F);

            if(!_canvas.getContext().Render())
            {
                _encoder.reset();
                return {};
            }

            expected<void, std::string> result;
            if(auto const cursorSprite = _canvas.getMouseCursorSprite())
            {
                result = renderSprite(cursorSprite.value(), _canvas.getMousePosition());
            }

            _encoder.reset();
            return result;
        });
    }

    expected<void, std::string> RmluiRenderInterface::renderFrame(const CameraRenderContext& ctx, OptionalRef<Camera> cam) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            auto const tex = _canvas.getFrameTexture();
            if(!tex)
            {
                return unexpected<std::string>{"missing frame texture"};
            }
            auto model = _canvas.getRenderMatrix();
            ctx.encoder.setTransform(glm::value_ptr(model));

            ctx.encoder.setTexture(0, _textureUniform, tex->getHandle());

            glm::vec3 data{0};
            if(auto depth = _canvas.getForcedDepth())
            {
                data.x = (1 << 0);
                data.y = depth.value();
            }
            // tell the shader that this is the final frame
            data.x += (1 << 1);
            ctx.encoder.setUniform(_dataUniform, glm::value_ptr(data));

            auto meshData = MeshData{Rectangle{_canvas.getCurrentSize()}};
            meshData.type = Mesh::Definition::Transient;
            auto meshResult = meshData.createMesh(_program->getVertexLayout());
            if(!meshResult)
            {
                return unexpected{std::move(meshResult).error()};
            }
            static const uint64_t state = 0 | BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_MSAA | BGFX_STATE_DEPTH_TEST_LEQUAL | BGFX_STATE_BLEND_ALPHA;

            auto renderResult = meshResult.value().render(ctx.encoder);
            if(!renderResult)
            {
                return unexpected{std::move(renderResult).error()};
            }

            ctx.encoder.setState(state);
            if(cam)
            {
                cam->beforeRenderSubmit(ctx);
            }
            ctx.encoder.submit(ctx.viewId, _program->getHandle());

            return {};
        });
    }

    OptionalRef<RmluiRenderInterface::Layer> RmluiRenderInterface::getCurrentLayer() noexcept
    {
        if(_layers.empty())
        {
            return nullptr;
        }
        return _layers.back();
    }

    OptionalRef<const RmluiRenderInterface::Layer> RmluiRenderInterface::getCurrentLayer() const noexcept
    {
        if(_layers.empty())
        {
            return nullptr;
        }
        return _layers.back();
    }

    OptionalRef<Texture> RmluiRenderInterface::getSpriteTexture(const Rml::Sprite& sprite) noexcept
    {
        const auto& texSrc = sprite.sprite_sheet->texture_source;
        std::filesystem::path src = texSrc.GetSource();
        if(!src.is_absolute())
        {
            std::filesystem::path const defSrc(texSrc.GetDefinitionSource());
            src = defSrc.parent_path() / src;
        }
        auto itr = _textureSources.find(src.string());
        if(itr == _textureSources.end())
        {
            Rml::Vector2i dim;
            LoadTexture(dim, src.string());
            itr = _textureSources.find(src.string());
        }
        if(itr == _textureSources.end())
        {
            return nullptr;
        }
        return itr->second.get();
    }

    RmluiSystemInterface::RmluiSystemInterface(App& /*app*/) noexcept
    {
    }

    void RmluiSystemInterface::update(float deltaTime) noexcept
    {
        _elapsedTime += deltaTime;
    }

    double RmluiSystemInterface::GetElapsedTime()
    {
        return _elapsedTime;
    }

    void RmluiSystemInterface::SetMouseCursor(const Rml::String& name) noexcept
    {
        _mouseCursor = name;
    }

    const std::string& RmluiSystemInterface::getMouseCursor() const noexcept
    {
        return _mouseCursor;
    }

    RmluiFileInterface::RmluiFileInterface(App& app)
        : _dataLoader(app.getAssets().getDataLoader())
    {
    }

    Rml::FileHandle RmluiFileInterface::Open(const Rml::String& path) noexcept
    {
        auto dataResult = (*_dataLoader).load(path);
        if(!dataResult)
        {
            return (Rml::FileHandle) nullptr;
        }
        auto& data = *dataResult;
        auto const handle = (Rml::FileHandle)data.ptr();
        _elements.emplace(handle, Element{.data = std::move(data), .position = 0});
        return handle;
        return (Rml::FileHandle) nullptr;
    }

    OptionalRef<RmluiFileInterface::Element> RmluiFileInterface::find(Rml::FileHandle file) noexcept
    {
        auto const itr = _elements.find(file);
        if(itr == _elements.end())
        {
            return nullptr;
        }
        return itr->second;
    }

    void RmluiFileInterface::Close(Rml::FileHandle file) noexcept
    {
        _elements.erase(file);
    }

    size_t RmluiFileInterface::Read(void* buffer, size_t size, Rml::FileHandle file) noexcept
    {
        auto const elm = find(file);
        if(!elm)
        {
            return 0;
        }
        auto const view = elm->data.view(elm->position, size);
        size = std::min(size, view.size());
        bx::memCopy(buffer, view.ptr(), size);
        elm->position += size;
        return size;
    }

    bool RmluiFileInterface::Seek(Rml::FileHandle file, long offset, int origin) noexcept
    {
        auto const elm = find(file);
        if(!elm)
        {
            return false;
        }
        // signed math, a negative offset from the end or the current position is valid
        const auto size = static_cast<long>(elm->data.size());
        if(origin == SEEK_END)
        {
            offset += size;
        }
        else if(origin == SEEK_CUR)
        {
            offset += static_cast<long>(elm->position);
        }
        // seeking to the end of the data is valid, reading there gives nothing
        offset = std::clamp(offset, 0L, size);
        elm->position = static_cast<size_t>(offset);
        return true;
    }

    size_t RmluiFileInterface::Tell(Rml::FileHandle file) noexcept
    {
        auto const elm = find(file);
        if(!elm)
        {
            return 0;
        }
        return elm->position;
    }

    size_t RmluiFileInterface::Length(Rml::FileHandle file) noexcept
    {
        auto const elm = find(file);
        if(!elm)
        {
            return 0;
        }
        return elm->data.size();
    }

    bool RmluiFileInterface::LoadFile(const Rml::String& path, Rml::String& outData) noexcept
    {
        auto dataResult = (*_dataLoader).load(path);
        if(!dataResult)
        {
            return false;
        }
        outData = dataResult->stringView();
        return true;
    }

    RmluiCanvasImpl::RmluiCanvasImpl(RmluiCanvas& canvas, std::string name, const std::optional<glm::uvec2>& size) noexcept
        : _canvas{canvas}, _mousePosition{0}, _size{size}, _name{std::move(name)}, _offset{0}, _defaultTextureFlags{defaultTextureLoadFlags}
    {
    }

    RmluiCanvasImpl::~RmluiCanvasImpl() noexcept
    {
        doShutdown();
    }

    expected<void, std::string> RmluiCanvasImpl::load(const Definition& /*def*/, IComponentLoadContext& /*context*/) noexcept
    {
        return {};
    }

    expected<void, std::string> RmluiCanvasImpl::init(App& app, RmluiSceneComponentImpl& comp) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(_context)
            {
                auto result = shutdown();
                if(!result)
                {
                    return unexpected{std::move(result).error()};
                }
            }

            _comp = comp;
            updateDefaultCamera();

            auto const size = getCurrentSize();
            _render = std::make_unique<RmluiRenderInterface>(app, *this);
            std::string const baseName = _name;
            std::string name = baseName;
            int i = 0;
            while(Rml::GetContext(name) != nullptr)
            {
                name = baseName + " " + std::to_string(++i);
            }

            _context = Rml::CreateContext(name, convert<Rml::Vector2i>(glm::ivec2(size)), _render.get());
            if(!_context)
            {
                return unexpected<std::string>{"Failed to create rmlui context"};
            }
            if(size.x > 0 && size.y > 0)
            {
                auto fbResult = FrameBuffer::load(size, false);
                if(!fbResult)
                {
                    return unexpected{std::move(fbResult).error()};
                }
                _frameBuffer = std::move(fbResult).value();
            }
            _context->EnableMouseCursor(true);
            return {};
        });
    }

    expected<void, std::string> RmluiCanvasImpl::shutdown() noexcept
    {
        doShutdown();
        return {};
    }

    void RmluiCanvasImpl::doShutdown() noexcept
    {
        _dataTypeRegisters.clear();
        _defaultDataTypeRegister.reset();

        if(_context)
        {
            Rml::RemoveContext(_context->GetName());
            _context.reset();
        }
        Rml::ReleaseRenderManagers();
        Rml::ReleaseTextures(_render ? _render.get() : nullptr);
        _render.reset();
        _comp.reset();
        _cam.reset();
        _defaultCam.reset();
    }

    OptionalRef<Texture> RmluiCanvasImpl::getFrameTexture() const noexcept
    {
        if(!_frameBuffer)
        {
            return nullptr;
        }
        return *_frameBuffer->getTexture();
    }

    bool RmluiCanvasImpl::updateCurrentSize() noexcept
    {
        auto const size = getCurrentSize();
        if(_context)
        {
            _context->SetDimensions(convert<Rml::Vector2i>(glm::ivec2(size)));
        }
        if(size.x == 0 || size.y == 0)
        {
            _frameBuffer.reset();
            return true;
        }
        if(!_frameBuffer || _frameBuffer->getSize() != size)
        {
            if(auto fbResult = FrameBuffer::load(size, false))
            {
                _frameBuffer = *std::move(fbResult);
                return true;
            }
        }
        return false;
    }

    bgfx::ViewId RmluiCanvasImpl::renderReset(bgfx::ViewId viewId) noexcept
    {
        if(!_size)
        {
            updateCurrentSize();
        }

        return _render->renderReset(viewId);
    }

    void RmluiCanvasImpl::setCamera(const OptionalRef<Camera>& camera) noexcept
    {
        _cam = camera;
    }

    std::string RmluiCanvasImpl::getViewName() const noexcept
    {
        auto name = "Rmlui Canvas: " + _name;
        if(_cam)
        {
            name = _cam->getViewName(name);
        }
        return name;
    }

    const OptionalRef<Camera>& RmluiCanvasImpl::getCamera() const noexcept
    {
        return _cam;
    }

    OptionalRef<Camera> RmluiCanvasImpl::getCurrentCamera() const noexcept
    {
        return _cam ? _cam : _defaultCam;
    }

    bool RmluiCanvasImpl::isInputEnabled() const noexcept
    {
        return _inputEnabled;
    }

    void RmluiCanvasImpl::setInputEnabled(bool enabled) noexcept
    {
        _inputEnabled = enabled;
    }

    void RmluiCanvasImpl::setScrollBehavior(Rml::ScrollBehavior behaviour, float speedFactor) noexcept
    {
        _context->SetDefaultScrollBehavior(behaviour, speedFactor);
    }

    bool RmluiCanvasImpl::isVisible() const noexcept
    {
        return _visible;
    }

    void RmluiCanvasImpl::setVisible(bool visible) noexcept
    {
        _visible = visible;
    }

    void RmluiCanvasImpl::setMousePositionMode(MousePositionMode mode) noexcept
    {
        _mousePositionMode = mode;
    }

    RmluiCanvasImpl::MousePositionMode RmluiCanvasImpl::getMousePositionMode() const noexcept
    {
        return _mousePositionMode;
    }

    glm::uvec2 RmluiCanvasImpl::getCurrentSize() const noexcept
    {
        if(_size)
        {
            return *_size;
        }
        if(auto const cam = getCurrentCamera())
        {
            return cam->getCombinedViewport().size;
        }
        return glm::uvec2(0);
    }

    const std::optional<glm::uvec2>& RmluiCanvasImpl::getSize() const noexcept
    {
        return _size;
    }

    void RmluiCanvasImpl::setSize(const std::optional<glm::uvec2>& size) noexcept
    {
        if(_size != size)
        {
            _size = size;
            updateCurrentSize();
        }
    }

    const glm::vec3& RmluiCanvasImpl::getOffset() const noexcept
    {
        return _offset;
    }

    void RmluiCanvasImpl::setOffset(const glm::vec3& offset) noexcept
    {
        _offset = offset;
    }

    const std::string& RmluiCanvasImpl::getName() const noexcept
    {
        return _name;
    }

    Rml::Context& RmluiCanvasImpl::getContext()
    {
        return *_context;
    }

    const Rml::Context& RmluiCanvasImpl::getContext() const
    {
        return _context.value();
    }

    const glm::vec2& RmluiCanvasImpl::getMousePosition() const noexcept
    {
        return _mousePosition;
    }

    void RmluiCanvasImpl::setMousePosition(const glm::vec2& position) noexcept
    {
        auto pos = position;

        auto const size = getCurrentSize();
        pos.x = Math::clamp(pos.x, 0.F, static_cast<float>(size.x));
        pos.y = Math::clamp(pos.y, 0.F, static_cast<float>(size.y));

        _mousePosition = pos;

        int modState = 0;
        if(_comp)
        {
            modState = _comp->getKeyModifierState();
        }
        _context->ProcessMouseMove(static_cast<int>(pos.x), static_cast<int>(pos.y), modState);
    }

    void RmluiCanvasImpl::setViewportMousePosition(const glm::vec2& position) noexcept
    {
        if(position.x < 0.F || position.x > 1.F)
        {
            return;
        }
        if(position.y < 0.F || position.y > 1.F)
        {
            return;
        }

        glm::vec3 pos(position, 0.F);

        auto const model = getModelMatrix();
        auto const proj = getProjectionMatrix();
        auto const ray = Ray::unproject(pos, model, proj);

        static const Plane plane(glm::vec3(0.F, 0.F, -1.F));

        if(plane.contains(ray.origin))
        {
            setMousePosition(ray.origin);
        }
        else if(auto dist = ray.intersect(plane))
        {
            pos = ray * *dist;
            setMousePosition(pos);
        }
    }

    glm::vec2 RmluiCanvasImpl::getViewportMousePosition() const noexcept
    {
        const glm::vec3 pos(getMousePosition(), 0.F);

        auto const model = getModelMatrix();
        auto const proj = getProjectionMatrix();
        auto const vp = Viewport().getValues();

        return glm::project(pos, model, proj, vp);
    }

    void RmluiCanvasImpl::applyViewportMousePositionDelta(const glm::vec2& delta) noexcept
    {
        if(delta.x == 0.F && delta.y == 0.F)
        {
            return;
        }

        glm::vec3 pos(getMousePosition(), 0.F);

        auto const model = getModelMatrix();
        auto const proj = getProjectionMatrix();
        auto const vp = Viewport().getValues();

        pos = glm::project(pos, model, proj, vp);
        pos += glm::vec3(delta, 0.F);
        pos = glm::unProject(pos, model, proj, vp);

        setMousePosition(pos);
    }

    void RmluiCanvasImpl::processKey(Rml::Input::KeyIdentifier key, int state, bool down) noexcept
    {
        if(!_inputEnabled)
        {
            return;
        }
        if(down)
        {
            _context->ProcessKeyDown(key, state);
        }
        else
        {
            _context->ProcessKeyUp(key, state);
        }
    }

    void RmluiCanvasImpl::processTextInput(const Rml::String& str) noexcept
    {
        if(!_inputEnabled)
        {
            return;
        }
        _context->ProcessTextInput(str);
    }

    void RmluiCanvasImpl::processMouseLeave() noexcept
    {
        if(!_inputEnabled)
        {
            return;
        }
        _context->ProcessMouseLeave();
    }

    void RmluiCanvasImpl::processMouseWheel(const Rml::Vector2f& val, int keyState) noexcept
    {
        if(!_inputEnabled)
        {
            return;
        }
        _context->ProcessMouseWheel(val, keyState);
    }

    void RmluiCanvasImpl::processMouseButton(int num, int keyState, bool down) noexcept
    {
        if(!_inputEnabled)
        {
            return;
        }
        if(down)
        {
            _context->ProcessMouseButtonDown(num, keyState);
        }
        else
        {
            _context->ProcessMouseButtonUp(num, keyState);
        }
    }

    void RmluiCanvasImpl::updateDefaultCamera() noexcept
    {
        if(!_comp)
        {
            return;
        }
        auto const scene = _comp->getScene();
        if(!scene)
        {
            return;
        }
        auto const entity = scene->getEntity(_canvas);
        for(auto [camEntity, cam] : scene->getComponents<Camera>().each())
        {
            if(cam.getEntities<RmluiCanvas>().contains(entity))
            {
                _defaultCam = cam;
                break;
            }
        }
    }

    bool RmluiCanvasImpl::update(float deltaTime) noexcept
    {
        updateDefaultCamera();
        if(_delegate)
        {
            _delegate->update(deltaTime);
        }
        return _context->Update();
    }

    OptionalRef<const Rml::Sprite> RmluiCanvasImpl::getMouseCursorSprite() const noexcept
    {
        if(!_context || !_comp)
        {
            return nullptr;
        }
        std::string const cursorName = _comp->getRmluiSystem().getMouseCursor();
        if(cursorName.empty())
        {
            return nullptr;
        }
        auto const* elm = _context->GetHoverElement();
        if((elm == nullptr) || !elm->IsVisible())
        {
            return nullptr;
        }
        const auto* style = elm->GetStyleSheet();
        if(style == nullptr)
        {
            return nullptr;
        }
        return style->GetSprite(std::string("cursor-") + cursorName);
    }

    void RmluiCanvasImpl::setDelegate(IRmluiCanvasDelegate& dlg) noexcept
    {
        _delegate = dlg;
        _delegatePtr.reset();
    }

    void RmluiCanvasImpl::setDelegate(std::unique_ptr<IRmluiCanvasDelegate>&& dlg) noexcept
    {
        _delegate = *dlg;
        _delegatePtr = std::move(dlg);
    }

    OptionalRef<IRmluiCanvasDelegate> RmluiCanvasImpl::getDelegate() const noexcept
    {
        return _delegate;
    }

    bool RmluiCanvasImpl::onCustomEvent(Rml::Event& event, const std::string& value, Rml::Element& element)
    {
        auto* doc = element.GetOwnerDocument();
        if(doc == nullptr)
        {
            return false;
        }
        if(doc->GetContext() != _context.ptr())
        {
            return false;
        }
        if(_delegate)
        {
            _delegate->onRmluiCustomEvent(event, value, element);
        }
        return true;
    }

    bool RmluiCanvasImpl::loadScript(Rml::ElementDocument& doc, std::string_view content, std::string_view sourcePath, int sourceLine)
    {
        if(_delegate)
        {
            return _delegate->loadRmluiScript(doc, content, sourcePath, sourceLine);
        }
        return false;
    }

    expected<void, std::string> RmluiCanvasImpl::render(bgfx::Encoder& encoder) noexcept
    {
        if(!_visible)
        {
            return {};
        }

        if(!_render)
        {
            return unexpected<std::string>{"missing render interface"};
        }

        return _render->renderCanvas(encoder);
    }

    expected<void, std::string> RmluiCanvasImpl::afterRender(const CameraRenderContext& ctx) noexcept
    {
        if(_render)
        {
            return _render->renderFrame(ctx, getCurrentCamera());
        }
        return {};
    }

    OptionalRef<Transform> RmluiCanvasImpl::getTransform() const noexcept
    {
        if(!_comp)
        {
            return nullptr;
        }
        auto const scene = _comp->getScene();
        if(!scene)
        {
            return nullptr;
        }
        auto const entity = scene->getEntity(_canvas);
        if(entity == entt::null)
        {
            return nullptr;
        }
        return scene->getComponent<Transform>(entity);
    }

    std::optional<float> RmluiCanvasImpl::getForcedDepth() const noexcept
    {
        if(getTransform())
        {
            return std::nullopt;
        }
        auto v = glm::vec4(_offset, 1.F);
        if(auto const cam = getCurrentCamera())
        {
            v = cam->getProjectionMatrix() * v;
        }
        return Math::clamp(v.z / v.w, 0.F, 1.F);
    }

    glm::mat4 RmluiCanvasImpl::getDefaultProjectionMatrix() const noexcept
    {
        auto const botLeft = glm::vec2(0.F);
        auto const topRight = glm::vec2(getCurrentSize());
        return Math::ortho(botLeft, topRight, 0.F, 1.F);
    }

    glm::mat4 RmluiCanvasImpl::getProjectionMatrix() const noexcept
    {
        if(auto const trans = getTransform())
        {
            if(auto const cam = getCurrentCamera())
            {
                return cam->getProjectionMatrix();
            }
        }
        return getDefaultProjectionMatrix();
    }

    glm::mat4 RmluiCanvasImpl::getModelMatrix() const noexcept
    {
        static const glm::vec3 invy(1.F, -1.F, 1.F);

        auto model = glm::scale(glm::mat4(1.F), invy);

        auto offset = _offset;

        if(auto const trans = getTransform())
        {
            if(auto const cam = getCurrentCamera())
            {
                model *= cam->getViewMatrix();
            }
            model *= trans->getWorldMatrix();
            offset.y += static_cast<float>(getCurrentSize().y);
        }

        model = glm::translate(model, offset);
        model = glm::scale(model, invy);

        return model;
    }

    glm::mat4 RmluiCanvasImpl::getRenderMatrix() const noexcept
    {
        auto const trans = getTransform();

        auto const offset = _offset + glm::vec3(getCurrentSize(), 0) * 0.5F;
        auto const baseModel = glm::translate(glm::mat4(1.F), offset);
        if(trans)
        {
            // if the canvas has a transform we use that
            return trans->getWorldMatrix() * baseModel;
        }

        auto mtx = getDefaultProjectionMatrix() * baseModel;
        if(auto const cam = getCurrentCamera())
        {
            // if the canvas does not have a transform, it means we want to use the full screen
            // so we have to invert the camera view proj since it will be in the bgfx view transform
            mtx = cam->getViewInverse() * cam->getProjectionInverse() * mtx;
        }
        return mtx;
    }

    void RmluiCanvasImpl::configureView(bgfx::ViewId viewId) const noexcept
    {
        if(_frameBuffer)
        {
            _frameBuffer->configureView(viewId);
        }
        auto const size = getCurrentSize();
        auto proj = getDefaultProjectionMatrix();
        auto const name = getViewName();

        bgfx::setViewName(viewId, name.c_str());

        static const uint16_t clearFlags = BGFX_CLEAR_DEPTH | BGFX_CLEAR_STENCIL;
        bgfx::setViewClear(viewId, clearFlags, 1.F, 0U);
        bgfx::setViewMode(viewId, bgfx::ViewMode::Sequential);

        Viewport(size).configureView(viewId);

        static const glm::vec3 invy(1.F, -1.F, 1.F);
        auto view = glm::translate(glm::mat4(1.F), glm::vec3(0.F, size.y, 0.F));
        view = glm::scale(view, invy);

        bgfx::setViewTransform(viewId, glm::value_ptr(view), glm::value_ptr(proj));
    }

    uint64_t RmluiCanvasImpl::getDefaultTextureFlags() const noexcept
    {
        return _defaultTextureFlags;
    }

    void RmluiCanvasImpl::setDefaultTextureFlags(uint64_t flags) noexcept
    {
        _defaultTextureFlags = flags;
    }

    uint64_t RmluiCanvasImpl::getTextureFlags(const std::string& source) const noexcept
    {
        auto const itr = _textureFlags.find(source);
        if(itr == _textureFlags.end())
        {
            return _defaultTextureFlags;
        }
        return itr->second;
    }

    void RmluiCanvasImpl::setTextureFlags(const std::string& source, uint64_t flags) noexcept
    {
        _textureFlags[source] = flags;
    }

    Rml::DataTypeRegister& RmluiCanvasImpl::getDefaultDataTypeRegister()
    {
        if(!_defaultDataTypeRegister)
        {
            static const std::string tempModelName;
            _defaultDataTypeRegister = _context->CreateDataModel(tempModelName).GetDataTypeRegister();
            _context->RemoveDataModel(tempModelName);
        }
        return _defaultDataTypeRegister.value();
    }

    Rml::DataModelConstructor RmluiCanvasImpl::createDataModel(const std::string& name)
    {
        if(!_context)
        {
            return {};
        }
        if(_dataTypeRegisters.contains(name))
        {
            return {};
        }
        auto reg = std::make_unique<Rml::DataTypeRegister>();
        auto constructor = _context->CreateDataModel(name, reg.get());
        _dataTypeRegisters[name] = std::move(reg);
        return constructor;
    }

    Rml::DataModelConstructor RmluiCanvasImpl::getDataModel(const std::string& name) noexcept
    {
        if(!_context)
        {
            return {};
        }
        return _context->GetDataModel(name);
    }

    bool RmluiCanvasImpl::removeDataModel(const std::string& name) noexcept
    {
        _dataTypeRegisters.erase(name);
        if(!_context)
        {
            return false;
        }
        return _context->RemoveDataModel(name);
    }

    RmluiCanvas::RmluiCanvas(const std::string& name, const std::optional<glm::uvec2>& size) noexcept
        : _impl{std::make_unique<RmluiCanvasImpl>(*this, name, size)}
    {
    }

    RmluiCanvas::RmluiCanvas(const Definition& def) noexcept
    {
        std::optional<glm::uvec2> size;
        if(def.has_size())
        {
            size = convert<glm::uvec2>(def.size());
        }
        _impl = std::make_unique<RmluiCanvasImpl>(*this, def.name(), size);
    }

    RmluiCanvas::~RmluiCanvas() noexcept = default;

    RmluiCanvas::Definition RmluiCanvas::createDefinition() noexcept
    {
        Definition def;
        return def;
    }

    expected<void, std::string> RmluiCanvas::load(const Definition& def, IComponentLoadContext& context) noexcept
    {
        return _impl->load(def, context);
    }

    const std::string& RmluiCanvas::getName() const noexcept
    {
        return _impl->getName();
    }

    RmluiCanvas& RmluiCanvas::setCamera(const OptionalRef<Camera>& camera) noexcept
    {
        _impl->setCamera(camera);
        return *this;
    }

    const OptionalRef<Camera>& RmluiCanvas::getCamera() const noexcept
    {
        return _impl->getCamera();
    }

    OptionalRef<Camera> RmluiCanvas::getCurrentCamera() const noexcept
    {
        return _impl->getCurrentCamera();
    }

    const std::optional<glm::uvec2>& RmluiCanvas::getSize() const noexcept
    {
        return _impl->getSize();
    }

    glm::uvec2 RmluiCanvas::getCurrentSize() const noexcept
    {
        return _impl->getCurrentSize();
    }

    RmluiCanvas& RmluiCanvas::setSize(const std::optional<glm::uvec2>& size) noexcept
    {
        _impl->setSize(size);
        return *this;
    }

    const glm::vec3& RmluiCanvas::getOffset() const noexcept
    {
        return _impl->getOffset();
    }

    RmluiCanvas& RmluiCanvas::setOffset(const glm::vec3& offset) noexcept
    {
        _impl->setOffset(offset);
        return *this;
    }

    RmluiCanvas& RmluiCanvas::setMousePositionMode(MousePositionMode mode) noexcept
    {
        _impl->setMousePositionMode(mode);
        return *this;
    }

    RmluiCanvas::MousePositionMode RmluiCanvas::getMousePositionMode() const noexcept
    {
        return _impl->getMousePositionMode();
    }

    RmluiCanvas& RmluiCanvas::setVisible(bool visible) noexcept
    {
        _impl->setVisible(visible);
        return *this;
    }

    bool RmluiCanvas::isVisible() const noexcept
    {
        return _impl->isVisible();
    }

    RmluiCanvas& RmluiCanvas::setInputEnabled(bool enabled) noexcept
    {
        _impl->setInputEnabled(enabled);
        return *this;
    }

    bool RmluiCanvas::isInputEnabled() const noexcept
    {
        return _impl->isInputEnabled();
    }

    void RmluiCanvas::setScrollBehavior(Rml::ScrollBehavior behaviour, float speedFactor) noexcept
    {
        _impl->setScrollBehavior(behaviour, speedFactor);
    }

    RmluiCanvas& RmluiCanvas::setMousePosition(const glm::vec2& position) noexcept
    {
        _impl->setMousePosition(position);
        return *this;
    }

    const glm::vec2& RmluiCanvas::getMousePosition() const noexcept
    {
        return _impl->getMousePosition();
    }

    RmluiCanvas& RmluiCanvas::applyViewportMousePositionDelta(const glm::vec2& delta) noexcept
    {
        _impl->applyViewportMousePositionDelta(delta);
        return *this;
    }

    RmluiCanvas& RmluiCanvas::setViewportMousePosition(const glm::vec2& position) noexcept
    {
        _impl->setViewportMousePosition(position);
        return *this;
    }

    glm::vec2 RmluiCanvas::getViewportMousePosition() const noexcept
    {
        return _impl->getViewportMousePosition();
    }

    Rml::Context& RmluiCanvas::getContext() noexcept
    {
        return _impl->getContext();
    }

    const Rml::Context& RmluiCanvas::getContext() const noexcept
    {
        return _impl->getContext();
    }

    RmluiCanvasImpl& RmluiCanvas::getImpl() noexcept
    {
        return *_impl;
    }

    const RmluiCanvasImpl& RmluiCanvas::getImpl() const noexcept
    {
        return *_impl;
    }

    RmluiCanvas& RmluiCanvas::setDelegate(IRmluiCanvasDelegate& dlg) noexcept
    {
        _impl->setDelegate(dlg);
        return *this;
    }

    RmluiCanvas& RmluiCanvas::setDelegate(std::unique_ptr<IRmluiCanvasDelegate>&& dlg) noexcept
    {
        _impl->setDelegate(std::move(dlg));
        return *this;
    }

    OptionalRef<IRmluiCanvasDelegate> RmluiCanvas::getDelegate() const noexcept
    {
        return _impl->getDelegate();
    }

    Rml::DataModelConstructor RmluiCanvas::createDataModel(const std::string& name)
    {
        return _impl->createDataModel(name);
    }

    Rml::DataModelConstructor RmluiCanvas::getDataModel(const std::string& name) noexcept
    {
        return _impl->getDataModel(name);
    }

    bool RmluiCanvas::removeDataModel(const std::string& name) noexcept
    {
        return _impl->removeDataModel(name);
    }

    uint64_t RmluiCanvas::getDefaultTextureFlags() const noexcept
    {
        return _impl->getDefaultTextureFlags();
    }

    RmluiCanvas& RmluiCanvas::setDefaultTextureFlags(uint64_t flags) noexcept
    {
        _impl->setDefaultTextureFlags(flags);
        return *this;
    }

    uint64_t RmluiCanvas::getTextureFlags(const std::string& source) const noexcept
    {
        return _impl->getTextureFlags(source);
    }

    RmluiCanvas& RmluiCanvas::setTextureFlags(const std::string& source, uint64_t flags) noexcept
    {
        _impl->setTextureFlags(source, flags);
        return *this;
    }

    RmluiPlugin::RmluiPlugin(App& app) noexcept
        : _app(app), _system(app), _file(app)
    {
        Rml::SetSystemInterface(&_system);
        Rml::SetFileInterface(&_file);

        Rml::Initialise();

        Rml::RegisterPlugin(this);
        Rml::Factory::RegisterEventListenerInstancer(this);
        Rml::Factory::RegisterElementInstancer("body", this);
    }

    RmluiPlugin::~RmluiPlugin() noexcept
    {
        Rml::Factory::RegisterEventListenerInstancer(nullptr);
        Rml::UnregisterPlugin(this);

        _eventForwarders.clear();

        Rml::Shutdown();
    }

    RmluiSystemInterface& RmluiPlugin::getSystem() noexcept
    {
        return _system;
    }

    std::weak_ptr<RmluiPlugin> RmluiPlugin::_instance;

    std::weak_ptr<RmluiPlugin> RmluiPlugin::getWeakInstance() noexcept
    {
        return _instance;
    }

    std::shared_ptr<RmluiPlugin> RmluiPlugin::getInstance(App& app) noexcept
    {
        auto ptr = _instance.lock();
        if(ptr)
        {
            return ptr;
        }
        ptr = std::shared_ptr<RmluiPlugin>(new RmluiPlugin(app));
        _instance = ptr;
        return ptr;
    }

    Rml::EventListener* RmluiPlugin::InstanceEventListener(const Rml::String& value, Rml::Element* element)
    {
        auto ptr = std::make_unique<RmluiEventForwarder>(value, *element);
        return _eventForwarders.emplace_back(std::move(ptr)).get();
    }

    void RmluiPlugin::OnDocumentUnload(Rml::ElementDocument* doc) noexcept
    {
        std::erase_if(_eventForwarders, [doc](auto& fwd)
        {
            return fwd->getElement().GetOwnerDocument() == doc;
        });
    }

    void RmluiPlugin::onCustomEvent(Rml::Event& event, const std::string& value, Rml::Element& element)
    {
        for(auto const& comp : _components)
        {
            comp.get().onCustomEvent(event, value, element);
        }
    }

    void RmluiPlugin::addComponent(RmluiSceneComponentImpl& comp) noexcept
    {
        _components.emplace_back(comp);
    }

    bool RmluiPlugin::removeComponent(const RmluiSceneComponentImpl& comp) noexcept
    {
        const auto* ptr = &comp;
        return std::erase_if(_components, [ptr](auto& ref)
        {
            return &ref.get() == ptr;
        }) > 0;
    }

    bool RmluiPlugin::loadScript(Rml::ElementDocument& doc, std::string_view content, std::string_view sourcePath, int sourceLine)
    {
        for(auto const& comp : _components)
        {
            if(comp.get().loadScript(doc, content, sourcePath, sourceLine))
            {
                return true;
            }
        }
        return false;
    }

    bool RmluiPlugin::loadExternalScript(Rml::ElementDocument& doc, const std::string& sourcePath)
    {
        auto dataResult = _app.getAssets().getDataLoader().load(sourcePath);
        if(!dataResult)
        {
            return false;
        }
        return loadScript(doc, dataResult->stringView(), sourcePath);
    }

    void RmluiPlugin::recycleRender(std::unique_ptr<RmluiRenderInterface>&& render) noexcept
    {
        _renders.push_back(std::move(render));
    }

    Rml::ElementPtr RmluiPlugin::InstanceElement(Rml::Element* /*parent*/, const Rml::String& tag, const Rml::XMLAttributes& /*attributes*/) noexcept
    {
        return Rml::ElementPtr(new RmluiDocument(*this, tag));
    }

    void RmluiPlugin::ReleaseElement(Rml::Element* element) noexcept
    {
        delete element;
    }

    RmluiDocument::RmluiDocument(RmluiPlugin& plugin, const Rml::String& tag)
        : Rml::ElementDocument(tag), _plugin(plugin)
    {
    }

    void RmluiDocument::LoadInlineScript(const Rml::String& content, const Rml::String& sourcePath, int sourceLine)
    {
        _plugin.loadScript(*this, content, sourcePath, sourceLine);
    }

    void RmluiDocument::LoadExternalScript(const Rml::String& sourcePath)
    {
        _plugin.loadExternalScript(*this, sourcePath);
    }

    RmluiEventForwarder::RmluiEventForwarder(std::string value, Rml::Element& element) noexcept
        : _value(std::move(value)), _element(element)
    {
    }

    RmluiEventForwarder::~RmluiEventForwarder() noexcept
    {
        remove();
    }

    const std::string RmluiEventForwarder::_eventAttrPrefix = "on";

    void RmluiEventForwarder::remove() noexcept
    {
        StreamUtils::tryLog([&]
        {
            for(const auto& [name, attr] : _element.GetAttributes())
            {
                const auto val = attr.Get<Rml::String>();
                if(name.starts_with(_eventAttrPrefix) && val == _value)
                {
                    _element.RemoveEventListener(name.substr(_eventAttrPrefix.size()), this);
                }
            }
        });
    }

    const std::string& RmluiEventForwarder::getValue() const noexcept
    {
        return _value;
    }

    Rml::Element& RmluiEventForwarder::getElement() noexcept
    {
        return _element;
    }

    void RmluiEventForwarder::ProcessEvent(Rml::Event& event)
    {
        if(auto const shared = RmluiPlugin::getWeakInstance().lock())
        {
            shared->onCustomEvent(event, _value, _element);
        }
    }

    RmluiSceneComponentImpl::~RmluiSceneComponentImpl() = default;

    expected<void, std::string> RmluiSceneComponentImpl::init(Scene& scene, App& app) noexcept
    {
        _plugin = RmluiPlugin::getInstance(app);
        _plugin->addComponent(*this);

        _scene = scene;
        _app = app;

        app.getInput().getKeyboard().addListener(*this);
        app.getInput().getMouse().addListener(*this);

        std::vector<std::string> errors;
        for(auto [entity, canvas] : _scene->getComponents<RmluiCanvas>().each())
        {
            auto result = canvas.getImpl().init(app, *this);
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }

        scene.onConstructComponent<RmluiCanvas>().connect<&RmluiSceneComponentImpl::onCanvasConstructed>(*this);
        scene.onDestroyComponent<RmluiCanvas>().connect<&RmluiSceneComponentImpl::onCanvasDestroyed>(*this);

        return StringUtils::joinExpectedErrors(errors);
    }

    expected<void, std::string> RmluiSceneComponentImpl::load(const Definition& /*def*/, IComponentLoadContext& context) noexcept
    {
        auto const app = _app;
        auto result = shutdown();
        if(!result)
        {
            return result;
        }
        return init(context.getScene(), *app);
    }

    expected<void, std::string> RmluiSceneComponentImpl::update(float deltaTime) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            getRmluiSystem().update(deltaTime);
            if(!_scene)
            {
                return unexpected<std::string>{"scene not initialized"};
            }
            auto const entities = _scene->getUpdateEntities<RmluiCanvas>();
            for(auto const entity : entities)
            {
                auto& canvas = _scene->getComponent<RmluiCanvas>(entity).value();
                canvas.getImpl().update(deltaTime);
            }

            return {};
        });
    }

    expected<bgfx::ViewId, std::string> RmluiSceneComponentImpl::renderReset(bgfx::ViewId viewId) noexcept
    {
        if(_scene)
        {
            for(auto [entity, canvas] : _scene->getComponents<RmluiCanvas>().each())
            {
                viewId = canvas.getImpl().renderReset(viewId);
            }
        }

        return viewId;
    }

    expected<void, std::string> RmluiSceneComponentImpl::shutdown() noexcept
    {
        if(_app)
        {
            _app->getInput().getKeyboard().removeListener(*this);
            _app->getInput().getMouse().removeListener(*this);
        }

        std::vector<std::string> errors;
        if(_scene)
        {
            _scene->onConstructComponent<RmluiCanvas>().disconnect<&RmluiSceneComponentImpl::onCanvasConstructed>(*this);
            _scene->onDestroyComponent<RmluiCanvas>().disconnect<&RmluiSceneComponentImpl::onCanvasDestroyed>(*this);
            for(auto [entity, canvas] : _scene->getComponents<RmluiCanvas>().each())
            {
                auto result = canvas.getImpl().shutdown();
                if(!result)
                {
                    errors.push_back(result.error());
                }
            }
        }

        if(_plugin)
        {
            _plugin->removeComponent(*this);
            _plugin.reset();
        }

        _app.reset();
        _scene.reset();

        Rml::ReleaseTextures();

        return StringUtils::joinExpectedErrors(errors);
    }

    RmluiSystemInterface& RmluiSceneComponentImpl::getRmluiSystem() noexcept
    {
        return _plugin->getSystem();
    }

    const OptionalRef<Scene>& RmluiSceneComponentImpl::getScene() const noexcept
    {
        return _scene;
    }

    void RmluiSceneComponentImpl::onCustomEvent(Rml::Event& event, const std::string& value, Rml::Element& element)
    {
        if(!_scene)
        {
            return;
        }
        for(auto [entity, canvas] : _scene->getComponents<RmluiCanvas>().each())
        {
            canvas.getImpl().onCustomEvent(event, value, element);
        }
    }

    bool RmluiSceneComponentImpl::loadScript(Rml::ElementDocument& doc, std::string_view content, std::string_view sourcePath, int sourceLine)
    {
        if(!_scene)
        {
            return false;
        }
        for(auto [entity, canvas] : _scene->getComponents<RmluiCanvas>().each())
        {
            if(canvas.getImpl().loadScript(doc, content, sourcePath, sourceLine))
            {
                return true;
            }
        }
        return false;
    }

    void RmluiSceneComponentImpl::recycleRender(std::unique_ptr<RmluiRenderInterface>&& render) noexcept
    {
        _plugin->recycleRender(std::move(render));
    }

    void RmluiSceneComponentImpl::onCanvasConstructed(EntityRegistry& /*registry*/, Entity entity)
    {
        if(!_scene || !_app)
        {
            return;
        }
        if(auto const canvas = _scene->getComponent<RmluiCanvas>(entity))
        {
            auto result = canvas->getImpl().init(_app.value(), *this);
            if(!result)
            {
                StreamUtils::log(StringUtils::format("rmlui canvas init {}: {}", entt::to_integral(entity), result.error()), true);
            }
        }
    }

    void RmluiSceneComponentImpl::onCanvasDestroyed(EntityRegistry& /*registry*/, Entity entity)
    {
        if(!_scene)
        {
            return;
        }
        if(auto const canvas = _scene->getComponent<RmluiCanvas>(entity))
        {
            auto result = canvas->getImpl().shutdown();
            if(!result)
            {
                StreamUtils::log(StringUtils::format("rmlui canvas shutdown {}: {}", entity, result.error()), true);
            }
        }
    }

    const RmluiSceneComponentImpl::KeyboardMap& RmluiSceneComponentImpl::getKeyboardMap() noexcept
    {
        static KeyboardMap map{
            {Keyboard::Definition::KeyEsc, Rml::Input::KI_ESCAPE},
            {Keyboard::Definition::KeyReturn, Rml::Input::KI_RETURN},
            {Keyboard::Definition::KeyTab, Rml::Input::KI_TAB},
            {Keyboard::Definition::KeySpace, Rml::Input::KI_SPACE},
            {Keyboard::Definition::KeyBackspace, Rml::Input::KI_BACK},
            {Keyboard::Definition::KeyUp, Rml::Input::KI_UP},
            {Keyboard::Definition::KeyDown, Rml::Input::KI_DOWN},
            {Keyboard::Definition::KeyLeft, Rml::Input::KI_LEFT},
            {Keyboard::Definition::KeyRight, Rml::Input::KI_RIGHT},
            {Keyboard::Definition::KeyInsert, Rml::Input::KI_INSERT},
            {Keyboard::Definition::KeyDelete, Rml::Input::KI_DELETE},
            {Keyboard::Definition::KeyHome, Rml::Input::KI_HOME},
            {Keyboard::Definition::KeyEnd, Rml::Input::KI_END},
            {Keyboard::Definition::KeyPageUp, Rml::Input::KI_PRIOR},
            {Keyboard::Definition::KeyPageDown, Rml::Input::KI_NEXT},
            {Keyboard::Definition::KeyPrint, Rml::Input::KI_PRINT},
            {Keyboard::Definition::KeyPlus, Rml::Input::KI_ADD},
            {Keyboard::Definition::KeyMinus, Rml::Input::KI_SUBTRACT},
            {Keyboard::Definition::KeyLeftBracket, Rml::Input::KI_OEM_4},
            {Keyboard::Definition::KeyRightBracket, Rml::Input::KI_OEM_6},
            {Keyboard::Definition::KeySemicolon, Rml::Input::KI_OEM_1},
            {Keyboard::Definition::KeyQuote, Rml::Input::KI_OEM_7},
            {Keyboard::Definition::KeyComma, Rml::Input::KI_OEM_COMMA},
            {Keyboard::Definition::KeyPeriod, Rml::Input::KI_OEM_PERIOD},
            {Keyboard::Definition::KeySlash, Rml::Input::KI_OEM_2},
            {Keyboard::Definition::KeyBackslash, Rml::Input::KI_OEM_5},
            {Keyboard::Definition::KeyGraveAccent, Rml::Input::KI_OEM_3},
            {Keyboard::Definition::KeyPause, Rml::Input::KI_PAUSE},
            {Keyboard::Definition::KeyNone, Rml::Input::KI_UNKNOWN},
        };
        static bool first = true;

        auto const addRange = [](KeyboardKey start, KeyboardKey end, Rml::Input::KeyIdentifier rmluiStart)
        {
            auto j = toUnderlying(rmluiStart);
            for(auto i = toUnderlying(start); i <= toUnderlying(end); i++)
            {
                map[static_cast<KeyboardKey>(i)] = static_cast<Rml::Input::KeyIdentifier>(j++);
            }
        };

        if(first)
        {
            addRange(Keyboard::Definition::KeyF1, Keyboard::Definition::KeyF12, Rml::Input::KI_F1);
            addRange(Keyboard::Definition::KeyNumPad0, Keyboard::Definition::KeyNumPad9, Rml::Input::KI_NUMPAD0);
            addRange(Keyboard::Definition::Key0, Keyboard::Definition::Key9, Rml::Input::KI_0);
            addRange(Keyboard::Definition::KeyA, Keyboard::Definition::KeyZ, Rml::Input::KI_A);
            first = false;
        }
        return map;
    }

    const RmluiSceneComponentImpl::KeyboardModifierMap& RmluiSceneComponentImpl::getKeyboardModifierMap() noexcept
    {
        static const KeyboardModifierMap map{
            {Keyboard::Definition::ModifierCtrl, Rml::Input::KM_CTRL},
            {Keyboard::Definition::ModifierShift, Rml::Input::KM_SHIFT},
            {Keyboard::Definition::ModifierAlt, Rml::Input::KM_ALT},
            {Keyboard::Definition::ModifierMeta, Rml::Input::KM_META},
            {Keyboard::Definition::KeyCapsLock, Rml::Input::KM_CAPSLOCK},
            {Keyboard::Definition::KeyNumLock, Rml::Input::KM_NUMLOCK},
            {Keyboard::Definition::KeyScrollLock, Rml::Input::KM_SCROLLLOCK},
        };
        return map;
    }

    int RmluiSceneComponentImpl::getKeyModifierState() const noexcept
    {
        int state = 0;
        if(!_app)
        {
            return state;
        }
        auto const& keyb = _app->getInput().getKeyboard();
        const auto& mods = keyb.getModifiers();

        for(const auto& elm : getKeyboardModifierMap())
        {
            if(const auto* modPtr = std::get_if<KeyboardModifier>(&elm.first))
            {
                if(mods.contains(*modPtr))
                {
                    state |= elm.second;
                }
            }
            else if(keyb.getKey(std::get<KeyboardKey>(elm.first)))
            {
                state |= elm.second;
            }
        }
        return state;
    }

    expected<void, std::string> RmluiSceneComponentImpl::onKeyboardKey(KeyboardKey key, const KeyboardModifiers& /*mods*/, bool down) noexcept
    {
        if(!_scene)
        {
            return {};
        }
        const auto& keyMap = getKeyboardMap();
        auto const itr = keyMap.find(key);
        if(itr == keyMap.end())
        {
            return unexpected<std::string>{"failed to find key"};
        }
        const auto& rmlKey = itr->second;
        auto const state = getKeyModifierState();
        for(auto [entity, canvas] : _scene->getComponents<RmluiCanvas>().each())
        {
            canvas.getImpl().processKey(rmlKey, state, down);
        }
        return {};
    }

    expected<void, std::string> RmluiSceneComponentImpl::onKeyboardChar(char32_t chr) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(!_scene)
            {
                return {};
            }
            auto result = StringUtils::toUtf8(chr);
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }
            auto const str = std::move(result).value();
            for(auto [entity, canvas] : _scene->getComponents<RmluiCanvas>().each())
            {
                canvas.getImpl().processTextInput(str);
            }
            return {};
        });
    }

    expected<void, std::string> RmluiSceneComponentImpl::onMouseActive(bool active) noexcept
    {
        if(active || !_scene)
        {
            return {};
        }
        for(auto [entity, canvas] : _scene->getComponents<RmluiCanvas>().each())
        {
            canvas.getImpl().processMouseLeave();
        }
        return {};
    }

    expected<void, std::string> RmluiSceneComponentImpl::onMousePositionChange(const glm::vec2& delta, const glm::vec2& absolute) noexcept
    {
        if(!_app || !_scene)
        {
            return {};
        }
        auto const& win = _app->getWindow();
        for(auto [entity, canvas] : _scene->getComponents<RmluiCanvas>().each())
        {
            if(!canvas.isInputEnabled())
            {
                continue;
            }
            auto const mode = canvas.getMousePositionMode();
            if(mode == RmluiCanvasMousePositionMode::Disabled)
            {
                continue;
            }
            auto const cam = canvas.getCurrentCamera();
            if(!cam)
            {
                continue;
            }
            auto const vp = cam->getCombinedViewport();

            if(mode == RmluiCanvasMousePositionMode::Relative)
            {
                auto const screenDelta = win.windowToScreenDelta(delta);
                auto const vpDelta = vp.screenToViewportDelta(screenDelta);
                canvas.getImpl().applyViewportMousePositionDelta(vpDelta);
            }
            else
            {
                auto const screenPos = win.windowToScreenPoint(absolute);
                auto const vpPos = vp.screenToViewportPoint(screenPos);
                canvas.getImpl().setViewportMousePosition(vpPos);
            }
        }
        return {};
    }

    expected<void, std::string> RmluiSceneComponentImpl::onMouseScrollChange(const glm::vec2& delta, const glm::vec2& /*absolute*/) noexcept
    {
        if(!_scene)
        {
            return {};
        }
        auto const rmlDelta = convert<Rml::Vector2f>(delta) * -1;
        auto const state = getKeyModifierState();
        for(auto [entity, canvas] : _scene->getComponents<RmluiCanvas>().each())
        {
            canvas.getImpl().processMouseWheel(rmlDelta, state);
        }
        return {};
    }

    expected<void, std::string> RmluiSceneComponentImpl::onMouseButton(MouseButton button, bool down) noexcept
    {
        if(!_scene)
        {
            return {};
        }
        int i = -1;
        switch(button)
        {
        case Mouse::Definition::ButtonLeft:
            i = 0;
            break;
        case Mouse::Definition::ButtonRight:
            i = 1;
            break;
        case Mouse::Definition::ButtonMiddle:
            i = 2;
            break;
        default:
            break;
        }
        auto const state = getKeyModifierState();
        for(auto [entity, canvas] : _scene->getComponents<RmluiCanvas>().each())
        {
            canvas.getImpl().processMouseButton(i, state, down);
        }
        return {};
    }

    RmluiSceneComponent::RmluiSceneComponent() noexcept
        : _impl{std::make_unique<RmluiSceneComponentImpl>()}
    {
    }

    RmluiSceneComponent::~RmluiSceneComponent() noexcept = default;

    RmluiSceneComponent::Definition RmluiSceneComponent::createDefinition() noexcept
    {
        Definition def;
        return def;
    }

    expected<void, std::string> RmluiSceneComponent::load(const Definition& def, IComponentLoadContext& context) noexcept
    {
        return _impl->load(def, context);
    }

    expected<void, std::string> RmluiSceneComponent::init(Scene& scene, App& app) noexcept
    {
        return _impl->init(scene, app);
    }

    expected<void, std::string> RmluiSceneComponent::shutdown() noexcept
    {
        return _impl->shutdown();
    }

    expected<bgfx::ViewId, std::string> RmluiSceneComponent::renderReset(bgfx::ViewId viewId) noexcept
    {
        return _impl->renderReset(viewId);
    }

    expected<void, std::string> RmluiSceneComponent::update(float deltaTime) noexcept
    {
        return _impl->update(deltaTime);
    }

    expected<void, std::string> RmluiRendererImpl::init(Camera& cam, Scene& scene, App& /*app*/) noexcept
    {
        _cam = cam;
        _scene = scene;
        return {};
    }

    expected<void, std::string> RmluiRendererImpl::shutdown() noexcept
    {
        _cam.reset();
        _scene.reset();
        return {};
    }

    expected<void, std::string> RmluiRendererImpl::render() noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            auto* encoder = bgfx::begin();
            std::vector<std::string> errors;
            for(auto const entity : _cam->getEntities<RmluiCanvas>())
            {
                auto& canvas = _scene->getComponent<RmluiCanvas>(entity).value();
                auto result = canvas.getImpl().render(*encoder);
                if(!result)
                {
                    errors.push_back(std::move(result).error());
                }
            }
            bgfx::end(encoder);
            return StringUtils::joinExpectedErrors(errors);
        });
    }

    expected<bgfx::ViewId, std::string> RmluiRendererImpl::renderReset(bgfx::ViewId viewId) noexcept
    {
        return catchExceptions([&] -> expected<bgfx::ViewId, std::string>
        {
            for(auto const entity : _cam->getEntities<RmluiCanvas>())
            {
                auto& canvas = _scene->getComponent<RmluiCanvas>(entity).value();
                viewId = canvas.getImpl().renderReset(viewId);
            }
            return viewId;
        });
    }

    expected<void, std::string> RmluiRendererImpl::afterRender(const CameraRenderContext& ctx) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            std::vector<std::string> errors;
            for(auto const entity : _cam->getEntities<RmluiCanvas>())
            {
                auto& canvas = _scene->getComponent<RmluiCanvas>(entity).value();
                auto result = canvas.getImpl().afterRender(ctx);
                if(!result)
                {
                    errors.push_back(std::move(result).error());
                }
            }
            return StringUtils::joinExpectedErrors(errors);
        });
    }

    RmluiRenderer::RmluiRenderer() noexcept
        : _impl{std::make_unique<RmluiRendererImpl>()}
    {
    }

    RmluiRenderer::~RmluiRenderer() noexcept = default;

    RmluiRenderer::Definition RmluiRenderer::createDefinition() noexcept
    {
        Definition def;
        return def;
    }

    expected<void, std::string> RmluiRenderer::load(const Definition& /*def*/, IComponentLoadContext& /*context*/) noexcept
    {
        return {};
    }

    expected<void, std::string> RmluiRenderer::init(Camera& cam, Scene& scene, App& app) noexcept
    {
        return _impl->init(cam, scene, app);
    }

    expected<void, std::string> RmluiRenderer::shutdown() noexcept
    {
        return _impl->shutdown();
    }

    expected<void, std::string> RmluiRenderer::render() noexcept
    {
        return _impl->render();
    }

    expected<bgfx::ViewId, std::string> RmluiRenderer::renderReset(bgfx::ViewId viewId) noexcept
    {
        return _impl->renderReset(viewId);
    }

    expected<void, std::string> RmluiRenderer::afterRender(const RenderContext& ctx) noexcept
    {
        return _impl->afterRender(ctx);
    }

} // namespace darmok
