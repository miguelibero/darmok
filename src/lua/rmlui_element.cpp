#include "lua/rmlui.hpp"

#include "detail/rmlui.hpp"

#include "lua/glm.hpp"
#include <RmlUi/Config/Config.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Math.h>
#include <RmlUi/Core/ScrollTypes.h>
#include <RmlUi/Core/StyleSheet.h>
#include <RmlUi/Core/StyleSheetContainer.h>
#include <RmlUi/Core/StyleTypes.h>
#include <RmlUi/Core/Types.h>
#include <darmok/convert.hpp>
#include <glm/ext/vector_float2.hpp>
#include <optional>
#include <string>
#include <vector>

namespace darmok
{
    void LuaRmluiElement::addClass(Rml::Element& elm, const std::string& name)
    {
        elm.SetClass(name, true);
    }

    void LuaRmluiElement::removeClass(Rml::Element& elm, const std::string& name)
    {
        elm.SetClass(name, false);
    }

    std::optional<std::string> LuaRmluiElement::getProperty(Rml::Element& elm, const std::string& name)
    {
        if(const auto* prop = elm.GetProperty(name))
        {
            return prop->ToString();
        }
        return std::nullopt;
    }

    bool LuaRmluiElement::hasAttribute(const Rml::Element& elm, const std::string& name)
    {
        const auto& attrs = elm.GetAttributes();
        auto const itr = attrs.find(name);
        return itr != attrs.end();
    }

    LuaRef LuaRmluiElement::getAttribute(const Rml::Element& elm, const std::string& name, lua_State* L)
    {
        const auto& attrs = elm.GetAttributes();
        auto const itr = attrs.find(name);
        if(itr == attrs.end())
        {
            return LuaRef{L};
        }
        return LuaRmluiUtils::getVariant(L, itr->second);
    }

    void LuaRmluiElement::setAttribute(Rml::Element& elm, const std::string& name, const LuaRef& val)
    {
        if(val.isString())
        {
            elm.SetAttribute(name, val.unsafe_cast<std::string>());
        }
        else if(val.isNumber())
        {
            elm.SetAttribute(name, val.unsafe_cast<float>());
        }
        else if(val.isBool())
        {
            elm.SetAttribute(name, val.unsafe_cast<bool>());
        }
        else
        {
            throw LuaError{"cannot set attribute of that lua type"};
        }
    }

    std::vector<Rml::Element*> LuaRmluiElement::getElementsByClassName(Rml::Element& elm, const std::string& cls)
    {
        std::vector<Rml::Element*> elements;
        elm.GetElementsByClassName(elements, cls);
        return elements;
    }

    std::vector<Rml::Element*> LuaRmluiElement::getElementsByTagName(Rml::Element& elm, const std::string& tag)
    {
        std::vector<Rml::Element*> elements;
        elm.GetElementsByTagName(elements, tag);
        return elements;
    }

    std::vector<Rml::Element*> LuaRmluiElement::querySelectorAll(Rml::Element& elm, const std::string& selector)
    {
        std::vector<Rml::Element*> elements;
        elm.QuerySelectorAll(elements, selector);
        return elements;
    }

    int LuaRmluiElement::getNumChildren(const Rml::Element& elm)
    {
        return elm.GetNumChildren();
    }

    Rml::Element* LuaRmluiElement::addEventListener(Rml::Element& elm, const std::string& ev, const LuaRef& tab)
    {
        elm.AddEventListener(ev, new LuaRmluiEventListener(tab));
        return &elm;
    }

    bool LuaRmluiElement::removeEventListener(Rml::Element& /*elm*/, const std::string& /*ev*/, const LuaRef& /*tab*/)
    {
        // TODO: find a way of doing this
        return false;
    }

    bool LuaRmluiElement::dispatchEvent1(Rml::Element& elm, const std::string& type, const LuaTableRefArg& params)
    {
        return dispatchEvent3(elm, type, params, false, true);
    }

    bool LuaRmluiElement::dispatchEvent2(Rml::Element& elm, const std::string& type, const LuaTableRefArg& params, bool interruptible)
    {
        return dispatchEvent3(elm, type, params, interruptible, true);
    }

