#include "detail/scene.hpp"
#include <bgfx/bgfx.h>
#include <darmok/camera.hpp>
#include <darmok/color_fwd.hpp>
#include <darmok/expected.hpp>
#include <darmok/material.hpp>
#include <darmok/mesh.hpp>
#include <darmok/program.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/render_scene.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/shape.hpp>
#include <darmok/texture.hpp>
#include <memory>
#include <string>

using namespace entt::literals;

namespace darmok
{
    Renderable::Renderable(const std::shared_ptr<Mesh>& mesh, const std::shared_ptr<Material>& material) noexcept
        : _mesh{mesh}, _material{material}, _enabled{true}
    {
    }

    Renderable::Renderable(const std::shared_ptr<Mesh>& mesh, const std::shared_ptr<Texture>& texture) noexcept
        : Renderable(mesh, std::make_shared<Material>(texture))
    {
    }

    Renderable::Renderable(const std::shared_ptr<Mesh>& mesh, const Color& color) noexcept
        : Renderable(mesh, std::make_shared<Material>(color))
    {
    }

    Renderable::Renderable(const std::shared_ptr<Material>& material) noexcept
        : Renderable(nullptr, material)
    {
    }

    std::shared_ptr<Mesh> Renderable::getMesh() const noexcept
    {
        return _mesh;
    }

    Renderable& Renderable::setMesh(const std::shared_ptr<Mesh>& mesh) noexcept
    {
        _mesh = mesh;
        return *this;
    }

    std::shared_ptr<Material> Renderable::getMaterial() const noexcept
    {
        return _material;
    }

    Renderable& Renderable::setMaterial(const std::shared_ptr<Material>& material) noexcept
    {
        _material = material;
        return *this;
    }

    bool Renderable::isEnabled() const noexcept
    {
        return _enabled;
    }

    Renderable& Renderable::setEnabled(bool enabled) noexcept
    {
        _enabled = enabled;
        return *this;
    }

    bool Renderable::valid() const noexcept
    {
        return _mesh != nullptr && _material != nullptr;
    }

    expected<void, std::string> Renderable::render(bgfx::Encoder& encoder) const noexcept
    {
        if(!_enabled)
        {
            return {};
        }
        return _mesh->render(encoder);
    }

    expected<void, std::string> Renderable::load(const Definition& def, IComponentLoadContext& ctxt) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(!def.mesh_path().empty())
            {
                auto meshResult = ctxt.getAssets().getMeshLoader().load(def.mesh_path());
                if(!meshResult)
                {
                    return unexpected{"mesh " + def.mesh_path() + ": " + meshResult.error()};
                }
                _mesh = meshResult.value();
            }
            if(!def.material_path().empty())
            {
                auto matResult = ctxt.getAssets().getMaterialLoader().load(def.material_path());
                if(!matResult)
                {
                    return unexpected{"material " + def.material_path() + ": " + matResult.error()};
                }
                _material = matResult.value();
            }

            return {};
        });
    }

    Renderable::Definition Renderable::createDefinition() noexcept
    {
        return {};
    }
} // namespace darmok