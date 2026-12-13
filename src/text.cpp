#include <algorithm>
#include <bgfx/bgfx.h>
#include <bgfx/defines.h>
#include <cstddef>
#include <cstdint>
#include <darmok/app.hpp>
#include <darmok/asset.hpp>
#include <darmok/camera.hpp>
#include <darmok/color.hpp>
#include <darmok/color_fwd.hpp>
#include <darmok/convert.hpp>
#include <darmok/data.hpp>
#include <darmok/expected.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/program.hpp>
#include <darmok/scene.hpp>
#include <darmok/scene_filter.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/shape.hpp>
#include <darmok/string.hpp>
#include <darmok/text.hpp>
#include <darmok/texture.hpp>
#include <darmok/texture_atlas.hpp>
#include <filesystem>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/ext/vector_uint2.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace darmok
{
    Text::Definition Text::createDefinition() noexcept
    {
        Definition def;
        def.set_axis(Definition::AxisHorizontal);
        def.set_direction(Definition::DirectionPositive);
        def.set_line_direction(Definition::DirectionNegative);
        def.set_orientation(Definition::OrientationLeft);
        *def.mutable_color() = convert<protobuf::Color>(Colors::black());
        *def.mutable_border_color() = convert<protobuf::Color>(Colors::black());

        return def;
    }

    Text::Text(const std::shared_ptr<IFont>& font, const std::string& content) noexcept
        : _font{font}, _def{createDefinition()}
    {
        setContent(content);
    }

    Color Text::getColor() const noexcept
    {
        return convert<Color>(_def.color());
    }

    Text& Text::setColor(const Color& color) noexcept
    {
        if(convert<Color>(_def.color()) != color)
        {
            *_def.mutable_color() = convert<protobuf::Color>(color);
            _changed = true;
        }
        return *this;
    }

    Color Text::getBorderColor() const noexcept
    {
        return convert<Color>(_def.border_color());
    }

    Text& Text::setBorderColor(const Color& color) noexcept
    {
        if(convert<Color>(_def.border_color()) != color)
        {
            *_def.mutable_border_color() = convert<protobuf::Color>(color);
            _changed = true;
        }
        return *this;
    }

    float Text::getBorderWidth() const noexcept
    {
        return _def.border_width();
    }

    Text& Text::setBorderWidth(float width) noexcept
    {
        _def.set_border_width(width);
        return *this;
    }

    const Text::Definition& Text::getDefinition() const noexcept
    {
        return _def;
    }

    Text::Definition& Text::getDefinition() noexcept
    {
        return _def;
    }

    Text& Text::setDefinition(const Definition& def) noexcept
    {
        _def = def;
        _changed = true;
        return *this;
    }

    glm::uvec2 Text::getContentSize() const noexcept
    {
        return convert<glm::uvec2>(_def.content_size());
    }

    Text& Text::setContentSize(const glm::uvec2& size) noexcept
    {
        if(convert<glm::uvec2>(_def.content_size()) != size)
        {
            *_def.mutable_content_size() = convert<protobuf::Uvec2>(size);
            _changed = true;
        }
        return *this;
    }

    Text::Definition::Orientation Text::getOrientation() const noexcept
    {
        return _def.orientation();
    }

    Text& Text::setOrientation(Definition::Orientation ori) noexcept
    {
        if(_def.orientation() != ori)
        {
            _def.set_orientation(ori);
            _changed = true;
        }
        return *this;
    }

    std::shared_ptr<IFont> Text::getFont() noexcept
    {
        return _font;
    }

    Text& Text::setFont(const std::shared_ptr<IFont>& font) noexcept
    {
        if(_font == font)
        {
            return *this;
        }
        _font = font;
        _changed = true;
        return *this;
    }

    const std::string& Text::getContentString() const noexcept
    {
        return _def.content();
    }

    expected<std::u32string, std::string> Text::getContent() const noexcept
    {
        return StringUtils::toUtf32(_def.content());
    }

    Text& Text::setContent(const std::string& str) noexcept
    {
        if(_def.content() != str)
        {
            _def.set_content(str);
            _changed = true;
        }
        return *this;
    }

    expected<void, std::string> Text::setContent(const std::u32string& str) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            auto result = StringUtils::toUtf8(str);
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }
            setContent(result.value());
            return {};
        });
    }

    bool Text::hasMesh() const noexcept
    {
        return _font && _mesh && _vertexNum > 0 && _indexNum > 0;
    }

    expected<void, std::string> Text::render(bgfx::ViewId /*viewId*/, bgfx::Encoder& encoder) const noexcept
    {
        if(!_font || !_mesh)
        {
            return {};
        }
        if(_vertexNum == 0 || _indexNum == 0)
        {
            return {};
        }
        return _mesh->render(encoder, {
                                          .numVertices = _vertexNum,
                                          .numIndices = _indexNum,
                                      });
    }

    expected<void, std::string> Text::update(const bgfx::VertexLayout& layout) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(!_font)
            {
                return {};
            }
            auto const fontRevision = _font->getRevision();
            if(!_changed && fontRevision == _fontRevision)
            {
                return {};
            }

            auto dataResult = createMeshData(*_font, _def);
            if(!dataResult)
            {
                return unexpected{std::move(dataResult).error()};
            }
            auto& data = dataResult.value();
            if(data.empty())
            {
                _vertexNum = 0;
                _indexNum = 0;
                _fontRevision = fontRevision;
                _changed = false;
                return {};
            }

            data *= getColor();

            Data vertexData;
            Data indexData;
            data.exportData(layout, vertexData, indexData);
            if(!_mesh)
            {
                Mesh::Config const config{.type = Mesh::Definition::Dynamic};
                auto meshResult = Mesh::load(layout, vertexData, indexData, config);
                if(!meshResult)
                {
                    return unexpected{std::move(meshResult).error()};
                }
                _mesh = std::move(meshResult).value();
            }
            else
            {
                auto result = _mesh->updateVertices(vertexData);
                if(!result)
                {
                    return unexpected{std::move(result).error()};
                }
                result = _mesh->updateIndices(indexData);
                if(!result)
                {
                    return unexpected{std::move(result).error()};
                }
            }
            _vertexNum = static_cast<uint32_t>(data.vertices.size());
            _indexNum = static_cast<uint32_t>(data.indices.size());
            _fontRevision = fontRevision;
            _changed = false;
            return {};
        });
    }

    glm::vec2 Text::getGlyphAdvanceFactor(const Definition& def) noexcept
    {
        auto const factor = def.direction() == Definition::DirectionNegative ? -1 : 1;
        if(def.axis() == Definition::AxisVertical)
        {
            return {0, factor};
        }
        return {factor, 0};
    }

    expected<void, std::string> Text::load(const Definition& def, IComponentLoadContext& context) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            auto fontResult = context.getAssets().getFontLoader().load(def.font_path());
            if(!fontResult)
            {
                return unexpected{"error loading font: " + fontResult.error()};
            }
            _def = def;
            _font = fontResult.value();
            _changed = true;
            return {};
        });
    }

    MeshData Text::createMeshData(const std::u32string& content, const IFont& font, const Definition& def) noexcept
    {
        struct Line
        {
            MeshData mesh;
            float length = 0.F;
        };

        const bool horizontal = def.axis() != Definition::AxisVertical;
        const float step = font.getLineSize();
        const auto glyphAdv = getGlyphAdvanceFactor(def);
        const float dirSign = def.direction() == Definition::DirectionNegative ? -1.F : 1.F;
        const float lineSign = def.line_direction() == Definition::DirectionNegative ? -1.F : 1.F;
        const auto contentSize = glm::vec2{convert<glm::uvec2>(def.content_size())};
        const float alongLimit = horizontal ? contentSize.x : contentSize.y;
        const float crossLimit = horizontal ? contentSize.y : contentSize.x;

        std::vector<Line> lines(1);
        for(const auto& chr : content)
        {
            if(chr == U'\n')
            {
                lines.emplace_back();
                continue;
            }
            auto glyph = font.getGlyph(chr);
            if(!glyph)
            {
                continue;
            }

            auto const glyphSize = convert<glm::uvec2>(glyph->size());
            auto const glyphTexPos = convert<glm::uvec2>(glyph->texture_position());
            auto glyphOffset = convert<glm::vec2>(glyph->offset());
            auto const glyphOriginalSize = glm::vec2{convert<glm::uvec2>(glyph->original_size())};
            auto const advance = horizontal ? glyphOriginalSize.x : glyphOriginalSize.y;

            if(alongLimit > 0.F && lines.back().length > 0.F && lines.back().length + advance > alongLimit)
            {
                lines.emplace_back();
            }
            auto& line = lines.back();
            glyphOffset += glyphAdv * line.length;

            MeshData glyphMesh{Rectangle{glyphSize, glm::vec2{glyphSize} * 0.5F}};
            glyphMesh.scaleTexCoords(glyphSize);
            glyphMesh.translateTexCoords(glyphTexPos);
            glyphMesh.translatePositions({glyphOffset, 0});

            line.mesh += glyphMesh;
            line.length += advance;
        }

        float maxLength = 0.F;
        for(auto const& line : lines)
        {
            maxLength = std::max(maxLength, line.length);
        }
        const auto lineNum = static_cast<float>(lines.size());

        // container and block extents along the line axis and across it
        const float alongSize = alongLimit > 0.F ? alongLimit : maxLength;
        const float crossSize = crossLimit > 0.F ? crossLimit : lineNum * step;
        const float alongMin = dirSign > 0.F ? 0.F : -alongSize;
        const float alongMax = dirSign > 0.F ? alongSize : 0.F;
        const float crossMin = lineSign > 0.F ? 0.F : step - crossSize;
        const float crossMax = lineSign > 0.F ? crossSize : step;
        const float blockCrossMin = lineSign > 0.F ? 0.F : -(lineNum - 1.F) * step;
        const float blockCrossMax = lineSign > 0.F ? ((lineNum - 1.F) * step) + step : step;

        const auto ori = def.orientation();
        auto const align = [ori](Definition::Orientation minEdge, Definition::Orientation maxEdge,
                                 float cMin, float cMax, float bMin, float bMax) -> float
        {
            if(ori == Definition::OrientationCenter)
            {
                return ((cMin - bMin) + (cMax - bMax)) * 0.5F;
            }
            if(ori == minEdge)
            {
                return cMin - bMin;
            }
            if(ori == maxEdge)
            {
                return cMax - bMax;
            }
            return 0.F;
        };

        // the y axis points up, so the minimum edge is the bottom one
        const auto alongMinEdge = horizontal ? Definition::OrientationLeft : Definition::OrientationBottom;
        const auto alongMaxEdge = horizontal ? Definition::OrientationRight : Definition::OrientationTop;
        const auto crossMinEdge = horizontal ? Definition::OrientationBottom : Definition::OrientationLeft;
        const auto crossMaxEdge = horizontal ? Definition::OrientationTop : Definition::OrientationRight;

        const float crossShift = align(crossMinEdge, crossMaxEdge, crossMin, crossMax, blockCrossMin, blockCrossMax);

        MeshData meshData;
        for(size_t i = 0; i < lines.size(); ++i)
        {
            auto& line = lines[i];
            if(line.mesh.empty())
            {
                continue;
            }
            const float lineMin = dirSign > 0.F ? 0.F : -line.length;
            const float lineMax = lineMin + line.length;
            const float alongShift = align(alongMinEdge, alongMaxEdge, alongMin, alongMax, lineMin, lineMax);
            const float cross = (lineSign * static_cast<float>(i) * step) + crossShift;
            glm::vec2 const offset = horizontal ? glm::vec2{alongShift, cross} : glm::vec2{cross, alongShift};
            line.mesh.translatePositions({offset, 0});
            meshData += line.mesh;
        }

        // TODO: maybe add getter of the size to the font interface
        // to not assume that the size is the diffuse texture size
        auto const tex = font.getTexture();
        auto texScale = glm::vec2{1};
        if(tex)
        {
            texScale /= glm::vec2{tex->getSize()};
        }

        meshData.scalePositions({texScale, 1.F});
        meshData.scaleTexCoords(texScale);

        return meshData;
    }

    expected<MeshData, std::string> Text::createMeshData(const IFont& font, const Definition& def) noexcept
    {
        return catchExceptions([&] -> expected<MeshData, std::string>
        {
            auto contentResult = StringUtils::toUtf32(def.content());
            if(!contentResult)
            {
                return unexpected{std::move(contentResult).error()};
            }
            return createMeshData(contentResult.value(), font, def);
        });
    }

    TextRenderer::Definition TextRenderer::createDefinition() noexcept
    {
        Definition def;
        return def;
    }

    TextRenderer::TextRenderer(const std::shared_ptr<Program>& prog) noexcept
        : _prog{prog}
    {
    }

    expected<void, std::string> TextRenderer::init(Camera& cam, Scene& scene, App& /*app*/) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(!_prog)
            {
                auto progResult = StandardProgramLoader::load(Program::Standard::Gui);
                if(!progResult)
                {
                    return unexpected{std::move(progResult).error()};
                }
                _prog = progResult.value();
            }
            auto sdfProgResult = StandardProgramLoader::load(Program::Standard::Sdf);
            if(!sdfProgResult)
            {
                return unexpected{std::move(sdfProgResult).error()};
            }
            _sdfProg = sdfProgResult.value();
            _scene = scene;
            _cam = cam;
            _colorUniform = {"u_color", bgfx::UniformType::Vec4};
            _textureUniform = {"s_texColor", bgfx::UniformType::Sampler};
            _sdfParamsUniform = {"u_sdfParams", bgfx::UniformType::Vec4};
            _sdfBorderColorUniform = {"u_sdfBorderColor", bgfx::UniformType::Vec4};
            return {};
        });
    }

    expected<void, std::string> TextRenderer::load(const Definition& /*def*/) noexcept
    {
        return {};
    }

    expected<void, std::string> TextRenderer::shutdown() noexcept
    {
        _scene.reset();
        _cam.reset();
        _colorUniform.reset();
        _textureUniform.reset();
        _sdfParamsUniform.reset();
        _sdfBorderColorUniform.reset();
        _prog.reset();
        _sdfProg.reset();
        return {};
    }

    expected<void, std::string> TextRenderer::update(float /*deltaTime*/) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(!_scene || !_cam)
            {
                return unexpected<std::string>{"camera not loaded"};
            }
            auto const entities = _cam->getEntities<Text>();
            std::unordered_map<std::shared_ptr<IFont>, std::unordered_set<char32_t>> fontChars;
            for(auto const entity : entities)
            {
                auto& text = _scene->getComponent<Text>(entity).value();
                if(auto const font = text.getFont())
                {
                    auto contentResult = text.getContent();
                    if(!contentResult)
                    {
                        return unexpected{std::move(contentResult).error()};
                    }
                    auto& content = contentResult.value();
                    fontChars[font].insert(content.begin(), content.end());
                }
            }
            std::vector<std::string> errors;
            for(auto& [font, chars] : fontChars)
            {
                auto updateResult = font->update(chars);
                if(!updateResult)
                {
                    errors.push_back(std::move(updateResult).error());
                }
            }
            for(auto const entity : entities)
            {
                auto& text = _scene->getComponent<Text>(entity).value();
                auto result = text.update(_prog->getVertexLayout());
                if(!result)
                {
                    errors.push_back(std::move(result).error());
                }
            }
            return StringUtils::joinExpectedErrors(errors);
        });
    }

    expected<void, std::string> TextRenderer::afterRender(const RenderContext& ctx) noexcept
    {
        if(!_scene || !_cam)
        {
            return unexpected<std::string>{"camera not loaded"};
        }
        auto const entities = _cam->getEntities<Text>();

        static const uint64_t state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_DEPTH_TEST_LEQUAL | BGFX_STATE_MSAA | BGFX_STATE_BLEND_ALPHA;

        std::vector<std::string> errors;

        for(auto const entity : entities)
        {
            auto const text = _scene->getComponent<Text>(entity);
            if(!text->getFont() || !text->getFont()->getTexture())
            {
                continue;
            }

            auto result = _cam->beforeRenderEntity(entity, ctx);
            if(!result)
            {
                errors.push_back(std::move(result).error());
                continue;
            }
            if(!text->hasMesh())
            {
                continue;
            }
            auto renderResult = text->render(ctx.viewId, ctx.encoder);
            if(!renderResult)
            {
                errors.push_back(std::move(renderResult).error());
                continue;
            }
            auto v = Colors::normalize(text->getColor());
            ctx.encoder.setUniform(_colorUniform, glm::value_ptr(v));
            auto const font = text->getFont();
            ctx.encoder.setTexture(0, _textureUniform, font->getTexture()->getHandle());

            auto prog = _prog;
            auto const distRange = font->getDistanceFieldRange();
            if(distRange > 0.F)
            {
                prog = _sdfProg;
                // the distance field is normalized so that the glyph edge is at 0.5
                // and the distance range maps to the [0, 0.5] interval
                auto const width = std::clamp(text->getBorderWidth() / distRange * 0.5F, 0.F, 0.5F);
                glm::vec4 params{width, 0.F, 0.F, 0.F};
                ctx.encoder.setUniform(_sdfParamsUniform, glm::value_ptr(params));
                auto borderColor = Colors::normalize(text->getBorderColor());
                ctx.encoder.setUniform(_sdfBorderColorUniform, glm::value_ptr(borderColor));
            }

            ctx.encoder.setState(state);
            _cam->beforeRenderSubmit(ctx);
            ctx.encoder.submit(ctx.viewId, prog->getHandle());
        }

        return StringUtils::joinExpectedErrors(errors);
    }

    TextureAtlasFont::TextureAtlasFont(const std::shared_ptr<TextureAtlas>& atlas) noexcept
        : _atlas{atlas}
    {
    }

    std::shared_ptr<Texture> TextureAtlasFont::getTexture() const noexcept
    {
        return _atlas ? _atlas->texture : nullptr;
    }

    std::optional<TextureAtlasFont::Glyph> TextureAtlasFont::getGlyph(char32_t chr) const noexcept
    {
        if(!_atlas)
        {
            return std::nullopt;
        }
        auto keyResult = StringUtils::toUtf8(chr);
        if(!keyResult)
        {
            return std::nullopt;
        }
        auto const elm = _atlas->getElement(*keyResult);
        if(!elm)
        {
            return std::nullopt;
        }
        Glyph glyph;
        *glyph.mutable_size() = elm->size();
        *glyph.mutable_texture_position() = elm->texture_position();
        *glyph.mutable_offset() = elm->offset();
        *glyph.mutable_original_size() = elm->original_size();
        return glyph;
    }

    float TextureAtlasFont::getLineSize() const noexcept
    {
        if(!_atlas)
        {
            return 0.0F;
        }
        auto const elm = _atlas->getElement("line");
        if(elm)
        {
            const auto& size = elm->original_size();
            return std::max(size.x(), size.y());
        }
        float size = 0;
        for(auto const& elm : _atlas->elements)
        {
            const auto& elmSize = elm.original_size();
            size = std::max<float>(elmSize.x(), size);
            size = std::max<float>(elmSize.y(), size);
        }
        return size;
    }

    TextureAtlasFontLoader::TextureAtlasFontLoader(ITextureAtlasLoader& atlasLoader) noexcept
        : _atlasLoader{atlasLoader}
    {
    }

    Task<TextureAtlasFontLoader::Result> TextureAtlasFontLoader::loadAsync(std::stop_token stop, std::filesystem::path path) noexcept
    {
        auto atlasResult = co_await _atlasLoader.loadAsync(stop, path);
        if(!atlasResult)
        {
            co_return unexpected{std::move(atlasResult).error()};
        }
        co_return std::make_shared<TextureAtlasFont>(atlasResult.value());
    }

} // namespace darmok
