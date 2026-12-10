#pragma once

#include <darmok/color.hpp>
#include <darmok/export.h>
#include <darmok/mesh.hpp>
#include <darmok/program.hpp>
#include <darmok/protobuf/camera.pb.h>
#include <darmok/render_scene.hpp>

#include <memory>
#include <vector>

namespace darmok
{
    class Texture;
    class Program;

    class DARMOK_EXPORT SkyboxRenderer final : public ITypeCameraComponent<SkyboxRenderer>
    {
      public:
        using Definition = protobuf::SkyboxRenderer;

        SkyboxRenderer(const std::shared_ptr<Texture>& texture = nullptr) noexcept;
        expected<void, std::string> init(Camera& cam, Scene& scene, App& app) noexcept override;
        expected<void, std::string> load(const Definition& def, IComponentLoadContext& context) noexcept;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> afterRender(const RenderContext& ctx) noexcept override;
        void setDefines(const ProgramDefines& defines) noexcept;

        static Definition createDefinition() noexcept;

      private:
        OptionalRef<Camera> _cam;
        std::unique_ptr<Mesh> _mesh;
        UniformHandle _texUniform;
        std::shared_ptr<Texture> _texture;
        std::unique_ptr<Program> _program;
        ProgramDefines _defines;
    };

    class GridRenderer final : public ITypeCameraComponent<GridRenderer>
    {
      public:
        using Definition = protobuf::GridRenderer;

        static Definition createDefinition() noexcept;

        GridRenderer(const Definition& def = createDefinition()) noexcept;
        expected<void, std::string> init(Camera& cam, Scene& scene, App& app) noexcept override;
        expected<void, std::string> load(const Definition& def) noexcept;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> afterRender(const RenderContext& ctx) noexcept override;

      private:
        Definition _def;
        OptionalRef<Camera> _cam;
        std::unique_ptr<Program> _program;
        std::unique_ptr<Mesh> _mesh;
        UniformHandle _majorColorUniform;
        UniformHandle _minorColorUniform;
        UniformHandle _xColorUniform;
        UniformHandle _zColorUniform;
        UniformHandle _gridParamsUniform;
        UniformHandle _depthParamsUniform;
        UniformHandle _fadeParamsUniform;
    };

    class DARMOK_EXPORT EnvironmentMap final
    {
      public:
    };
} // namespace darmok