    bool LuaRmluiElement::dispatchEvent3(Rml::Element& elm, const std::string& type, const LuaTableRefArg& params, bool interruptible, bool bubbles)
    {
        Rml::Dictionary dict;
        for(auto const& [key, val] : luabridge::pairs(params.ref))
        {
            Rml::Variant var;
            LuaRmluiUtils::setVariant(var, val);
            dict.emplace(LuaRmluiUtils::keyToString(key), var);
        }
        return elm.DispatchEvent(type, dict, interruptible, bubbles);
    }

    bool LuaRmluiElement::focus1(Rml::Element& elm)
    {
        return elm.Focus();
    }

    bool LuaRmluiElement::focus2(Rml::Element& elm, bool visible)
    {
        return elm.Focus(visible);
    }

    glm::vec2 LuaRmluiElement::getOffset(Rml::Element& elm)
    {
        if(elm.GetPosition() == Rml::Style::Position::Absolute)
        {
            return convert<glm::vec2>(elm.GetAbsoluteOffset());
        }
        return convert<glm::vec2>(elm.GetRelativeOffset());
    }

    void LuaRmluiElement::setOffset1(Rml::Element& elm, const LuaTableArg<glm::vec2>& offset)
    {
        auto const rmlOffset = convert<Rml::Vector2f>(glm::vec2(offset));
        elm.SetOffset(rmlOffset, nullptr);
    }

    void LuaRmluiElement::setOffset2(Rml::Element& elm, const LuaTableArg<glm::vec2>& offset, Rml::Element& parent)
    {
        auto const rmlOffset = convert<Rml::Vector2f>(glm::vec2(offset));
        elm.SetOffset(rmlOffset, &parent);
    }

    void LuaRmluiElement::setOffset3(Rml::Element& elm, const LuaTableArg<glm::vec2>& offset, Rml::Element& parent, bool fixed)
    {
        auto const rmlOffset = convert<Rml::Vector2f>(glm::vec2(offset));
        elm.SetOffset(rmlOffset, &parent, fixed);
    }

    glm::vec2 LuaRmluiElement::getSize(Rml::Element& elm)
    {
        return convert<glm::vec2>(elm.GetBox().GetSize());
    }

    void LuaRmluiElement::setSize(Rml::Element& elm, const glm::vec2& size)
    {
        auto box = elm.GetBox();
        box.SetContent(convert<Rml::Vector2f>(size));
        elm.SetBox(box);
    }

    bool LuaRmluiElement::getVisible(const Rml::Element& elm)
    {
        return elm.IsVisible();
    }

    const Rml::StyleSheet* LuaRmluiElement::getStyleSheet(const Rml::Element& elm)
    {
        return elm.GetStyleSheet();
    }

    std::string LuaRmluiElement::getAddress(const Rml::Element& elm)
    {
        return elm.GetAddress();
    }

