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
        static void bind(sol::state_view& lua) noexcept;

      private:
        OptionalRef<Renderable> _renderable;

        static Renderable& addEntityComponent1(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh) noexcept;
        static Renderable& addEntityComponent2(LuaEntity& entity, const std::shared_ptr<Material>& material) noexcept;
        static Renderable& addEntityComponent3(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh, const std::shared_ptr<Material>& material) noexcept;
        static Renderable& addEntityComponent4(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh, const std::shared_ptr<Texture>& texture) noexcept;
        static Renderable& addEntityComponent5(LuaEntity& entity, const std::shared_ptr<Mesh>& mesh, const Color& color) noexcept;
        static OptionalRef<Renderable>::std_t getEntityComponent(LuaEntity& entity) noexcept;
        static std::optional<LuaEntity> getEntity(const Renderable& renderable, const std::shared_ptr<Scene>& scene) noexcept;
    };
} // namespace darmok