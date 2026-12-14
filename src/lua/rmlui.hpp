#pragma once

#include "lua/glm.hpp"
#include "lua/lua.hpp"
#include "lua/utils.hpp"
#include "lua/viewport.hpp"

#include <darmok/camera.hpp>
#include <darmok/glm.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/render_scene.hpp>
#include <darmok/rmlui.hpp>

#include <RmlUi/Core/DataVariable.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/EventListener.h>
#include <RmlUi/Core/EventListenerInstancer.h>
#include <RmlUi/Core/ScrollTypes.h>
#include <RmlUi/Core/StyleTypes.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/ID.h>
#include <RmlUi/Core/Input.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <darmok/rmlui_fwd.hpp>

#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace Rml
{
    class Variant;
    class ElementDocument;
    class DataModelHandle;
    class DataModelConstructor;
} // namespace Rml

namespace darmok
{
    struct LuaRmluiUtils final
    {
        static bool setVariant(Rml::Variant& variant, const LuaRef& obj);
        // converts the variant to a lua value, unsupported types become nil
        static LuaRef getVariant(lua_State* L, const Rml::Variant& variant);
        static void getVariantList(lua_State* L, std::vector<LuaRef>& objs, const Rml::VariantList& variants);
        static Rml::DataVariableType getDataVariableType(const LuaRef& obj);
        // converts a table key to a string, the same way lua does
        static std::string keyToString(const LuaRef& key);
        // calls a lua function with the arguments, returns the first result, throws a LuaError on failure
        static LuaRef callFunction(const LuaRef& func, const std::vector<LuaRef>& args);
        // creates a table that falls back to the parent table
        static LuaRef createEnvironment(lua_State* L, const LuaRef& parent);

        // creates a read only lua table with the enum values
        template <typename T>
        static void newEnum(lua_State* L, const char* name, std::initializer_list<std::pair<const char*, T>> values)
        {
            auto metatable = luabridge::newTable(L);
            for(auto const& [key, val] : values)
            {
                metatable[key] = static_cast<std::underlying_type_t<T>>(val);
            }
            auto table = luabridge::newTable(L);
            metatable["__newindex"] = static_cast<lua_CFunction>(&LuaUtils::deny);
            metatable["__index"] = metatable;
            table.push();
            metatable.push();
            lua_setmetatable(L, -2);
            lua_pop(L, 1);
            luabridge::setGlobal(L, table, name);
        }
    };

    class Texture;
    class RmluiRenderer;
    class RmluiCanvas;

    class LuaRmluiEventListener final : public Rml::EventListener
    {
      public:
        LuaRmluiEventListener(const LuaRef& obj) noexcept;
        void ProcessEvent(Rml::Event& event) noexcept override;
        void OnDetach(Rml::Element* element) noexcept override;

      private:
        LuaDelegate _delegate;
    };

    class LuaRmluiRenderer;

    class LuaRmluiVariableDefinition final : public Rml::VariableDefinition
    {
      public:
        LuaRmluiVariableDefinition(const LuaRef& table, Rml::DataVariableType type) noexcept;
        bool Get(void* ptr, Rml::Variant& variant) noexcept override;
        bool Set(void* ptr, const Rml::Variant& variant) override;
        int Size(void* ptr) noexcept override;
        Rml::DataVariable Child(void* ptr, const Rml::DataAddressEntry& address) noexcept override;

        using TableKey = std::variant<int, std::string>;
        using AbsTableKey = std::vector<TableKey>;

        void* getKeyPointer(const AbsTableKey& key);

      private:
        LuaRef _table;
        std::vector<AbsTableKey> _keys;

        LuaRef getPointerObject(void* ptr) const;
        OptionalRef<const AbsTableKey> getPointerKey(void* ptr) const;
        [[nodiscard]] LuaRef getTableValue(const AbsTableKey& key) const;
        [[nodiscard]] LuaRef nilObject() const;
    };

    class LuaRmluiEvent final
    {
      public:
        static void bind(lua_State* L);

      private:
        static glm::vec2 getUnprojectedMouseScreenPosition(const Rml::Event& ev);
        static LuaRef getParameters(const Rml::Event& ev, lua_State* L);
        static LuaRef getParameter(const Rml::Event& ev, const std::string& key, lua_State* L);
        static std::string toString(const Rml::Event& ev);
    };

