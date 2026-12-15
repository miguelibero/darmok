#include "lua/app.hpp"
#include "lua/debugger.hpp"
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
    static int luaPrint(lua_State* L) noexcept
    {
        std::vector<std::string> strArgs;
        auto const n = lua_gettop(L);
        for(int i = 1; i <= n; ++i)
        {
            size_t len = 0;
            const char* str = luaL_tolstring(L, i, &len);
            strArgs.emplace_back(str, len);
            lua_pop(L, 1);
        }
        StreamUtils::log(StringUtils::join(", ", strArgs) + "\n");
        return 0;
    }

#ifdef DARMOK_LUAU
    static int luauRequire(lua_State* L)
    {
        std::string name = luaL_checkstring(L, 1);

        lua_getfield(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
        lua_getfield(L, -1, name.c_str());
        if(!lua_isnil(L, -1))
        {
            return 1;
        }
        lua_pop(L, 1);

        std::string fileName = name;
        std::ranges::replace(fileName, '.', '/');
        lua_getglobal(L, "package");
        lua_getfield(L, -1, "path");
        std::string const paths = lua_isstring(L, -1) ? lua_tostring(L, -1) : "";
        lua_pop(L, 2);

        std::string tried;
        for(auto const& templ : StringUtils::split(';', paths))
        {
            std::string path = templ;
            if(auto const pos = path.find('?'); pos != std::string::npos)
            {
                path.replace(pos, 1, fileName);
            }
            if(!std::filesystem::is_regular_file(path))
            {
                tried += "\n\tno file '" + path + "'";
                continue;
            }
            if(luaL_loadfile(L, path.c_str()) != LUA_OK)
            {
                luaL_error(L, "error loading module '%s' from file '%s':\n\t%s", name.c_str(), path.c_str(), lua_tostring(L, -1));
            }
            lua_pushstring(L, name.c_str());
            lua_call(L, 1, 1);
            if(lua_isnil(L, -1))
            {
                lua_pop(L, 1);
                lua_pushboolean(L, 1);
            }
            lua_pushvalue(L, -1);
            lua_setfield(L, -3, name.c_str());
            return 1;
        }
        luaL_error(L, "module '%s' not found:%s", name.c_str(), tried.c_str());
        return 0;
    }

    static void addLuauPackage(lua_State* L)
    {
        luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
        lua_newtable(L);
        lua_pushvalue(L, -2);
        lua_setfield(L, -2, "loaded");
        lua_pushstring(L, "");
        lua_setfield(L, -2, "path");
        lua_pushstring(L, "");
        lua_setfield(L, -2, "cpath");
        lua_setglobal(L, "package");
        lua_pop(L, 1);
        lua_pushcfunction(L, luauRequire);
        lua_setglobal(L, "require");
    }
#endif

    static void addLuaPackagePath(lua_State* L, const std::string& path, bool binary = false) noexcept
    {
        StreamUtils::tryLog([&]
        {
            static const char sep = ';';
            std::string fpath{path};
            std::ranges::replace(fpath, ',', sep);
            const auto* key = binary ? "cpath" : "path";
            LuaRef package = luabridge::getGlobal(L, "package");
            std::string current;
            if(auto const val = LuaRef{package[key]}.cast<std::string>())
            {
                current = *val;
            }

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
            package[key] = current;
        });
    }

    static void addStaticLib(lua_State* L, const DataView& content, const char* name, bool createGlobal = false)
    {
        auto const view = content.stringView();
        if(luaL_loadbuffer(L, view.data(), view.size(), name) != LUA_OK)
        {
            std::string const err = lua_tostring(L, -1);
            lua_pop(L, 1);
            throw LuaError{err};
        }
        lua_pushstring(L, name);
        if(lua_pcall(L, 1, 1, 0) != LUA_OK)
        {
            std::string const err = lua_tostring(L, -1);
            lua_pop(L, 1);
            throw LuaError{err};
        }
        luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
        lua_pushvalue(L, -2);
        lua_setfield(L, -2, name);
        lua_pop(L, 1);
        if(createGlobal)
        {
            lua_setglobal(L, name);
        }
        else
        {
            lua_pop(L, 1);
        }
    }

    static void addConstructorAliases(lua_State* L)
    {
        std::vector<std::string> names;
        lua_pushglobaltable(L);
        lua_pushnil(L);
        while(lua_next(L, -2) != 0)
        {
            if(lua_type(L, -2) == LUA_TSTRING && lua_istable(L, -1) && lua_getmetatable(L, -1))
            {
                lua_pushstring(L, "__call");
                lua_rawget(L, -2);
                bool const hasCall = !lua_isnil(L, -1);
                lua_pop(L, 2);
                if(hasCall)
                {
                    lua_pushstring(L, "new");
                    lua_rawget(L, -2);
                    bool const hasNew = !lua_isnil(L, -1);
                    lua_pop(L, 1);
                    if(!hasNew)
                    {
                        names.emplace_back(lua_tostring(L, -2));
                    }
                }
            }
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
        for(auto const& name : names)
        {
            lua_getglobal(L, name.c_str());
            lua_pushstring(L, "new");
            lua_getglobal(L, name.c_str());
            lua_pushcclosure(L, [](lua_State* L) -> int
            {
                int const n = lua_gettop(L);
                lua_pushvalue(L, lua_upvalueindex(1));
                lua_insert(L, 1);
                lua_call(L, n, 1);
                return 1;
            }, 1);
            lua_rawset(L, -3);
            lua_pop(L, 1);
        }
    }

    LuaStatePtr createLuaState(App& app)
    {
        LuaStatePtr state{luaL_newstate()};
        if(!state)
        {
            throw LuaError{"could not create lua state"};
        }
        auto* L = state.get();

#ifdef DARMOK_LUAJIT
        lua_pushthread(L);
        lua_setfield(L, LUA_REGISTRYINDEX, "darmok_main_thread");
#endif
#if defined(DARMOK_LUAU) || defined(DARMOK_LUAJIT)
        luaL_openlibs(L);
#ifdef DARMOK_LUAU
        addLuauPackage(L);
#endif
#else
        luaL_requiref(L, LUA_GNAME, luaopen_base, 1);
        luaL_requiref(L, LUA_LOADLIBNAME, luaopen_package, 1);
        luaL_requiref(L, LUA_IOLIBNAME, luaopen_io, 1);
        luaL_requiref(L, LUA_TABLIBNAME, luaopen_table, 1);
        luaL_requiref(L, LUA_STRLIBNAME, luaopen_string, 1);
        luaL_requiref(L, LUA_COLIBNAME, luaopen_coroutine, 1);
        luaL_requiref(L, LUA_MATHLIBNAME, luaopen_math, 1);
        luaL_requiref(L, LUA_OSLIBNAME, luaopen_os, 1);
#ifndef _NDEBUG
        luaL_requiref(L, LUA_DBLIBNAME, luaopen_debug, 1);
#endif
#endif
        lua_settop(L, 0);

        luabridge::enableExceptions(L);

        LuaMath::bind(L);
        LuaShape::bind(L);
        LuaScene::bind(L);
        LuaApp::bind(L);

#ifdef DARMOK_RMLUI
        LuaRmluiRenderer::bind(L);
#ifdef RMLUI_DEBUGGER
        LuaRmluiDebuggerComponent::bind(L);
#endif
#endif

        addConstructorAliases(L);

        addStaticLib(L, DataView::fromStatic(lua_darmok_lib_table), "darmok/table");
        addStaticLib(L, DataView::fromStatic(lua_darmok_lib_string), "darmok/string");
        addStaticLib(L, DataView::fromStatic(lua_darmok_lib_middleclass), "darmok/middleclass", true);
        addStaticLib(L, DataView::fromStatic(lua_darmok_lib_class), "darmok/class");
        addStaticLib(L, DataView::fromStatic(lua_darmok_lib_base), "darmok/base");
        addStaticLib(L, DataView::fromStatic(lua_darmok_lib_bit), "darmok/bit", true);

        lua_pushcfunction(L, luaPrint);
        lua_setglobal(L, "print");
        luabridge::setGlobal(L, &app, "app");

#define XSTR(V) #V
#define STR(V) XSTR(V)
#ifdef DARMOK_LUA_PATH
        addLuaPackagePath(L, STR(DARMOK_LUA_PATH));
#endif

#ifdef DARMOK_LUA_CPATH
        addLuaPackagePath(L, STR(DARMOK_LUA_CPATH), true);
#endif

        return state;
    }

    LuaAppUpdater::LuaAppUpdater(const LuaRef& obj) noexcept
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

    LuaAppUpdaterFilter::LuaAppUpdaterFilter(LuaRef obj) noexcept
        : _object{std::move(obj)}, _type{entt::type_hash<LuaAppUpdater>::value()}
    {
    }

    bool LuaAppUpdaterFilter::operator()(const IAppUpdater& updater) const noexcept
    {
        return updater.getAppUpdaterType() == _type && static_cast<const LuaAppUpdater&>(updater).getDelegate() == _object;
    }

    App& LuaApp::addUpdater(App& app, const LuaRef& updater)
    {
        auto ptr = std::make_unique<LuaAppUpdater>(LuaUtils::mainRef(updater));
        if(ptr->getDelegate())
        {
            app.addUpdater(std::move(ptr));
        }
        return app;
    }

    bool LuaApp::removeUpdater(App& app, const LuaRef& updater)
    {
        return app.removeUpdaters(LuaAppUpdaterFilter(updater)) > 0;
    }

    LuaCoroutine LuaApp::startCoroutine(App& app, const LuaRef& func)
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

    bool LuaApp::removeComponent(App& app, const LuaRef& type)
    {
        if(auto typeId = LuaUtils::getTypeId(type))
        {
            return app.removeComponent(typeId.value());
        }
        return false;
    }

    bool LuaApp::hasComponent(const App& app, const LuaRef& type)
    {
        if(auto typeId = LuaUtils::getTypeId(type))
        {
            return app.hasComponent(typeId.value());
        }
        return false;
    }

    expected<void, std::string> LuaApp::addLuaComponent(App& app, const LuaRef& table)
    {
        return app.addComponent(std::make_unique<LuaAppComponent>(LuaUtils::mainRef(table)));
    }

    LuaRef LuaApp::getLuaComponent(App& app, const LuaRef& type, lua_State* L)
    {
        if(auto typeId = LuaUtils::getTypeId(type))
        {
            if(auto const comp = app.getComponent(*typeId))
            {
                auto const& luaComp = static_cast<LuaAppComponent&>(*comp);
                return luaComp.getReal();
            }
        }
        return LuaRef{L};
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

    void LuaApp::bind(lua_State* L)
    {
        LuaAssetContext::bind(L);
        LuaWindow::bind(L);
        LuaInput::bind(L);
        LuaAudioSystem::bind(L);
        LuaCoroutineRunner::bind(L);
        LuaRenderChain::bind(L);

        luabridge::getGlobalNamespace(L)
            .beginNamespace("DebugFlag")
            .addVariable("NONE", uint32_t{BGFX_DEBUG_NONE})
            .addVariable("WIREFRAME", uint32_t{BGFX_DEBUG_WIREFRAME})
            .addVariable("IFH", uint32_t{BGFX_DEBUG_IFH})
            .addVariable("STATS", uint32_t{BGFX_DEBUG_STATS})
            .addVariable("TEXT", uint32_t{BGFX_DEBUG_TEXT})
            .addVariable("PROFILER", uint32_t{BGFX_DEBUG_PROFILER})
            .endNamespace();

        luabridge::getGlobalNamespace(L)
            .beginNamespace("ResetFlag")
            .addVariable("NONE", uint32_t{BGFX_RESET_NONE})
            .addVariable("FULLSCREEN", uint32_t{BGFX_RESET_FULLSCREEN})
            .addVariable("VSYNC", uint32_t{BGFX_RESET_VSYNC})
            .addVariable("MAXANISOTROPY", uint32_t{BGFX_RESET_MAXANISOTROPY})
            .addVariable("CAPTURE", uint32_t{BGFX_RESET_CAPTURE})
            .addVariable("FLUSH_AFTER_RENDER", uint32_t{BGFX_RESET_FLUSH_AFTER_RENDER})
            .addVariable("FLIP_AFTER_RENDER", uint32_t{BGFX_RESET_FLIP_AFTER_RENDER})
            .addVariable("SRGB_BACKBUFFER", uint32_t{BGFX_RESET_SRGB_BACKBUFFER})
            .addVariable("HDR10", uint32_t{BGFX_RESET_HDR10})
            .addVariable("HIDPI", uint32_t{BGFX_RESET_HIDPI})
            .addVariable("DEPTH_CLAMP", uint32_t{BGFX_RESET_DEPTH_CLAMP})
            .addVariable("SUSPEND", uint32_t{BGFX_RESET_SUSPEND})
            .addVariable("TRANSPARENT_BACKBUFFER", uint32_t{BGFX_RESET_TRANSPARENT_BACKBUFFER})
            .endNamespace();

        LuaUtils::newEnum<bgfx::RendererType::Enum>(L, "RendererType");

        auto cls = luabridge::getGlobalNamespace(L).beginClass<App>("App", luaClassOptions);
        cls.addProperty("assets", [](App& app)
        {
            return &app.getAssets();
        });
        cls.addProperty("window", [](App& app)
        {
            return &app.getWindow();
        });
        cls.addProperty("input", [](App& app)
        {
            return &app.getInput();
        });
        cls.addProperty("audio", [](App& app)
        {
            return &app.getAudio();
        });
        cls.addProperty("debug", [](const App& /*app*/)
        {
            return LuaApp::getDebug();
        });
        cls.addProperty("paused", &App::isPaused, &App::setPaused);
        cls.addFunction("add_updater", [](App& app, const LuaRef& updater)
        {
            return &LuaApp::addUpdater(app, updater);
        });
        cls.addFunction("remove_updater", &LuaApp::removeUpdater);
        cls.addFunction("start_coroutine", &LuaApp::startCoroutine);
        cls.addFunction("stop_coroutine", &LuaApp::stopCoroutine);
        cls.addFunction("has_component", &LuaApp::hasComponent);
        cls.addFunction("remove_component", &LuaApp::removeComponent);
        cls.addFunction("add_lua_component", &LuaApp::addLuaComponent);
        cls.addFunction("get_lua_component", &LuaApp::getLuaComponent);
        cls.addFunction("get_debug_flag", &App::getDebugFlag);
        cls.addFunction("toggle_debug_flag", &App::toggleDebugFlag);
        cls.addFunction("set_debug_flag", &App::setDebugFlag, &LuaApp::setDebugFlag);
        cls.addFunction("get_reset_flag", &App::getResetFlag);
        cls.addFunction("toggle_reset_flag", &App::toggleResetFlag);
        cls.addFunction("set_reset_flag", &App::setResetFlag, &LuaApp::setResetFlag);
        cls.addProperty(
            "renderer_type", [](const App& /*app*/)
        {
            return bgfx::getRendererType();
        }, [](App& app, bgfx::RendererType::Enum renderer)
        {
            LuaUtils::unwrapExpected(app.setRendererType(renderer));
        });
        cls.addFunction("quit", &App::quit);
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

    LuaAppDelegateImpl::~LuaAppDelegateImpl() noexcept
    {
        luaDebuggerStop();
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
            cli.add_option("--lua-debug-port", cfg.luaDebugPort, "Listen for a debug adapter protocol client on this port.");
            cli.add_option("--lua-debug-address", cfg.luaDebugAddress, "Address to listen on for the debugger, use 0.0.0.0 to accept remote connections.")->capture_default_str();
            cli.add_flag("--lua-debug-wait", cfg.luaDebugWait, "Wait for the debugger to connect before running the main lua script.");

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
                _luaDebugAddress = cfg.luaDebugAddress;
                _luaDebugPort = cfg.luaDebugPort;
                _luaDebugWait = cfg.luaDebugWait;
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

            _lua = createLuaState(_app);
            auto* L = _lua.get();

            if(_luaDebugPort != 0)
            {
                luaDebuggerStart(L, _luaDebugAddress, _luaDebugPort, _luaDebugWait);
            }

            luabridge::getGlobalNamespace(L).addFunction("debug_screen_text", [this](const glm::uvec2& pos, const std::string& msg)
            {
                luaDebugScreenText(pos, msg);
            });

            if(!mainDir.empty())
            {
                addLuaPackagePath(L, mainDir);
            }

            auto const handler = LuaUtils::createErrorHandler(L);
            auto const top = lua_gettop(L);
            if(handler.isFunction())
            {
                handler.push(L);
            }
            else
            {
                lua_pushnil(L);
            }
            auto const handlerIndex = lua_gettop(L);
            if(luaL_loadfile(L, mainPath.string().c_str()) != LUA_OK || lua_pcall(L, 0, 1, handler.isFunction() ? handlerIndex : 0) != LUA_OK)
            {
                std::string const err = lua_tostring(L, -1) ? lua_tostring(L, -1) : "unknown error";
                lua_settop(L, top);
                return unexpected<std::string>{err};
            }
            int32_t resultCode = 0;
            if(lua_isnumber(L, -1))
            {
                resultCode = static_cast<int32_t>(lua_tointeger(L, -1));
            }
            lua_settop(L, top);
            return resultCode;
        });
    }

    void LuaAppDelegateImpl::unloadLua()
    {
        luaDebuggerDetach();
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
            auto* L = _lua.get();
            LuaRef const init = luabridge::getGlobal(L, "init");
            if(init.isFunction())
            {
                auto result = LuaUtils::callFunction<void>(init, "init");
                if(!result)
                {
                    return result;
                }
            }
            LuaApp::addUpdater(_app, luabridge::getGlobal(L, "update"));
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
        luaDebuggerPoll();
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
            LuaRef const shutdown = luabridge::getGlobal(_lua.get(), "shutdown");
            if(!shutdown.isFunction())
            {
                return {};
            }
            return LuaUtils::callFunction<void>(shutdown, "shutdown");
        });
    }

    expected<void, std::string> LuaAppDelegateImpl::shutdown()
    {
        unloadLua();
        return {};
    }

    LuaAppComponent::LuaAppComponent(const LuaRef& table) noexcept
        : _table{table}
    {
    }

    LuaRef LuaAppComponent::getReal() const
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
