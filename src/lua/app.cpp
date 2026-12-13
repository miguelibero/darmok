#include "lua/app.hpp"
#include <darmok/app.hpp>
#include <darmok/asset.hpp>
#include <darmok/audio.hpp>
#include <darmok/data.hpp>
#include <darmok/lua.hpp>
#include <darmok/scene.hpp>
#include <darmok/stream.hpp>
#include <darmok/string.hpp>
#include <darmok/window.hpp>
#include <ranges>

#include "lua/asset.hpp"
#include "lua/audio.hpp"
#include "lua/input.hpp"
#include "lua/math.hpp"
#include "lua/render_chain.hpp"
#include "lua/scene.hpp"
#include "lua/shape.hpp"
#include "lua/skeleton.hpp"
#include "lua/texture.hpp"
#include "lua/window.hpp"

#include <cstdint>

#include "generated/lua/base.h"
#include "generated/lua/bit.h"
#include "generated/lua/class.h"
#include "generated/lua/middleclass.h"
#include "generated/lua/string.h"
#include "generated/lua/table.h"

#ifdef DARMOK_RMLUI
#include "lua/rmlui.hpp"
#include <darmok/rmlui.hpp>
#ifdef _DEBUG
#define RMLUI_DEBUGGER
#include "lua/rmlui_debug.hpp"
#endif
#endif

