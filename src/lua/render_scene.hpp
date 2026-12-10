#pragma once

#include "lua/lua.hpp"
#include <darmok/color_fwd.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/scene_fwd.hpp>
#include <optional>

namespace darmok
{
    class Renderable;
    class LuaEntity;
    class LuaEntityDefinition;
    class Scene;
    class Mesh;
    class Texture;
    struct Material;
    class Program;

    namespace protobuf
    {
        class Renderable;
    };

    class LuaRenderable final
    {
      public:
        static void bind(sol::state_view& lua);

      private:
        OptionalRef<Renderable> _renderable;

        static Renderable& addEntityComponent1(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh);
        static Renderable& addEntityComponent2(LuaEntity& entity, const std::shared_ptr<Material>& material);
        static Renderable& addEntityComponent3(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh, const std::shared_ptr<Material>& material);
        static Renderable& addEntityComponent4(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh, const std::shared_ptr<Texture>& texture);
        static Renderable& addEntityComponent5(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh, const Color& color);
        static OptionalRef<Renderable>::std_t getEntityComponent(LuaEntity& entity);
        static std::optional<LuaEntity> getEntity(const Renderable& renderable, const std::shared_ptr<Scene>& scene);
    };
} // namespace darmok