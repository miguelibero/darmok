#include "lua/rmlui.hpp"
#include <darmok/stream.hpp>

#include "detail/rmlui.hpp"
#include "lua/glm.hpp"
#include "lua/scene.hpp"
#include "lua/utils.hpp"
#include "lua/viewport.hpp"

#include <darmok/rmlui.hpp>
#include <darmok/string.hpp>
#include <darmok/texture.hpp>
#include <darmok/viewport.hpp>
#include <utility>

#include <RmlUi/Config/Config.h>
#include <RmlUi/Core.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/DataVariable.h>
#include <RmlUi/Core/ScrollTypes.h>
#include <RmlUi/Core/Traits.h>
#include <RmlUi/Core/Types.h>
#include <cstddef>
#include <darmok/optional_ref.hpp>
#include <darmok/rmlui_fwd.hpp>
#include <entt/core/fwd.hpp>
#include <entt/core/type_info.hpp>
#include <functional>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_uint2.hpp>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace darmok
{
    namespace
    {
        expected<LuaRef, std::string> runScript(const LuaRef& env, std::string_view code, const std::string& chunkName)
        {
            auto* L = env.state();
            auto const base = lua_gettop(L);
            if(luaL_loadbuffer(L, code.data(), code.size(), chunkName.c_str()) != LUA_OK)
            {
                std::string err = lua_tostring(L, -1) ? lua_tostring(L, -1) : "unknown error";
                lua_settop(L, base);
                return unexpected<std::string>{err};
            }
            env.push(L);
            lua_setupvalue(L, -2, 1);
            auto const handler = LuaUtils::createErrorHandler(L);
            handler.push(L);
            lua_insert(L, base + 1);
            if(lua_pcall(L, 0, 1, base + 1) != LUA_OK)
            {
                std::string err = lua_tostring(L, -1) ? lua_tostring(L, -1) : "unknown error";
                lua_settop(L, base);
                return unexpected<std::string>{err};
            }
            auto result = LuaRef::fromStack(L);
            lua_settop(L, base);
            return result;
        }

        void checkScriptResult(const expected<LuaRef, std::string>& result, const std::string& desc)
        {
            if(!result)
            {
                throw LuaError{LuaUtils::prefixError(result.error(), desc)};
            }
        }
    } // namespace

    LuaRmluiCanvasDelegate::LuaRmluiCanvasDelegate(RmluiCanvas& canvas, LuaEntity& entity, lua_State* L) noexcept
        : _lua{L}, _env{L}, _canvas(canvas)
    {
        StreamUtils::tryLog([&]
        {
            auto globals = luabridge::getGlobal(L, "_G");
            _env = LuaUtils::mainRef(LuaRmluiUtils::createEnvironment(L, globals));
            _env["canvas"] = &canvas;
            _env["entity"] = entity;
        });
    }

    LuaRmluiCanvasDelegate::~LuaRmluiCanvasDelegate()
    {
        StreamUtils::tryLog([&]
        {
            if(!_env.isTable())
            {
                return;
            }
            LuaRef const shutdown = _env["shutdown"];
            if(shutdown.isFunction())
            {
                auto const result = LuaUtils::callFunction(shutdown, "running shutdown");
                if(!result)
                {
                    LuaUtils::logError("running shutdown", LuaError{result.error()});
                }
            }
        });
    }

    const LuaRef& LuaRmluiCanvasDelegate::getEnvironment() const noexcept
    {
        return _env;
    }

    void LuaRmluiCanvasDelegate::update(float deltaTime)
    {
        static const std::string updateFunc = "update";
        if(!_env.isTable())
        {
            return;
        }
        LuaRef const update = _env[updateFunc];
        if(update.isFunction())
        {
            auto const result = LuaUtils::callFunction(update, "running rmlui canvas update", deltaTime);
            if(LuaUtils::checkResult<bool>(result))
            {
                _env[updateFunc] = LuaRef{_lua};
            }
        }
    }

    void LuaRmluiCanvasDelegate::onRmluiCustomEvent(Rml::Event& ev, const std::string& value, Rml::Element& element) noexcept
    {
        StreamUtils::tryLog([&]
        {
            auto env = LuaRmluiUtils::createEnvironment(_env.state(), _env);
            env["event"] = &ev;
            env["element"] = &element;
            env["document"] = element.GetOwnerDocument();

            auto const result = runScript(env, value, value);
            auto const logDesc = "running rmlui event " + ev.GetType() + " on element " + element.GetAddress();
            checkScriptResult(result, logDesc);
        });
    }

    bool LuaRmluiCanvasDelegate::loadRmluiScript(Rml::ElementDocument& doc, std::string_view content, std::string_view sourcePath, int sourceLine) noexcept
    {
        StreamUtils::tryLog([&]
        {
            _env["document"] = &doc;

            std::string buffer = "--";
            buffer += sourcePath;
            auto logDesc = "running rmlui script " + std::string(sourcePath);
            if(sourceLine >= 0)
            {
                auto const sourceLineStr = std::to_string(sourceLine);
                buffer += ":" + sourceLineStr;
                logDesc += ":" + sourceLineStr;
            }

            buffer += "\n" + std::string(content);
            auto const result = runScript(_env, buffer, std::string{sourcePath});
            checkScriptResult(result, logDesc);
        });

        return true;
    }

    Camera* LuaRmluiCanvas::getCamera(const RmluiCanvas& canvas)
    {
        return canvas.getCamera().ptr();
    }

    void LuaRmluiCanvas::setCamera(RmluiCanvas& canvas, Camera* cam)
    {
        canvas.setCamera(cam);
    }

    Camera* LuaRmluiCanvas::getCurrentCamera(const RmluiCanvas& canvas)
    {
        return canvas.getCurrentCamera().ptr();
    }

    LuaRef LuaRmluiCanvas::getEnvironment(const RmluiCanvas& canvas, lua_State* L)
    {
        static const entt::id_type type = entt::type_hash<LuaRmluiCanvasDelegate>::value();
        if(auto const dlg = canvas.getDelegate())
        {
            if(dlg->getRmluiCanvasDelegateType() == type)
            {
                return static_cast<LuaRmluiCanvasDelegate&>(*dlg).getEnvironment();
            }
        }
        return LuaRef{L};
    }

    std::optional<glm::uvec2> LuaRmluiCanvas::getSize(const RmluiCanvas& canvas)
    {
        return canvas.getSize();
    }

    void LuaRmluiCanvas::setSize(RmluiCanvas& canvas, std::optional<LuaTableArg<glm::uvec2>> size)
    {
        if(size)
        {
            canvas.setSize(glm::uvec2{size->value});
        }
        else
        {
            canvas.setSize(std::nullopt);
        }
    }

    void LuaRmluiCanvas::setOffset(RmluiCanvas& canvas, const LuaTableArg<glm::vec3>& offset)
    {
        canvas.setOffset(offset);
    }

    void LuaRmluiCanvas::setMousePosition(RmluiCanvas& canvas, const LuaTableArg<glm::vec2>& position)
    {
        canvas.setMousePosition(position);
    }

    void LuaRmluiCanvas::setViewportMousePosition(RmluiCanvas& canvas, const LuaTableArg<glm::vec2>& position)
    {
        canvas.setViewportMousePosition(position);
    }

    RmluiCanvas* LuaRmluiCanvas::applyViewportMousePositionDelta(RmluiCanvas& canvas, const LuaTableArg<glm::vec2>& delta)
    {
        return &canvas.applyViewportMousePositionDelta(delta);
    }

    bool LuaRmluiCanvas::update(RmluiCanvas& canvas)
    {
        return canvas.getContext().Update();
    }

    Rml::ElementDocument* LuaRmluiCanvas::loadDocument(RmluiCanvas& canvas, const std::string& name)
    {
        return canvas.getContext().LoadDocument(name);
    }

    Rml::ElementDocument* LuaRmluiCanvas::getDocument(RmluiCanvas& canvas, const std::string& name)
    {
        return canvas.getContext().GetDocument(name);
    }

    RmluiCanvas* LuaRmluiCanvas::unloadAllDocuments(RmluiCanvas& canvas)
    {
        canvas.getContext().UnloadAllDocuments();
        return &canvas;
    }

    size_t LuaRmluiCanvas::getNumDocuments(const RmluiCanvas& canvas)
    {
        return canvas.getContext().GetNumDocuments();
    }

    RmluiCanvas* LuaRmluiCanvas::unloadDocument(RmluiCanvas& canvas, Rml::ElementDocument* doc)
    {
        if(doc != nullptr)
        {
            canvas.getContext().UnloadDocument(doc);
        }
        return &canvas;
    }

    void LuaRmluiCanvas::configureCanvas(RmluiCanvas& canvas, LuaEntity& entity, lua_State* L)
    {
        canvas.setDelegate(std::make_unique<LuaRmluiCanvasDelegate>(canvas, entity, L));
    }

    RmluiCanvas* LuaRmluiCanvas::addEntityComponent1(LuaEntity& entity, const std::string& name, lua_State* L)
    {
        auto& canvas = entity.addComponent<RmluiCanvas>(name);
        configureCanvas(canvas, entity, L);
        return &canvas;
    }

    RmluiCanvas* LuaRmluiCanvas::addEntityComponent2(LuaEntity& entity, const std::string& name, const LuaTableArg<glm::uvec2>& size, lua_State* L)
    {
        auto& canvas = entity.addComponent<RmluiCanvas>(name, size);
        configureCanvas(canvas, entity, L);
        return &canvas;
    }

    RmluiCanvas* LuaRmluiCanvas::getEntityComponent(LuaEntity& entity)
    {
        return entity.getComponent<RmluiCanvas>().ptr();
    }

    std::optional<LuaEntity> LuaRmluiCanvas::getEntity(const RmluiCanvas& canvas, const std::shared_ptr<Scene>& scene)
    {
        return LuaScene::getEntity(scene, canvas);
    }

    Rml::DataModelConstructor LuaRmluiCanvas::recreateDataModel(RmluiCanvas& canvas, const std::string& name, const LuaRef& table)
    {
        removeDataModel(canvas, name);
        return createDataModel(canvas, name, table);
    }

    Rml::DataModelConstructor LuaRmluiCanvas::createDataModel(RmluiCanvas& canvas, const std::string& name, const LuaRef& table)
    {
        if(!table.isTable())
        {
            throw LuaError{"data model needs a table"};
        }
        auto* L = table.state();

        auto construct = canvas.createDataModel(name);
        auto scalarDefPtr = Rml::MakeUnique<LuaRmluiVariableDefinition>(table, Rml::DataVariableType::Scalar);
        auto structDefPtr = Rml::MakeUnique<LuaRmluiVariableDefinition>(table, Rml::DataVariableType::Struct);
        auto arrayDefPtr = Rml::MakeUnique<LuaRmluiVariableDefinition>(table, Rml::DataVariableType::Array);
        auto* scalarDef = scalarDefPtr.get();
        auto* structDef = structDefPtr.get();
        auto* arrayDef = arrayDefPtr.get();
        auto* typeReg = construct.GetDataTypeRegister();
        typeReg->RegisterDefinition(Rml::FamilyId(1), std::move(scalarDefPtr));
        typeReg->RegisterDefinition(Rml::FamilyId(2), std::move(structDefPtr));
        typeReg->RegisterDefinition(Rml::FamilyId(3), std::move(arrayDefPtr));

        for(auto const& [key, val] : luabridge::pairs(table))
        {
            auto strkey = LuaRmluiUtils::keyToString(key);
            if(val.isFunction())
            {
                LuaRef const func = LuaUtils::mainRef(val);

                construct.BindEventCallback(strkey, [func](Rml::DataModelHandle handle, Rml::Event& ev, const Rml::VariantList& variants)
                {
                    StreamUtils::tryLog([&]
                    {
                        auto* L = func.state();
                        std::vector<LuaRef> args{
                            LuaRef{L, handle},
                            LuaRef{L, &ev},
                        };
                        LuaRmluiUtils::getVariantList(L, args, variants);
                        LuaRmluiUtils::callFunction(func, args);
                    });
                });
            }
            else
            {
                auto* def = scalarDef;
                if(val.isTable())
                {
                    def = LuaUtils::isArray(val) ? arrayDef : structDef;
                }
                auto* ptr = def->getKeyPointer({strkey});
                construct.BindCustomDataVariable(strkey, Rml::DataVariable(def, ptr));
            }
        }

        LuaRef tab = table;
        tab["handle"] = construct.GetModelHandle();
        return construct;
    }

    Rml::DataModelConstructor LuaRmluiCanvas::getDataModel(RmluiCanvas& canvas, const std::string& name)
    {
        return canvas.getDataModel(name);
    }

    bool LuaRmluiCanvas::removeDataModel(RmluiCanvas& canvas, const std::string& name)
    {
        return canvas.removeDataModel(name);
    }

    RmluiCanvas* LuaRmluiCanvas::addEventListener(RmluiCanvas& canvas, const std::string& ev, const LuaRef& obj)
    {
        canvas.getContext().AddEventListener(ev, new LuaRmluiEventListener(obj));
        return &canvas;
    }

    bool LuaRmluiCanvas::removeEventListener(RmluiCanvas& /*canvas*/, const std::string& /*ev*/, const LuaRef& /*obj*/)
    {
        // TODO: find a way of doing this
        return false;
    }

    void LuaRmluiCanvas::bind(lua_State* L)
    {
        LuaRmluiUtils::newEnum<RmluiCanvasMousePositionMode>(L, "RmluiCanvasMousePositionMode", {
                                                                                                    {"Absolute", RmluiCanvasMousePositionMode::Absolute},
                                                                                                    {"Relative", RmluiCanvasMousePositionMode::Relative},
                                                                                                    {"Disabled", RmluiCanvasMousePositionMode::Disabled},
                                                                                                });

        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<Rml::DataModelHandle>("RmluiDataModelHandle", luaClassOptions);
            cls.addFunction("is_dirty", &Rml::DataModelHandle::IsVariableDirty);
            cls.addFunction("set_dirty", &Rml::DataModelHandle::DirtyVariable, &Rml::DataModelHandle::DirtyAllVariables);
        }

        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<Rml::DataModelConstructor>("RmluiDataModelConstructor", luaClassOptions);
            luaAdd(cls, "register_transform", [](Rml::DataModelConstructor& constructor, const std::string& name, const LuaRef& func)
            {
                LuaRef const mainFunc = LuaUtils::mainRef(func);
                constructor.RegisterTransformFunc(name, [mainFunc](const Rml::VariantList& variants)
                {
                    Rml::Variant r;
                    StreamUtils::tryLog([&]
                    {
                        std::vector<LuaRef> args;
                        LuaRmluiUtils::getVariantList(mainFunc.state(), args, variants);
                        auto const obj = LuaRmluiUtils::callFunction(mainFunc, args);
                        LuaRmluiUtils::setVariant(r, obj);
                    });
                    return r;
                });
                return constructor;
            });
        }

        auto cls = luabridge::getGlobalNamespace(L).beginClass<RmluiCanvas>("RmluiCanvas", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<RmluiCanvas>::value();
        });
        cls.addProperty("type_id", [](const RmluiCanvas& /*canvas*/)
        {
            return entt::type_hash<RmluiCanvas>::value();
        });
        luaAdd(cls, "add_entity_component", &LuaRmluiCanvas::addEntityComponent1, &LuaRmluiCanvas::addEntityComponent2);
        luaAdd(cls, "get_entity_component", &LuaRmluiCanvas::getEntityComponent);
        luaAdd(cls, "get_entity", &LuaRmluiCanvas::getEntity);
        cls.addProperty("name", &RmluiCanvas::getName);
        cls.addProperty("environment", &LuaRmluiCanvas::getEnvironment);
        cls.addProperty("camera", &LuaRmluiCanvas::getCamera, &LuaRmluiCanvas::setCamera);
        cls.addProperty("current_camera", &LuaRmluiCanvas::getCurrentCamera);
        cls.addProperty("size", &LuaRmluiCanvas::getSize, &LuaRmluiCanvas::setSize);
        cls.addProperty("visible", &RmluiCanvas::isVisible, [](RmluiCanvas& canvas, bool visible)
        {
            canvas.setVisible(visible);
        });
        cls.addProperty("current_size", &RmluiCanvas::getCurrentSize);
        cls.addProperty("offset", &RmluiCanvas::getOffset, &LuaRmluiCanvas::setOffset);
        cls.addProperty("input_enabled", &RmluiCanvas::isInputEnabled, [](RmluiCanvas& canvas, bool enabled)
        {
            canvas.setInputEnabled(enabled);
        });
        cls.addProperty("default_texture_flags", &RmluiCanvas::getDefaultTextureFlags, [](RmluiCanvas& canvas, uint64_t flags)
        {
            canvas.setDefaultTextureFlags(flags);
        });
        cls.addFunction("get_texture_flags", &RmluiCanvas::getTextureFlags);
        luaAdd(cls, "set_texture_flags", [](RmluiCanvas& canvas, const std::string& source, uint64_t flags)
        {
            return &canvas.setTextureFlags(source, flags);
        });
        cls.addProperty("mouse_position", &RmluiCanvas::getMousePosition, &LuaRmluiCanvas::setMousePosition);
        cls.addProperty("mouse_position_mode", &RmluiCanvas::getMousePositionMode, [](RmluiCanvas& canvas, RmluiCanvasMousePositionMode mode)
        {
            canvas.setMousePositionMode(mode);
        });
        cls.addProperty("viewport_mouse_position", &RmluiCanvas::getViewportMousePosition, &LuaRmluiCanvas::setViewportMousePosition);
        luaAdd(cls, "apply_viewport_mouse_position_delta", &LuaRmluiCanvas::applyViewportMousePositionDelta);
        cls.addFunction("set_scroll_behavior", &RmluiCanvas::setScrollBehavior);
        luaAdd(cls, "update", &LuaRmluiCanvas::update);
        luaAdd(cls, "load_document", &LuaRmluiCanvas::loadDocument);
        luaAdd(cls, "get_document", &LuaRmluiCanvas::getDocument);
        luaAdd(cls, "unload_all_documents", &LuaRmluiCanvas::unloadAllDocuments);
        luaAdd(cls, "unload_document", &LuaRmluiCanvas::unloadDocument);
        cls.addProperty("num_documents", &LuaRmluiCanvas::getNumDocuments);
        luaAdd(cls, "create_data_model", &LuaRmluiCanvas::createDataModel);
        luaAdd(cls, "recreate_data_model", &LuaRmluiCanvas::recreateDataModel);
        luaAdd(cls, "get_data_model", &LuaRmluiCanvas::getDataModel);
        luaAdd(cls, "remove_data_model", &LuaRmluiCanvas::removeDataModel);
        luaAdd(cls, "add_event_listener", &LuaRmluiCanvas::addEventListener);
        luaAdd(cls, "remove_event_listener", &LuaRmluiCanvas::removeEventListener);
    }
} // namespace darmok
