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
    Renderable& LuaRenderable::addEntityComponent1(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh)
    {
        return entity.addComponent<Renderable>(mesh);
    }

    Renderable& LuaRenderable::addEntityComponent2(LuaEntity& entity, const std::shared_ptr<Material>& material)
    {
        return entity.addComponent<Renderable>(material);
    }

    Renderable& LuaRenderable::addEntityComponent3(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh, const std::shared_ptr<Material>& material)
    {
        return entity.addComponent<Renderable>(mesh, material);
    }

    Renderable& LuaRenderable::addEntityComponent4(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh, const std::shared_ptr<Texture>& texture)
    {
        return entity.addComponent<Renderable>(mesh, texture);
    }

    Renderable& LuaRenderable::addEntityComponent5(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh, const Color& color)
    {
        return entity.addComponent<Renderable>(mesh, color);
    }

    OptionalRef<Renderable>::std_t LuaRenderable::getEntityComponent(LuaEntity& entity)
    {
        return entity.getComponent<Renderable>();
    }

    std::optional<LuaEntity> LuaRenderable::getEntity(const Renderable& renderable, const std::shared_ptr<Scene>& scene)
    {
        return LuaScene::getEntity(scene, renderable);
    }

    void LuaRenderable::bind(lua_State* L)
    {
        {
            auto def = luabridge::getGlobalNamespace(L).beginClass<Renderable::Definition>("RenderableDefinition", luaClassOptions);
            def.addConstructor(luaFactory<Renderable::Definition>([]
            {
                return Renderable::createDefinition();
            }));
            luaAdd(def, "get_entity_component", [](LuaEntityDefinition& entity)
            {
                return entity.getComponent<Renderable::Definition>();
            });
            LuaProtobufBinding{std::move(def)};
        }

        auto cls = luabridge::getGlobalNamespace(L).beginClass<Renderable>("Renderable", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<Renderable>::value();
        });
        cls.addProperty("type_id", [](const Renderable& /*self*/)
        {
            return entt::type_hash<Renderable>::value();
        });
        luaAdd(cls, "add_entity_component", &LuaRenderable::addEntityComponent1, &LuaRenderable::addEntityComponent2, &LuaRenderable::addEntityComponent3, &LuaRenderable::addEntityComponent4, &LuaRenderable::addEntityComponent5);
        luaAdd(cls, "get_entity_component", &LuaRenderable::getEntityComponent);
        luaAdd(cls, "get_entity", &LuaRenderable::getEntity);
        cls.addProperty("mesh", &Renderable::getMesh, [](Renderable& renderable, const std::shared_ptr<Mesh>& mesh)
        {
            renderable.setMesh(mesh);
        });
        cls.addProperty("material", &Renderable::getMaterial, [](Renderable& renderable, const std::shared_ptr<Material>& material)
        {
            renderable.setMaterial(material);
        });
        cls.addProperty("enabled", &Renderable::isEnabled, [](Renderable& renderable, bool enabled)
        {
            renderable.setEnabled(enabled);
        });
    }
} // namespace darmok