    class LuaRmluiElement
    {
      public:
        static void bind(lua_State* L);

      private:
        static void addClass(Rml::Element& elm, const std::string& name);
        static void removeClass(Rml::Element& elm, const std::string& name);
        static std::optional<std::string> getProperty(Rml::Element& elm, const std::string& name);
        static bool hasAttribute(const Rml::Element& elm, const std::string& name);
        static LuaRef getAttribute(const Rml::Element& elm, const std::string& name, lua_State* L);
        static void setAttribute(Rml::Element& elm, const std::string& name, const LuaRef& val);
        static std::vector<Rml::Element*> getElementsByClassName(Rml::Element& elm, const std::string& cls);
        static std::vector<Rml::Element*> getElementsByTagName(Rml::Element& elm, const std::string& tag);
        static std::vector<Rml::Element*> querySelectorAll(Rml::Element& elm, const std::string& selector);
        static int getNumChildren(const Rml::Element& elm);
        static Rml::Element* addEventListener(Rml::Element& elm, const std::string& ev, const LuaRef& tab);
        static bool removeEventListener(Rml::Element& elm, const std::string& ev, const LuaRef& obj);
        static bool dispatchEvent1(Rml::Element& elm, const std::string& type, const LuaTableRefArg& params);
        static bool dispatchEvent2(Rml::Element& elm, const std::string& type, const LuaTableRefArg& params, bool interruptible);
        static bool dispatchEvent3(Rml::Element& elm, const std::string& type, const LuaTableRefArg& params, bool interruptible, bool bubbles);
        static bool focus1(Rml::Element& elm);
        static bool focus2(Rml::Element& elm, bool visible);
        static glm::vec2 getOffset(Rml::Element& elm);
        static void setOffset1(Rml::Element& elm, const LuaTableArg<glm::vec2>& offset);
        static void setOffset2(Rml::Element& elm, const LuaTableArg<glm::vec2>& offset, Rml::Element& parent);
        static void setOffset3(Rml::Element& elm, const LuaTableArg<glm::vec2>& offset, Rml::Element& parent, bool fixed);
        static glm::vec2 getSize(Rml::Element& elm);
        static void setSize(Rml::Element& elm, const glm::vec2& size);
        static bool getVisible(const Rml::Element& elm);
        static const Rml::StyleSheet* getStyleSheet(const Rml::Element& elm);
        static std::string getAddress(const Rml::Element& elm);
    };

    class LuaRmluiStyleSheet
    {
      public:
        static void bind(lua_State* L);
    };

    class LuaRmluiElementDocument
    {
      public:
        static void bind(lua_State* L);

      private:
        static void show1(Rml::ElementDocument& doc);
        static void show2(Rml::ElementDocument& doc, Rml::ModalFlag modal);
        static void show3(Rml::ElementDocument& doc, Rml::ModalFlag modal, Rml::FocusFlag focus);
    };

    class LuaEntity;
    class Scene;

    class LuaRmluiCanvasDelegate final : public ITypeRmluiCanvasDelegate<LuaRmluiCanvasDelegate>
    {
      public:
        LuaRmluiCanvasDelegate(RmluiCanvas& canvas, LuaEntity& entity, lua_State* L) noexcept;
        ~LuaRmluiCanvasDelegate() override;

        const LuaRef& getEnvironment() const noexcept;

        void update(float deltaTime) override;
        void onRmluiCustomEvent(Rml::Event& event, const std::string& value, Rml::Element& element) noexcept override;
        bool loadRmluiScript(Rml::ElementDocument& doc, std::string_view content, std::string_view sourcePath, int sourceLine) noexcept override;

      private:
        lua_State* _lua;
        LuaRef _env;
        RmluiCanvas& _canvas;
    };

    class Camera;

    class LuaRmluiCanvas final
    {
      public:
        static void bind(lua_State* L);

