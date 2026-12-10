#pragma once

#include <darmok/color.hpp>
#include <darmok/export.h>
#include <darmok/glm_serialize.hpp>
#include <darmok/material.hpp>
#include <darmok/mesh.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/protobuf/text.pb.h>
#include <darmok/protobuf/texture_atlas.pb.h>
#include <darmok/render_scene.hpp>

#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include <bgfx/bgfx.h>
#include <bx/bx.h>

namespace darmok
{
    class DARMOK_EXPORT BX_NO_VTABLE IFont
    {
      public:
        using Glyph = protobuf::TextureAtlasElement;

        virtual ~IFont() = default;

        [[nodiscard]] virtual std::optional<Glyph> getGlyph(char32_t chr) const noexcept = 0;
        [[nodiscard]] virtual std::shared_ptr<Texture> getTexture() const noexcept = 0;
        [[nodiscard]] virtual float getLineSize() const noexcept = 0;
        // distance field range in texels, 0 for regular (non distance field) fonts
        [[nodiscard]] virtual float getDistanceFieldRange() const noexcept
        {
            return 0.F;
        }

        [[nodiscard]] virtual expected<void, std::string> update(const std::unordered_set<char32_t>& /*chars*/) noexcept
        {
            return {};
        };

        // changes every time the glyph positions or the texture change,
        // texts that were built with an older revision need to be rebuilt
        [[nodiscard]] virtual uint32_t getRevision() const noexcept
        {
            return 0;
        }
    };

    class DARMOK_EXPORT BX_NO_VTABLE IFontLoader : public ILoader<IFont>
    {
    };

    class DARMOK_EXPORT Text final
    {
      public:
        using Definition = protobuf::Text;

        static Definition createDefinition() noexcept;

        Text(const std::shared_ptr<IFont>& font = nullptr, const std::string& content = "") noexcept;
        std::shared_ptr<IFont> getFont() noexcept;
        Text& setFont(const std::shared_ptr<IFont>& font) noexcept;
        const std::string& getContentString() const noexcept;
        expected<std::u32string, std::string> getContent() const noexcept;
        Text& setContent(const std::string& str) noexcept;
        expected<void, std::string> setContent(const std::u32string& str) noexcept;
        Color getColor() const noexcept;
        Text& setColor(const Color& color) noexcept;
        Color getBorderColor() const noexcept;
        Text& setBorderColor(const Color& color) noexcept;
        float getBorderWidth() const noexcept;
        Text& setBorderWidth(float width) noexcept;

        const Definition& getDefinition() const noexcept;
        Definition& getDefinition() noexcept;
        Text& setDefinition(const Definition& def) noexcept;
        glm::uvec2 getContentSize() const noexcept;
        Text& setContentSize(const glm::uvec2& size) noexcept;
        Definition::Orientation getOrientation() const noexcept;
        Text& setOrientation(Definition::Orientation ori) noexcept;

        expected<void, std::string> update(const bgfx::VertexLayout& layout) noexcept;
        bool hasMesh() const noexcept;
        expected<void, std::string> render(bgfx::ViewId viewId, bgfx::Encoder& encoder) const noexcept;
        expected<void, std::string> load(const Definition& def, IComponentLoadContext& context) noexcept;
        static MeshData createMeshData(const std::u32string& content, const IFont& font, const Definition& def = {}) noexcept;

      private:
        std::shared_ptr<IFont> _font;
        std::optional<Mesh> _mesh;
        bool _changed{false};
        uint32_t _fontRevision{0};
        uint32_t _vertexNum{0};
        uint32_t _indexNum{0};
        Definition _def;

        static glm::vec2 getGlyphAdvanceFactor(const Definition& def) noexcept;

        static expected<MeshData, std::string> createMeshData(const IFont& font, const Definition& def = {}) noexcept;
    };

    class DARMOK_EXPORT TextRenderer final : public ITypeCameraComponent<TextRenderer>
    {
      public:
        using Definition = protobuf::TextRenderer;
        TextRenderer(const std::shared_ptr<Program>& prog = nullptr) noexcept;
        expected<void, std::string> init(Camera& cam, Scene& scene, App& app) noexcept override;
        expected<void, std::string> load(const Definition& def) noexcept;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> update(float deltaTime) noexcept override;
        expected<void, std::string> afterRender(const RenderContext& ctx) noexcept override;
        static Definition createDefinition() noexcept;

      private:
        OptionalRef<Scene> _scene;
        OptionalRef<Camera> _cam;
        std::shared_ptr<Program> _prog;
        std::shared_ptr<Program> _sdfProg;
        UniformHandle _colorUniform;
        UniformHandle _sdfParamsUniform;
        UniformHandle _sdfBorderColorUniform;
        UniformHandle _textureUniform;
    };

    struct TextureAtlas;
    class Program;

    class DARMOK_EXPORT TextureAtlasFont final : public IFont
    {
      public:
        TextureAtlasFont(const std::shared_ptr<TextureAtlas>& atlas) noexcept;
        [[nodiscard]] std::optional<Glyph> getGlyph(char32_t chr) const noexcept override;
        [[nodiscard]] float getLineSize() const noexcept override;
        [[nodiscard]] std::shared_ptr<Texture> getTexture() const noexcept override;

      private:
        std::shared_ptr<TextureAtlas> _atlas;
    };

    class ITextureAtlasLoader;

    class DARMOK_EXPORT TextureAtlasFontLoader final : public IFontLoader
    {
      public:
        TextureAtlasFontLoader(ITextureAtlasLoader& atlasLoader) noexcept;
        Task<Result> loadAsync(std::stop_token stop, std::filesystem::path path) noexcept override;

      private:
        ITextureAtlasLoader& _atlasLoader;
    };
} // namespace darmok
