#pragma once

#include <darmok/expected.hpp>
#include <darmok/lua.hpp>
#include <darmok/protobuf/scene.pb.h>
#include <darmok/scene.hpp>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace darmok
{
    class LuaEntity;
    class SceneDefinitionWrapper;
    class LuaDelegate;
    class IDataLoader;

    class LuaScript final
    {
      public:
        using Definition = protobuf::LuaScript;

        LuaScript(std::string_view content = {}) noexcept;
        ~LuaScript() noexcept;

        expected<void, std::string> init(lua_State* L, const LuaEntity& entity) noexcept;
        expected<void, std::string> load(const Definition& def) noexcept;
        void setDataLoader(IDataLoader& loader, const std::filesystem::path& basePath) noexcept;
        static std::filesystem::path getFullPath(const std::filesystem::path& basePath, std::string_view scriptPath) noexcept;
        expected<void, std::string> shutdown() noexcept;
        expected<void, std::string> update(float deltaTime) noexcept;

        static Definition createDefinition() noexcept;

      private:
        std::string _content;
        std::optional<std::string> _scriptPath;
        bool _compiled = false;
        std::filesystem::path _basePath;
        OptionalRef<IDataLoader> _loader;
        std::optional<luabridge::LuaRef> _obj;
        std::unique_ptr<LuaDelegate> _update;
        std::unique_ptr<LuaEntity> _entity;

        expected<void, std::string> doInit() noexcept;
        expected<void, std::string> loadContent() noexcept;
    };

    struct DARMOK_EXPORT LuaCompilerConfig final
    {
        std::filesystem::path rootPath;
        bool strip = true;
    };

    class DARMOK_EXPORT LuaCompiler final
    {
      public:
        using Config = LuaCompilerConfig;

        LuaCompiler(Config config = {}) noexcept;
        [[nodiscard]] expected<std::string, std::string> operator()(std::string_view source, const std::string& name = {}) const noexcept;
        expected<void, std::string> operator()(SceneDefinitionWrapper& scene) const noexcept;

      private:
        Config _config;
    };
    class LuaScriptRunner final : public ITypeSceneComponent<LuaScriptRunner>
    {
      public:
        using Definition = protobuf::LuaScriptRunner;

        LuaScriptRunner() noexcept;
        LuaScriptRunner(lua_State* L) noexcept;
        expected<void, std::string> init(Scene& scene, App& app) noexcept override;
        expected<void, std::string> load(const Definition& def) noexcept;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> update(float deltaTime) noexcept override;

        static Definition createDefinition() noexcept;

      private:
        lua_State* _luaView = nullptr;
        LuaStatePtr _lua;
        std::filesystem::path _scriptPath;
        OptionalRef<IDataLoader> _loader;
        std::weak_ptr<Scene> _scenePtr;
        OptionalRef<Scene> _scene;
        std::vector<Entity> _entities;

        [[nodiscard]] bool updatingEntity(Entity entity) const noexcept;
        expected<void, std::string> onScriptConstructed(EntityRegistry& registry, Entity entity) noexcept;
        expected<void, std::string> onScriptDestroyed(EntityRegistry& registry, Entity entity) noexcept;
    };
} // namespace darmok