#include "lua/coroutine.hpp"
#include "lua/glm.hpp"
#include "lua/utils.hpp"
#include <CLI/CLI.hpp>
#include <algorithm>
#include <bgfx/bgfx.h>
#include <bgfx/defines.h>
#include <bx/platform.h>
#include <darmok/asset_core.hpp>
#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/task.hpp>
#include <entt/core/type_info.hpp>
#include <filesystem>
#include <functional>
#include <glm/ext/vector_uint2.hpp>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace darmok
{
    static void luaPrint(sol::variadic_args args) noexcept
    {
        auto const strArgs = args | std::views::transform([](const auto& arg)
        {
            return arg.template as<std::string>();
        }) | std::ranges::to<std::vector<std::string>>();
        StreamUtils::log(StringUtils::join(", ", strArgs) + "\n");
    }

    static void addLuaPackagePath(sol::state_view lua, const std::string& path, bool binary = false) noexcept
    {
        StreamUtils::tryLog([&]
        {
            static const char sep = ';';
            std::string fpath{path};
            std::ranges::replace(fpath, ',', sep);
            const auto* key = binary ? "cpath" : "path";
            std::string current = lua["package"][key];

            for(auto const& sub : StringUtils::split(sep, fpath))
            {
                std::filesystem::path spath(sub);
                if(!StringUtils::contains(spath.filename().string(), '?') && spath.extension().empty())
                {
                    if(binary)
                    {
#if BX_PLATFORM_WINDOWS
                        spath /= "?.dll";
#else
                        spath /= "?.so";
#endif
                    }
                    else
                    {
                        spath /= "?.lua";
                    }
                }
                current += (!current.empty() ? ";" : "") + std::filesystem::absolute(spath).string();
            }
            lua["package"][key] = current;
        });
    }

    sol::state createLuaState(App& app)
    {
        sol::state lua;

        lua.open_libraries(
            sol::lib::base, sol::lib::package, sol::lib::io,
            sol::lib::table, sol::lib::string, sol::lib::coroutine,
            sol::lib::math, sol::lib::os

#ifdef DARMOK_LUAJIT
            ,
            sol::lib::ffi, sol::lib::jit, sol::lib::bit32
#endif
#ifndef _NDEBUG
            ,
            sol::lib::debug
#endif
        );

        auto const addStaticLib = [&lua](auto& lib, const std::string& name, bool create_global = false)
        {
            auto const content = DataView::fromStatic(lib).stringView();
            lua.require_script(name, content, create_global);
        };

        LuaMath::bind(lua);
        LuaShape::bind(lua);
        LuaScene::bind(lua);
        LuaApp::bind(lua);

#ifdef DARMOK_RMLUI
        LuaRmluiRenderer::bind(lua);
#ifdef RMLUI_DEBUGGER
        LuaRmluiDebuggerComponent::bind(lua);
#endif
#endif

        addStaticLib(lua_darmok_lib_table, "darmok/table");
        addStaticLib(lua_darmok_lib_string, "darmok/string");
        addStaticLib(lua_darmok_lib_middleclass, "darmok/middleclass", true);
        addStaticLib(lua_darmok_lib_class, "darmok/class");
        addStaticLib(lua_darmok_lib_base, "darmok/base");
        addStaticLib(lua_darmok_lib_bit, "darmok/bit", true);

        lua.set_function("print", luaPrint);
        lua["app"] = std::ref(app);

#define XSTR(V) #V
#define STR(V) XSTR(V)
#ifdef LUA_PATH
        addLuaPackagePath(lua, STR(LUA_PATH));
#endif

#ifdef LUA_CPATH
        addLuaPackagePath(lua, STR(LUA_CPATH), true);
#endif

        return lua;
    }

    LuaAppUpdater::LuaAppUpdater(const sol::object& obj) noexcept
        : _delegate{obj, "update"}
    {
    }

    expected<void, std::string> LuaAppUpdater::update(float deltaTime) noexcept
    {
        return _delegate.tryRun(deltaTime);
    }

    const LuaDelegate& LuaAppUpdater::getDelegate() const
    {
        return _delegate;
    }

    LuaAppUpdaterFilter::LuaAppUpdaterFilter(sol::object obj) noexcept
        : _object{std::move(obj)}, _type{entt::type_hash<LuaAppUpdater>::value()}
    {
    }

    bool LuaAppUpdaterFilter::operator()(const IAppUpdater& updater) const noexcept
    {
        return updater.getAppUpdaterType() == _type && static_cast<const LuaAppUpdater&>(updater).getDelegate() == _object;
    }

    App& LuaApp::addUpdater(App& app, const sol::object& updater)
    {
        auto ptr = std::make_unique<LuaAppUpdater>(updater);
        if(ptr->getDelegate())
        {
            app.addUpdater(std::move(ptr));
        }
        return app;
    }

    bool LuaApp::removeUpdater(App& app, const sol::object& updater)
    {
        return app.removeUpdaters(LuaAppUpdaterFilter(updater)) > 0;
    }

    LuaCoroutine LuaApp::startCoroutine(App& app, const sol::function& func)
    {
        auto const runner = LuaUtils::unwrapExpected(app.getOrAddComponent<LuaCoroutineRunner>());
        return runner.get().startCoroutine(func);
    }

    bool LuaApp::stopCoroutine(App& app, const LuaCoroutine& coroutine)
    {
        if(auto const runner = app.getComponent<LuaCoroutineRunner>())
        {
            return runner->stopCoroutine(coroutine);
        }
        return false;
    }

    bool LuaApp::removeComponent(App& app, const sol::object& type)
    {
        if(auto typeId = LuaUtils::getTypeId(type))
        {
            return app.removeComponent(typeId.value());
        }
        return false;
    }

    bool LuaApp::hasComponent(const App& app, const sol::object& type)
    {
        if(auto typeId = LuaUtils::getTypeId(type))
        {
            return app.hasComponent(typeId.value());
        }
        return false;
    }

    void LuaApp::addLuaComponent(App& app, const sol::table& table)
    {
        LuaUtils::unwrapExpected(app.addComponent(std::make_unique<LuaAppComponent>(table)));
    }

    sol::object LuaApp::getLuaComponent(App& app, const sol::object& type)
    {
        if(auto typeId = LuaUtils::getTypeId(type))
        {
            if(auto const comp = app.getComponent(*typeId))
            {
                auto const& luaComp = static_cast<LuaAppComponent&>(*comp);
                return luaComp.getReal();
            }
        }
        return sol::nil;
    }

    bool LuaApp::getDebug()
    {
#if _DEBUG
        return true;
#else
        return false;
#endif
    }

    void LuaApp::setDebugFlag(App& app, uint32_t flag)
    {
        app.setDebugFlag(flag);
    }

    void LuaApp::setResetFlag(App& app, uint32_t flag)
    {
        app.setResetFlag(flag);
    }

    void LuaApp::bind(sol::state_view& lua)
    {
        LuaAssetContext::bind(lua);
        LuaWindow::bind(lua);
        LuaInput::bind(lua);
        LuaAudioSystem::bind(lua);
        LuaCoroutineRunner::bind(lua);
        LuaRenderChain::bind(lua);

        lua.create_named_table("DebugFlag",
                               "NONE", BGFX_DEBUG_NONE,
                               "WIREFRAME", BGFX_DEBUG_WIREFRAME,
                               "IFH", BGFX_DEBUG_IFH,
                               "STATS", BGFX_DEBUG_STATS,
                               "TEXT", BGFX_DEBUG_TEXT,
                               "PROFILER", BGFX_DEBUG_PROFILER);

        lua.create_named_table("ResetFlag",
                               "NONE", BGFX_RESET_NONE,
                               "FULLSCREEN", BGFX_RESET_FULLSCREEN,
                               "VSYNC", BGFX_RESET_VSYNC,
                               "MAXANISOTROPY", BGFX_RESET_MAXANISOTROPY,
                               "CAPTURE", BGFX_RESET_CAPTURE,
                               "FLUSH_AFTER_RENDER", BGFX_RESET_FLUSH_AFTER_RENDER,
                               "FLIP_AFTER_RENDER", BGFX_RESET_FLIP_AFTER_RENDER,
                               "SRGB_BACKBUFFER", BGFX_RESET_SRGB_BACKBUFFER,
                               "HDR10", BGFX_RESET_HDR10,
                               "HIDPI", BGFX_RESET_HIDPI,
                               "DEPTH_CLAMP", BGFX_RESET_DEPTH_CLAMP,
                               "SUSPEND", BGFX_RESET_SUSPEND,
                               "TRANSPARENT_BACKBUFFER", BGFX_RESET_TRANSPARENT_BACKBUFFER);

        LuaUtils::newEnum<bgfx::RendererType::Enum>(lua, "RendererType");

        lua.new_usertype<App>("App", sol::no_constructor,
                              "assets", sol::property(sol::resolve<AssetContext&()>(&App::getAssets)),
                              "window", sol::property(sol::resolve<Window&()>(&App::getWindow)),
                              "input", sol::property(sol::resolve<Input&()>(&App::getInput)),
                              "audio", sol::property(sol::resolve<AudioSystem&()>(&App::getAudio)),
                              "debug", sol::property(&LuaApp::getDebug),
                              "paused", sol::property(&App::isPaused, &App::setPaused),
                              "add_updater", &LuaApp::addUpdater,
                              "remove_updater", &LuaApp::removeUpdater,
                              "start_coroutine", &LuaApp::startCoroutine,
                              "stop_coroutine", &LuaApp::stopCoroutine,
                              "has_component", &LuaApp::hasComponent,
                              "remove_component", &LuaApp::removeComponent,
                              "add_lua_component", &LuaApp::addLuaComponent,
                              "get_lua_component", &LuaApp::getLuaComponent,
                              "get_debug_flag", &App::getDebugFlag,
                              "toggle_debug_flag", &App::toggleDebugFlag,
                              "set_debug_flag", sol::overload(&App::setDebugFlag, &LuaApp::setDebugFlag),
                              "get_reset_flag", &App::getResetFlag,
                              "toggle_reset_flag", &App::toggleResetFlag,
                              "set_reset_flag", sol::overload(&App::setResetFlag, &LuaApp::setResetFlag),
                              "renderer_type", sol::property([](App& app, bgfx::RendererType::Enum renderer)
        {
            LuaUtils::unwrapExpected(app.setRendererType(renderer));
        }),
                              "quit", &App::quit);
    }

    LuaError::LuaError(std::string_view msg, const sol::error& error)
        : _msg{msg}, error{error}
    {
        LuaUtils::logError(msg, error);
    }

    const char* LuaError::what() const noexcept
    {
        return _msg.c_str();
    }

    LuaAppDelegate::LuaAppDelegate(App& app) noexcept
        : _impl{std::make_unique<LuaAppDelegateImpl>(app)}
    {
    }

    LuaAppDelegate::~LuaAppDelegate() noexcept = default;

    expected<int32_t, std::string> LuaAppDelegate::setup(const CmdArgs& args) noexcept
    {
        return _impl->setup(args);
    }

    expected<void, std::string> LuaAppDelegate::init() noexcept
    {
        return _impl->init();
    }

    expected<void, std::string> LuaAppDelegate::earlyShutdown() noexcept
    {
        return _impl->earlyShutdown();
    }

    expected<void, std::string> LuaAppDelegate::shutdown() noexcept
    {
        return _impl->shutdown();
    }

    expected<void, std::string> LuaAppDelegate::render() const noexcept
    {
        return _impl->render();
    }

    LuaAppDelegateImpl::LuaAppDelegateImpl(App& app) noexcept
        : _app{app}
    {
    }

    void LuaAppDelegateImpl::luaDebugScreenText(const glm::uvec2& pos, const std::string& msg)
    {
        _dbgTexts.emplace_back(pos, msg);
    }

    expected<int32_t, std::string> LuaAppDelegateImpl::setup(const CmdArgs& args)
    {
        return catchExceptions([&] -> expected<int32_t, std::string>
        {
            CLI::App cli{"darmok lua"};

            CliConfig cfg;
            cli.set_version_flag("-v,--version", "VERSION " DARMOK_VERSION);
            cli.add_option("-m,--main-lua", cfg.mainPath, "Path to the main lua file (dir will be taken as package path).");
            auto* importGroup = cli.add_option_group("Asset Importer");
            BaseCommandLineFileImporter::setup(*importGroup, cfg.assetImport);

            try
            {
                cli.parse(args.size(), args.data());
                cfg.assetImport.fix(cli);
                if(!importAssets(cfg.assetImport))
                {
                    return -3;
                }
                auto mainPath = findMainLua(cfg.mainPath);
                if(!mainPath)
                {
                    return -2;
                }
                _mainLuaPath = mainPath.value();
                auto result = loadLua(_mainLuaPath);
                if(!result)
                {
                    unloadLua();
                }
                return result;
            }
            catch(const CLI::ParseError& ex)
            {
                return cli.exit(ex);
            }
        });
    }

    expected<int32_t, std::string> LuaAppDelegateImpl::loadLua(const std::filesystem::path& mainPath)
    {
        return catchExceptions([&] -> expected<int32_t, std::string>
        {
            auto const mainDir = mainPath.parent_path().string();

            _lua = std::make_unique<sol::state>(createLuaState(_app));
            auto& lua = *_lua;

            lua.set_function("debug_screen_text", [this](const LuaTableArg<glm::uvec2>& pos, const std::string& msg)
            {
                luaDebugScreenText(pos, msg);
            });

            if(!mainDir.empty())
            {
                addLuaPackagePath(lua, mainDir);
            }

            auto const result = lua.safe_script_file(mainPath.string(), sol::script_pass_on_error);
            if(!result.valid())
            {
                sol::error const err = result;
                return unexpected<std::string>{err.what()};
            }
            sol::object const obj = result;
            if(obj.is<int32_t>())
            {
                return obj.as<int32_t>();
            }
            return 0;
        });
    }

    void LuaAppDelegateImpl::unloadLua()
    {
        _lua.reset();
    }

    std::optional<std::filesystem::path> LuaAppDelegateImpl::findMainLua(const std::filesystem::path& mainPath)
    {
        static const std::vector<std::filesystem::path> possiblePaths = {
            "main.lua",
            "lua/main.lua",
            "assets/main.lua",
        };

        if(!mainPath.empty())
        {
            if(std::filesystem::is_directory(mainPath))
            {
                for(std::filesystem::path path : possiblePaths)
                {
                    path = mainPath / path;
                    if(std::filesystem::exists(path))
                    {
                        return path;
                    }
                }
            }
            if(std::filesystem::exists(mainPath))
            {
                return mainPath;
            }
            throw CLI::ValidationError("could not find specified main lua script");
        }
        for(const auto& path : possiblePaths)
        {
            if(std::filesystem::exists(path))
            {
                return path;
            }
        }
        throw CLI::ValidationError("could not find main lua script");
        return std::nullopt;
    }

    expected<void, std::string> LuaAppDelegateImpl::init()
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(_lua == nullptr)
            {
                auto result = loadLua(_mainLuaPath);
                if(!result)
                {
                    return unexpected<std::string>{result.error()};
                }
            }
            auto& lua = *_lua;
            if(sol::protected_function const init = lua["init"])
            {
                auto result = LuaUtils::wrapResult<void>(init());
                if(!result)
                {
                    return result;
                }
            }
            LuaApp::addUpdater(_app, lua["update"]);
            return {};
        });
    }

    bool LuaAppDelegateImpl::importAssets(const CommandLineFileImporterConfig& cfg)
    {
        if(cfg.dry)
        {
            return false;
        }
        if(cfg.inputPath.empty())
        {
            // nothing to import
            return true;
        }

        DarmokAssetFileImporter const importer{cfg};
        auto outcome = blockOn(importer.run(std::stop_token{}, std::cout));
        if(!outcome || !*outcome)
        {
            return false;
        }

        if(std::filesystem::is_directory(cfg.outputPath))
        {
            _app.addAssetsRootPath(cfg.outputPath);
        }
        return true;
    }

    expected<void, std::string> LuaAppDelegateImpl::render()
    {
        for(auto const& text : _dbgTexts)
        {
            bgfx::dbgTextPrintf(text.pos.x, text.pos.y, 0x0f, text.message.c_str());
        }
        _dbgTexts.clear();
        return {};
    }

    expected<void, std::string> LuaAppDelegateImpl::earlyShutdown()
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(!_lua)
            {
                return unexpected<std::string>{"lua not loaded"};
            }
            sol::protected_function const shutdown = (*_lua)["shutdown"];
            if(!shutdown)
            {
                return {};
            }
            return LuaUtils::wrapResult<void>(shutdown());
        });
    }

    expected<void, std::string> LuaAppDelegateImpl::shutdown()
    {
        unloadLua();
        return {};
    }

    LuaAppComponent::LuaAppComponent(const sol::table& table) noexcept
        : _table{table}
    {
    }

    sol::object LuaAppComponent::getReal() const
    {
        return _table;
    }

    const LuaTableDelegateDefinition LuaAppComponent::_initDef{"init"};
    const LuaTableDelegateDefinition LuaAppComponent::_shutdownDef{"shutdown"};
    const LuaTableDelegateDefinition LuaAppComponent::_renderResetDef{"render_reset"};
    const LuaTableDelegateDefinition LuaAppComponent::_updateDef{"update"};

    expected<void, std::string> LuaAppComponent::init(App& app) noexcept
    {
        return _initDef.tryRun(_table, app);
    }

    expected<void, std::string> LuaAppComponent::shutdown() noexcept
    {
        return _shutdownDef.tryRun(_table);
    }

    expected<bgfx::ViewId, std::string> LuaAppComponent::renderReset(bgfx::ViewId viewId) noexcept
    {
        if(!_renderResetDef.valid(_table))
        {
            return viewId;
        }
        return _renderResetDef.tryGet<bgfx::ViewId>(_table, viewId);
    }

    expected<void, std::string> LuaAppComponent::update(float deltaTime) noexcept
    {
        return _updateDef.tryRun(_table, deltaTime);
    }
} // namespace darmok