      private:
        static void configureCanvas(RmluiCanvas& canvas, LuaEntity& entity, lua_State* L);
        static RmluiCanvas* addEntityComponent1(LuaEntity& entity, const std::string& name, lua_State* L);
        static RmluiCanvas* addEntityComponent2(LuaEntity& entity, const std::string& name, const LuaTableArg<glm::uvec2>& size, lua_State* L);
        static RmluiCanvas* getEntityComponent(LuaEntity& entity);
        static std::optional<LuaEntity> getEntity(const RmluiCanvas& canvas, const std::shared_ptr<Scene>& scene);

        static Rml::DataModelConstructor recreateDataModel(RmluiCanvas& canvas, const std::string& name, const LuaRef& table);
        static Rml::DataModelConstructor createDataModel(RmluiCanvas& canvas, const std::string& name, const LuaRef& table);
        static Rml::DataModelConstructor getDataModel(RmluiCanvas& canvas, const std::string& name);
        static bool removeDataModel(RmluiCanvas& canvas, const std::string& name);

        static RmluiCanvas* addEventListener(RmluiCanvas& canvas, const std::string& ev, const LuaRef& obj);
        static bool removeEventListener(RmluiCanvas& canvas, const std::string& ev, const LuaRef& obj);

        static Camera* getCamera(const RmluiCanvas& canvas);
        static void setCamera(RmluiCanvas& canvas, Camera* cam);
        static Camera* getCurrentCamera(const RmluiCanvas& canvas);
        static LuaRef getEnvironment(const RmluiCanvas& canvas, lua_State* L);
        static std::optional<glm::uvec2> getSize(const RmluiCanvas& canvas);
        static void setSize(RmluiCanvas& canvas, std::optional<LuaTableArg<glm::uvec2>> size);
        static void setOffset(RmluiCanvas& canvas, const LuaTableArg<glm::vec3>& offset);

        static void setMousePosition(RmluiCanvas& canvas, const LuaTableArg<glm::vec2>& position);

        static void setViewportMousePosition(RmluiCanvas& canvas, const LuaTableArg<glm::vec2>& position);
        static RmluiCanvas* applyViewportMousePositionDelta(RmluiCanvas& canvas, const LuaTableArg<glm::vec2>& delta);

        static bool update(RmluiCanvas& canvas);
        static Rml::ElementDocument* loadDocument(RmluiCanvas& canvas, const std::string& name);
        static Rml::ElementDocument* getDocument(RmluiCanvas& canvas, const std::string& name);
        static RmluiCanvas* unloadDocument(RmluiCanvas& canvas, Rml::ElementDocument* doc);
        static RmluiCanvas* unloadAllDocuments(RmluiCanvas& canvas);
        static size_t getNumDocuments(const RmluiCanvas& canvas);
    };

    class LuaRmluiSceneComponent final
    {
      public:
        static void bind(lua_State* L);

      private:
        static RmluiSceneComponent* addSceneComponent(Scene& scene);
        static RmluiSceneComponent* getSceneComponent(Scene& scene);
    };

    class LuaRmluiRenderer final
    {
      public:
        static void bind(lua_State* L);

      private:
        static RmluiRenderer* addCameraComponent(Camera& cam);
        static RmluiRenderer* getCameraComponent(Camera& cam);

        static void loadFont1(const std::string& path);
        static void loadFont2(const std::string& path, bool fallback);
    };
} // namespace darmok

namespace luabridge
{
    template <>
    struct Stack<Rml::Style::Position> : Enum<Rml::Style::Position>
    {
    };

    template <>
    struct Stack<Rml::Style::Float> : Enum<Rml::Style::Float>
    {
    };

    template <>
    struct Stack<Rml::Style::Display> : Enum<Rml::Style::Display>
    {
    };

    template <>
    struct Stack<Rml::ModalFlag> : Enum<Rml::ModalFlag>
    {
    };

    template <>
    struct Stack<Rml::FocusFlag> : Enum<Rml::FocusFlag>
    {
    };

    template <>
    struct Stack<Rml::ScrollBehavior> : Enum<Rml::ScrollBehavior>
    {
    };

    template <>
    struct Stack<Rml::EventPhase> : Enum<Rml::EventPhase>
    {
    };

    template <>
    struct Stack<Rml::EventId> : Enum<Rml::EventId>
    {
    };

    template <>
    struct Stack<darmok::RmluiCanvasMousePositionMode> : Enum<darmok::RmluiCanvasMousePositionMode>
    {
    };
} // namespace luabridge
