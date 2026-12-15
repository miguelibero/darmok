#pragma once

#include "lua/coroutine.hpp"
#include "lua/glm.hpp"
#include "lua/lua.hpp"
#include "lua/utils.hpp"

#include <darmok/app.hpp>
#include <darmok/lua.hpp>
#include <darmok/optional_ref.hpp>

#include <bgfx/bgfx.h>

#include <filesystem>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <vector>

namespace bx
{
    class CommandLine;
}

namespace luabridge
{
    template <>
    struct Stack<bgfx::RendererType::Enum> : Enum<bgfx::RendererType::Enum>
    {
    };
} // namespace luabridge

namespace darmok
{
    LuaStatePtr createLuaState(App& app);

    class LuaAppUpdater final : public ITypeAppUpdater<LuaAppUpdater>
    {
      public:
        LuaAppUpdater(const LuaRef& obj) noexcept;
        [[nodiscard]] const LuaDelegate& getDelegate() const;

        expected<void, std::string> update(float deltaTime) noexcept override;

      private:
        LuaDelegate _delegate;
    };

    class LuaAppUpdaterFilter final : public IAppUpdaterFilter
    {
      public:
        LuaAppUpdaterFilter(LuaRef obj) noexcept;
        bool operator()(const IAppUpdater& updater) const noexcept override;

      private:
        LuaRef _object;
        entt::id_type _type;
    };

    class LuaApp final
    {
      public:
        static void bind(lua_State* L);
        static App& addUpdater(App& app, const LuaRef& updater);

      private:
        static bool removeUpdater(App& app, const LuaRef& updater);

        static bool removeComponent(App& app, const LuaRef& type);
        static bool hasComponent(const App& app, const LuaRef& type);
        static expected<void, std::string> addLuaComponent(App& app, const LuaRef& table);
        static LuaRef getLuaComponent(App& app, const LuaRef& type, lua_State* L);

        static LuaCoroutine startCoroutine(App& app, const LuaRef& func);
        static bool stopCoroutine(App& app, const LuaCoroutine& coroutine);

        static bool getDebug();

        static void setDebugFlag(App& app, uint32_t flag);
        static void setResetFlag(App& app, uint32_t flag);
    };

    class LuaAppDelegateImpl final
    {
      public:
        LuaAppDelegateImpl(App& app) noexcept;
        ~LuaAppDelegateImpl() noexcept;
        expected<int32_t, std::string> setup(const CmdArgs& args);
        expected<void, std::string> init();
        expected<void, std::string> earlyShutdown();
        expected<void, std::string> shutdown();
        expected<void, std::string> render();

      private:
        struct CliConfig final
        {
            std::filesystem::path mainPath;
            CommandLineFileImporterConfig assetImport;
            std::string luaDebugAddress = "127.0.0.1";
            uint16_t luaDebugPort = 0;
            bool luaDebugWait = false;
        };

        App& _app;
        std::string _luaDebugAddress;
        uint16_t _luaDebugPort = 0;
        bool _luaDebugWait = false;
        LuaStatePtr _lua;
        std::filesystem::path _mainLuaPath;

        struct DbgText final
        {
            glm::uvec2 pos;
            std::string message;
        };

        std::vector<DbgText> _dbgTexts;

        std::optional<std::filesystem::path> findMainLua(const std::filesystem::path& path);
        bool importAssets(const CommandLineFileImporterConfig& cfg);
        expected<int32_t, std::string> loadLua(const std::filesystem::path& mainPath);
        void unloadLua();

        void luaDebugScreenText(const glm::uvec2& pos, const std::string& msg);
    };

    class LuaAppComponent final : public ITypeAppComponent<LuaAppComponent>
    {
      public:
        LuaAppComponent(const LuaRef& table) noexcept;
        [[nodiscard]] LuaRef getReal() const;

        expected<void, std::string> init(App& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        expected<bgfx::ViewId, std::string> renderReset(bgfx::ViewId viewId) noexcept override;
        expected<void, std::string> update(float deltaTime) noexcept override;

      private:
        LuaRef _table;

        static const LuaTableDelegateDefinition _initDef;
        static const LuaTableDelegateDefinition _shutdownDef;
        static const LuaTableDelegateDefinition _renderResetDef;
        static const LuaTableDelegateDefinition _updateDef;
    };
} // namespace darmok