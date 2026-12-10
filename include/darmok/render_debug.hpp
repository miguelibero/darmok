#pragma once

#include <bgfx/bgfx.h>
#include <darmok/color_fwd.hpp>
#include <darmok/export.h>
#include <darmok/render_scene.hpp>
#include <darmok/texture.hpp>
#include <memory>

namespace darmok
{
    class Mesh;
    class MeshData;
    class Program;
    class App;

    class DARMOK_EXPORT DebugRenderer final
    {
      public:
        expected<void, std::string> init(App& app) noexcept;
        expected<void, std::string> shutdown() noexcept;
        expected<void, std::string> renderMesh(MeshData& meshData, bgfx::ViewId viewId, bgfx::Encoder& encoder, uint8_t color, bool lines = true) noexcept;
        expected<void, std::string> renderMesh(const Mesh& mesh, bgfx::ViewId viewId, bgfx::Encoder& encoder, const Color& color = Colors::red(), bool lines = true) noexcept;
        const std::shared_ptr<Program>& getProgram() noexcept;

      private:
        std::unique_ptr<Texture> _tex;
        std::shared_ptr<Program> _prog;
        UniformHandle _textureUniform;
        UniformHandle _hasTexturesUniform;
        UniformHandle _colorUniform;
    };
} // namespace darmok