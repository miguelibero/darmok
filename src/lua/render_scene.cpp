#include "lua/render_scene.hpp"
#include "lua/protobuf.hpp"
#include "lua/scene.hpp"
#include "lua/scene_serialize.hpp"
#include <darmok/color_fwd.hpp>
#include <darmok/material.hpp>
#include <darmok/mesh.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/program.hpp>
#include <darmok/render_scene.hpp>
#include <darmok/texture.hpp>
#include <entt/core/type_info.hpp>
#include <memory>
#include <optional>
#include <utility>

namespace darmok
{
    Renderable& LuaRenderable::addEntityComponent1(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh) noexcept
    {
        return entity.addComponent<Renderable>(mesh);
    }

    Renderable& LuaRenderable::addEntityComponent2(LuaEntity& entity, const std::shared_ptr<Material>& material) noexcept
    {
        return entity.addComponent<Renderable>(material);
    }

    Renderable& LuaRenderable::addEntityComponent3(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh, const std::shared_ptr<Material>& material) noexcept
    {
        return entity.addComponent<Renderable>(mesh, material);
    }

    Renderable& LuaRenderable::addEntityComponent4(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh, const std::shared_ptr<Texture>& texture) noexcept
    {
        return entity.addComponent<Renderable>(mesh, texture);
    }

    Renderable& LuaRenderable::addEntityComponent5(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh, const Color& color) noexcept
    {
        return entity.addComponent<Renderable>(mesh, color);
    }

    OptionalRef<Renderable>::std_t LuaRenderable::getEntityComponent(LuaEntity& entity) noexcept
    {
        return entity.getComponent<Renderable>();
    }

    std::optional<LuaEntity> LuaRenderable::getEntity(const Renderable& renderable, const std::shared_ptr<Scene>& scene) noexcept
    {
        return LuaScene::getEntity(scene, renderable);
    }

    void LuaRenderable::bind(sol::state_view& lua) noexcept
    {
        auto def = lua.new_usertype<Renderable::Definition>("RenderableDefinition",
                                                            sol::factories([]
                                                                           { return Renderable::createDefinition(); }),
                                                            "get_entity_component", [](LuaEntityDefinition& entity)
                                                            { return entity.getComponent<Renderable::Definition>(); });
        LuaProtobufBinding{std::move(def)};

        lua.new_usertype<Renderable>("Renderable", sol::no_constructor,
                                     "type_id", sol::property(&entt::type_hash<Renderable>::value),
                                     "add_entity_component", sol::overload(&LuaRenderable::addEntityComponent1, &LuaRenderable::addEntityComponent2, &LuaRenderable::addEntityComponent3, &LuaRenderable::addEntityComponent4, &LuaRenderable::addEntityComponent5),
                                     "get_entity_component", &LuaRenderable::getEntityComponent,
                                     "get_entity", &LuaRenderable::getEntity,
                                     "mesh", sol::property(&Renderable::getMesh, &Renderable::setMesh),
                                     "material", sol::property(&Renderable::getMaterial, &Renderable::setMaterial),
                                     "enabled", sol::property(&Renderable::isEnabled, &Renderable::setEnabled));
    }
} // namespace darmok