    void LuaRmluiElement::bind(lua_State* L)
    {
        LuaRmluiUtils::newEnum<Rml::Style::Position>(L, "RmluiStylePosition", {
                                                                                  {"Static", Rml::Style::Position::Static},
                                                                                  {"Relative", Rml::Style::Position::Relative},
                                                                                  {"Absolute", Rml::Style::Position::Absolute},
                                                                                  {"Fixed", Rml::Style::Position::Fixed},
                                                                              });

        LuaRmluiUtils::newEnum<Rml::Style::Float>(L, "RmluiStyleFloat", {
                                                                            {"None", Rml::Style::Float::None},
                                                                            {"Left", Rml::Style::Float::Left},
                                                                            {"Right", Rml::Style::Float::Right},
                                                                        });

        LuaRmluiUtils::newEnum<Rml::Style::Display>(L, "RmluiStyleDisplay", {
                                                                                {"None", Rml::Style::Display::None},
                                                                                {"Block", Rml::Style::Display::Block},
                                                                                {"Inline", Rml::Style::Display::Inline},
                                                                                {"InlineBlock", Rml::Style::Display::InlineBlock},
                                                                                {"FlowRoot", Rml::Style::Display::FlowRoot},
                                                                                {"Flex", Rml::Style::Display::Flex},
                                                                                {"InlineFlex", Rml::Style::Display::InlineFlex},
                                                                                {"Table", Rml::Style::Display::Table},
                                                                                {"InlineTable", Rml::Style::Display::InlineTable},
                                                                                {"TableRow", Rml::Style::Display::TableRow},
                                                                                {"TableRowGroup", Rml::Style::Display::TableRowGroup},
                                                                                {"TableColumn", Rml::Style::Display::TableColumn},
                                                                                {"TableColumnGroup", Rml::Style::Display::TableColumnGroup},
                                                                                {"TableCell", Rml::Style::Display::TableCell},
                                                                            });

        LuaRmluiUtils::newEnum<Rml::ModalFlag>(L, "RmluiDocumentMode", {
                                                                           {"Normal", Rml::ModalFlag::None},
                                                                           {"Modal", Rml::ModalFlag::Modal},
                                                                           {"Keep", Rml::ModalFlag::Keep},
                                                                       });

        LuaRmluiUtils::newEnum<Rml::FocusFlag>(L, "RmluiDocumentFocus", {
                                                                            {"Normal", Rml::FocusFlag::None},
                                                                            {"Document", Rml::FocusFlag::Document},
                                                                            {"Keep", Rml::FocusFlag::Keep},
                                                                            {"Auto", Rml::FocusFlag::Auto},
                                                                        });

        LuaRmluiUtils::newEnum<Rml::ScrollBehavior>(L, "RmluiScrollBehavior", {
                                                                                  {"Auto", Rml::ScrollBehavior::Auto},
                                                                                  {"Smooth", Rml::ScrollBehavior::Smooth},
                                                                                  {"Instant", Rml::ScrollBehavior::Instant},
                                                                              });

        LuaRmluiUtils::newEnum<Rml::ScrollAlignment>(L, "RmluiScrollAlignment", {
                                                                                    {"Start", Rml::ScrollAlignment::Start},
                                                                                    {"Center", Rml::ScrollAlignment::Center},
                                                                                    {"End", Rml::ScrollAlignment::End},
                                                                                    {"Nearest", Rml::ScrollAlignment::Nearest},
                                                                                });

        LuaRmluiStyleSheet::bind(L);

        luabridge::getGlobalNamespace(L).beginClass<Rml::Box>("RmluiBox", luaClassOptions).endClass();

        auto cls = luabridge::getGlobalNamespace(L).beginClass<Rml::Element>("RmluiElement", luaClassOptions);
        cls.addFunction("set_class", &Rml::Element::SetClass);
        luaAdd(cls, "add_class", &LuaRmluiElement::addClass);
        luaAdd(cls, "remove_class", &LuaRmluiElement::removeClass);
        cls.addFunction("has_class", &Rml::Element::IsClassSet);
        cls.addProperty("class_names", &Rml::Element::GetClassNames, &Rml::Element::SetClassNames);
        cls.addProperty("id", &Rml::Element::GetId, &Rml::Element::SetId);
        cls.addProperty("tag_name", &Rml::Element::GetTagName);
        cls.addProperty("stylesheet", &LuaRmluiElement::getStyleSheet);
        cls.addProperty("address", &LuaRmluiElement::getAddress);
        cls.addProperty("visible", &LuaRmluiElement::getVisible);
        cls.addProperty("z_index", &Rml::Element::GetZIndex);
        cls.addProperty("inner_rml", [](const Rml::Element& elm)
        {
            return elm.GetInnerRML();
        }, [](Rml::Element& elm, const Rml::String& rml)
        {
            elm.SetInnerRML(rml);
        });
        luaAdd(cls, "set_property", [](Rml::Element& elm, const Rml::String& name, const Rml::String& value)
        {
            return elm.SetProperty(name, value);
        });
        luaAdd(cls, "get_property", &LuaRmluiElement::getProperty);
        luaAdd(cls, "has_attribute", &LuaRmluiElement::hasAttribute);
        luaAdd(cls, "get_attribute", &LuaRmluiElement::getAttribute);
        luaAdd(cls, "set_attribute", &LuaRmluiElement::setAttribute);
        cls.addFunction("get_element_by_id", &Rml::Element::GetElementById);
        luaAdd(cls, "get_elements_by_class_name", &LuaRmluiElement::getElementsByClassName);
        luaAdd(cls, "get_elements_by_tag_name", &LuaRmluiElement::getElementsByTagName);
        cls.addFunction("query_selector", &Rml::Element::QuerySelector);
        luaAdd(cls, "query_selector_all", &LuaRmluiElement::querySelectorAll);
        cls.addFunction("get_child", &Rml::Element::GetChild);
        cls.addProperty("num_children", &LuaRmluiElement::getNumChildren);
        luaAdd(cls, "add_event_listener", &LuaRmluiElement::addEventListener);
        luaAdd(cls, "remove_event_listener", &LuaRmluiElement::removeEventListener);
        luaAdd(cls, "dispatch_event", &LuaRmluiElement::dispatchEvent1, &LuaRmluiElement::dispatchEvent2, &LuaRmluiElement::dispatchEvent3);
        luaAdd(cls, "focus", &LuaRmluiElement::focus1, &LuaRmluiElement::focus2);
        cls.addFunction("blur", &Rml::Element::Blur);
        cls.addFunction("click", &Rml::Element::Click);
        cls.addProperty("position", [](Rml::Element& elm)
        {
            return elm.GetPosition();
        });
        cls.addProperty("float", [](Rml::Element& elm)
        {
            return elm.GetFloat();
        });
        cls.addProperty("display", [](Rml::Element& elm)
        {
            return elm.GetDisplay();
        });
        cls.addProperty("box", [](Rml::Element& elm)
        {
            return Rml::Box{elm.GetBox()};
        }, [](Rml::Element& elm, const Rml::Box& box)
        {
            elm.SetBox(box);
        });
        cls.addProperty("size", [](Rml::Element& elm)
        {
            return LuaRmluiElement::getSize(elm);
        }, &LuaRmluiElement::setSize);
        cls.addProperty("offset", [](Rml::Element& elm)
        {
            return LuaRmluiElement::getOffset(elm);
        }, &LuaRmluiElement::setOffset1);
        luaAdd(cls, "set_offset", &LuaRmluiElement::setOffset1, &LuaRmluiElement::setOffset2, &LuaRmluiElement::setOffset3);
    }

    void LuaRmluiStyleSheet::bind(lua_State* L)
    {
        luabridge::getGlobalNamespace(L).beginClass<Rml::StyleSheet>("RmluiStyleSheet", luaClassOptions).endClass();
        luabridge::getGlobalNamespace(L).beginClass<Rml::StyleSheetContainer>("RmluiStyleSheetContainer", luaClassOptions).endClass();
    }

    void LuaRmluiElementDocument::show1(Rml::ElementDocument& doc)
    {
        doc.Show();
    }

    void LuaRmluiElementDocument::show2(Rml::ElementDocument& doc, Rml::ModalFlag modal)
    {
        doc.Show(modal);
    }

    void LuaRmluiElementDocument::show3(Rml::ElementDocument& doc, Rml::ModalFlag modal, Rml::FocusFlag focus)
    {
        doc.Show(modal, focus);
    }

    void LuaRmluiElementDocument::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).deriveClass<Rml::ElementDocument, Rml::Element>("RmluiDocument", luaClassOptions);
        luaAdd(cls, "show", &LuaRmluiElementDocument::show1, &LuaRmluiElementDocument::show2, &LuaRmluiElementDocument::show3);
        cls.addFunction("hide", &Rml::ElementDocument::Hide);
        cls.addFunction("close", &Rml::ElementDocument::Close);
        cls.addFunction("update", &Rml::ElementDocument::UpdateDocument);
        cls.addProperty("title", &Rml::ElementDocument::GetTitle, &Rml::ElementDocument::SetTitle);
        cls.addProperty("stylesheet_container", &Rml::ElementDocument::GetStyleSheetContainer);
        cls.addProperty("source_url", &Rml::ElementDocument::GetSourceURL);
        cls.addFunction("pull_to_front", &Rml::ElementDocument::PullToFront);
        cls.addFunction("push_to_back", &Rml::ElementDocument::PushToBack);
        cls.addProperty("modal", &Rml::ElementDocument::IsModal);
    }
} // namespace darmok
