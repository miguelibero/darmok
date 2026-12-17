#include <darmok-editor/utils.hpp>
#include <darmok-editor/app.hpp>
#include <darmok/mesh.hpp>
#include <darmok/program.hpp>
#include <darmok/material.hpp>
#include <darmok/asset.hpp>
#include <darmok/stream.hpp>
#include <darmok/window.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/assimp.hpp>
#include <darmok/mesh_assimp.hpp>
#include <darmok/render_chain.hpp>
#include <darmok-editor/IconsMaterialDesign.h>

#include <imgui_stdlib.h>
#include <format>
#include <assimp/scene.h>

namespace darmok::editor
{
    namespace ImguiUtils
    {
        const ImVec2& getAssetSize()
        {
            static const ImVec2 size = ImVec2{100, 100};
            return size;
        }

        const char* getAssetTypeIcon(AssetType type)
        {
            switch(type)
            {
            case AssetType::Folder:
                return ICON_MD_FOLDER;
            case AssetType::Program:
                return ICON_MD_CODE;
            case AssetType::Texture:
                return ICON_MD_TEXTURE;
            case AssetType::Mesh:
                return ICON_MD_VIEW_IN_AR;
            case AssetType::Material:
                return ICON_MD_PALETTE;
            case AssetType::Armature:
                return ICON_MD_ACCOUNT_TREE;
            case AssetType::FreetypeFont:
                return ICON_MD_FONT_DOWNLOAD;
            case AssetType::Scene:
                return ICON_MD_LANDSCAPE;
            default:
                return ICON_MD_QUESTION_MARK;
            }
        }

        ImFont* findFont(const char* name)
        {
            if (auto atlas = ImGui::GetIO().Fonts)
            {
                for(ImFont* font : atlas->Fonts)
                {
                    if (strcmp(font->GetDebugName(), name) == 0)
                    {
                        return font;
                    }
                }
            }

            return nullptr;
        }

        ImFont* getSymbolsFont()
        {
            return findFont("MaterialIcons-Regular.ttf");
        }

        bool drawAsset(const char* label, bool selected, AssetType type)
        {
            const ImVec2 size = getAssetSize();
            ImFont* iconFont = getSymbolsFont();
            const char* icon = getAssetTypeIcon(type);

            const float labelHeight = ImGui::GetTextLineHeight();
            const float spacing = ImGui::GetStyle().ItemSpacing.y;

            const ImVec2 totalSize(size.x, size.y + spacing + labelHeight);
            const ImVec2 pos = ImGui::GetCursorScreenPos();

            // Make the entire group clickable.
            const bool clicked = ImGui::InvisibleButton("asset", totalSize);
            const bool hovered = ImGui::IsItemHovered();

            ImDrawList* drawList = ImGui::GetWindowDrawList();

            // Border color.
            const ImU32 borderColor = selected
                                          ? IM_COL32(80, 150, 255, 255)
                                      : hovered
                                          ? IM_COL32(160, 160, 160, 255)
                                          : IM_COL32(80, 80, 80, 255);

            // Frame.
            drawList->AddRect(
                pos,
                ImVec2(pos.x + size.x, pos.y + size.y),
                borderColor,
                0.0f,
                0,
                selected ? 2.0f : 1.0f);

            if (icon && iconFont)
            {
                ImGui::PushFont(iconFont);

                const ImVec2 iconSize = ImGui::CalcTextSize(icon);

                const ImVec2 iconPos(
                    pos.x + (size.x - iconSize.x) * 0.5f,
                    pos.y + (size.y - iconSize.y) * 0.5f);

                drawList->AddText(
                    iconPos,
                    ImGui::GetColorU32(ImGuiCol_Text),
                    icon);

                ImGui::PopFont();
            }

            const ImVec2 labelSize = ImGui::CalcTextSize(label);

            const ImVec2 labelPos(
                pos.x + (size.x - labelSize.x) * 0.5f,
                pos.y + size.y + spacing);

            drawList->AddText(
                labelPos,
                ImGui::GetColorU32(ImGuiCol_Text),
                label);

            return clicked;


            /*
            static const ImGuiSelectableFlags flags = 0;

            if (auto symbolsFont = getSymbolsFont())
            {
                ImGui::PushFont(symbolsFont);
                if(auto icon = getAssetTypeIcon(type))
                {
                    ImGui::Text(icon);
                }
                ImGui::PopFont();
            }

            auto size = getAssetSize();
            ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2{0.5f, 0.5f});
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{0, 0});
            selected = ImGui::Selectable(label, selected, flags, size);
            ImGui::PopStyleVar();
            ImGui::PopStyleVar();

            auto min = ImGui::GetItemRectMin();
            auto max = ImGui::GetItemRectMax();
            auto borderColor = selected ? IM_COL32(255, 0, 0, 255) : IM_COL32(200, 200, 200, 255);
            auto drawList = ImGui::GetWindowDrawList();
            drawList->AddRect(min, max, borderColor, 0.0f, 0, 2.0f);
            return selected;
            */
        }

        void drawReferenceInput(const char* label, std::string& value) noexcept
        {
            ImVec4 bg = ImGui::GetStyle().Colors[ImGuiCol_FrameBg];
            bg.w *= 0.5f;
            ImGui::PushStyleColor(ImGuiCol_FrameBg, bg);
            ImGui::InputText(label, &value, ImGuiInputTextFlags_ReadOnly);
            ImGui::PopStyleColor();
        }

        ReferenceInputAction handleAssetReferenceInput(std::string& assetPath, const char* dragType)
        {
            if(ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0))
            {
                return ReferenceInputAction::Visit;
            }
            if(ImGui::IsItemActive() && ImGui::IsKeyPressed(ImGuiKey_Delete))
            {
                assetPath.clear();
                return ReferenceInputAction::Changed;
            }

            auto action = ReferenceInputAction::None;
            if(dragType == nullptr)
            {
                return action;
            }
            if(ImGui::BeginDragDropTarget())
            {
                for(auto dragTypePart : StringUtils::split(',', dragType))
                {
                    if(const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(dragTypePart.c_str()))
                    {
                        std::string::size_type len = payload->DataSize / sizeof(std::string::value_type);
                        assetPath = std::string{static_cast<const char*>(payload->Data), len};
                        action = ReferenceInputAction::Changed;
                        break;
                    }
                }
                ImGui::EndDragDropTarget();
            }

            return action;
        }

        
    ReferenceInputAction drawAssetReferenceInput(const char* label, std::string& assetPath, const char* dragType)
        {
            drawReferenceInput(label, assetPath);
            return handleAssetReferenceInput(assetPath, dragType);
        }

        ReferenceInputAction drawTextureReferenceInput(const char* label, std::string& assetPath, std::shared_ptr<Texture>& tex, ITextureLoader& loader, const glm::vec2& maxSize)
        {
            drawReferenceInput(label, assetPath);
            auto action = handleAssetReferenceInput(assetPath, "TEXTURE");
            if(action == ReferenceInputAction::Changed || (!assetPath.empty() && tex == nullptr))
            {
                if(auto result = loader.load(assetPath))
                {
                    tex = result.value();
                }
                else
                {
                    tex.reset();
                }
            }
            if(tex)
            {
                drawTexturePreview(*tex, maxSize);
            }
            return action;
        }

        ReferenceInputAction drawProtobufAssetReferenceInput(const char* label, const FieldDescriptor& field, Message& msg, const char* dragType) noexcept
        {
            auto refl = msg.GetReflection();
            auto assetPath = refl->GetString(msg, &field);
            auto result = drawAssetReferenceInput(label, assetPath, dragType);
            if(result == ReferenceInputAction::Changed)
            {
                refl->SetString(&msg, &field, assetPath);
            }
            return result;
        }

        ReferenceInputAction drawProtobufAssetReferenceInput(const char* label, const char* fieldName, Message& msg, const char* dragType) noexcept
        {
            auto field = msg.GetDescriptor()->FindFieldByName(fieldName);
            if(!field)
            {
                return ReferenceInputAction::None;
            }
            return drawProtobufAssetReferenceInput(label, *field, msg, dragType);
        }

        ReferenceInputAction drawEntityReferenceInput(const char* label, EntityId& entity, OptionalRef<ConstSceneDefinitionWrapper> sceneDef) noexcept
        {
            std::string name;
            if(entity != entt::null)
            {
                if(sceneDef)
                {
                    if(auto trans = sceneDef->getComponent<protobuf::Transform>(entity))
                    {
                        name = trans->name();
                    }
                }
                if(name.empty())
                {
                    name = StringUtils::format("Missing {}", entt::to_integral(entity));
                }
            }

            drawReferenceInput(label, name);
            if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && ImGui::IsMouseDoubleClicked(0))
            {
                return ReferenceInputAction::Visit;
            }
            if(ImGui::IsItemActive() && ImGui::IsKeyPressed(ImGuiKey_Delete))
            {
                entity = entt::null;
                return ReferenceInputAction::Changed;
            }

            auto action = ReferenceInputAction::None;
            if(ImGui::BeginDragDropTarget())
            {
                if(const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(EditorApp::entityDragType))
                {
                    IM_ASSERT(payload->DataSize == sizeof(Entity));
                    entity = *static_cast<EntityId*>(payload->Data);
                    action = ReferenceInputAction::Changed;
                }
                ImGui::EndDragDropTarget();
            }

            return action;
        }

        ReferenceInputAction drawProtobufEntityReferenceInput(const char* label, const FieldDescriptor& field, Message& msg, OptionalRef<ConstSceneDefinitionWrapper> sceneDef) noexcept
        {
            auto refl = msg.GetReflection();
            if(field.cpp_type() != FieldDescriptor::CPPTYPE_UINT32)
            {
                return ReferenceInputAction::None;
            }

            EntityId entity = refl->GetUInt32(msg, &field);
            auto result = drawEntityReferenceInput(label, entity, sceneDef);
            if(result == ReferenceInputAction::Changed)
            {
                if(entity == entt::null)
                {
                    refl->ClearField(&msg, &field);
                }
                else
                {
                    refl->SetUInt32(&msg, &field, entt::to_integral(entity));
                }
            }
            return result;
        }

        ReferenceInputAction drawProtobufEntityReferenceInput(const char* label, const char* fieldName, Message& msg, OptionalRef<ConstSceneDefinitionWrapper> sceneDef) noexcept
        {
            auto field = msg.GetDescriptor()->FindFieldByName(fieldName);
            if(!field)
            {
                return ReferenceInputAction::None;
            }
            return drawProtobufEntityReferenceInput(label, *field, msg, sceneDef);
        }

        bool drawListCombo(const char* label, size_t& current, ComboOptions options) noexcept
        {
            auto changed = false;
            std::string currentOption;
            if(current >= 0 && options.size() > current)
            {
                currentOption = options[current];
            }
            if(ImGui::BeginCombo(label, currentOption.c_str()))
            {
                for(size_t i = 0; i < options.size(); ++i)
                {
                    auto selected = current == i;
                    if(ImGui::Selectable(options[i].c_str(), selected))
                    {
                        changed = true;
                        selected = true;
                        current = i;
                    }
                    if(selected)
                    {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }
            return changed;
        }

        bool drawProtobufInputs(const std::unordered_map<std::string, std::string>& labels, google::protobuf::Message& msg) noexcept
        {
            auto desc = msg.GetDescriptor();
            bool changed = false;
            for(int i = 0; i < desc->field_count(); ++i)
            {
                const auto* field = desc->field(i);
                if(!field)
                {
                    continue;
                }
                std::string label{field->name()};
                auto itr = labels.find(label);
                if(itr == labels.end())
                {
                    continue;
                }
                if(drawProtobufInput(label.c_str(), *field, msg))
                {
                    changed = true;
                }
            }
            return changed;
        }

        bool drawProtobufInput(const char* label, const char* fieldName, google::protobuf::Message& msg) noexcept
        {
            auto field = msg.GetDescriptor()->FindFieldByName(fieldName);
            if(!field)
            {
                return false;
            }
            return drawProtobufInput(label, *field, msg);
        }

        bool drawProtobufInput(const char* label, const FieldDescriptor& field, Message& msg) noexcept
        {
            const auto* refl = msg.GetReflection();
            switch(field.cpp_type())
            {
            case FieldDescriptor::CPPTYPE_INT32: {
                auto v = refl->GetInt32(msg, &field);
                if(ImGui::InputInt(label, &v))
                {
                    refl->SetInt32(&msg, &field, v);
                    return true;
                }
                return false;
            }
            case FieldDescriptor::CPPTYPE_INT64: {
                auto v = refl->GetInt64(msg, &field);
                if(ImGui::InputScalar(label, ImGuiDataType_S64, &v))
                {
                    refl->SetInt64(&msg, &field, v);
                    return true;
                }
                return false;
            }
            case FieldDescriptor::CPPTYPE_UINT32: {
                auto v = refl->GetUInt32(msg, &field);
                if(ImGui::InputScalar(label, ImGuiDataType_U32, &v))
                {
                    refl->SetUInt32(&msg, &field, v);
                    return true;
                }
                return false;
            }
            case FieldDescriptor::CPPTYPE_UINT64: {
                auto v = refl->GetUInt64(msg, &field);
                if(ImGui::InputScalar(label, ImGuiDataType_U64, &v))
                {
                    refl->SetUInt64(&msg, &field, v);
                    return true;
                }
                return false;
            }
            case FieldDescriptor::CPPTYPE_DOUBLE: {
                auto v = refl->GetDouble(msg, &field);
                if(ImGui::InputDouble(label, &v))
                {
                    refl->SetDouble(&msg, &field, v);
                    return true;
                }
                return false;
            }
            case FieldDescriptor::CPPTYPE_FLOAT: {
                auto v = refl->GetFloat(msg, &field);
                if(ImGui::InputFloat(label, &v))
                {
                    refl->SetFloat(&msg, &field, v);
                    return true;
                }
                return false;
            }
            case FieldDescriptor::CPPTYPE_BOOL: {
                auto v = refl->GetBool(msg, &field);
                if(ImGui::Checkbox(label, &v))
                {
                    refl->SetBool(&msg, &field, v);
                    return true;
                }
                return false;
            }
            case FieldDescriptor::CPPTYPE_ENUM: {
                return drawProtobufEnumInput(label, field, msg);
            }
            case FieldDescriptor::CPPTYPE_STRING: {
                auto v = refl->GetString(msg, &field);
                if(ImGui::InputText(label, &v))
                {
                    refl->SetString(&msg, &field, v);
                    return true;
                }
                return false;
            }
            case FieldDescriptor::CPPTYPE_MESSAGE: {
                auto fieldMsg = refl->MutableMessage(&msg, &field);
                auto typeId = protobuf::getTypeId(*fieldMsg);
                if(typeId == protobuf::getTypeId<protobuf::Vec2>())
                {
                    auto vec = static_cast<protobuf::Vec2*>(fieldMsg);
                    auto glm = convert<glm::vec2>(*vec);
                    if(ImGui::InputFloat2(label, glm::value_ptr(glm)))
                    {
                        *vec = convert<protobuf::Vec2>(glm);
                        return true;
                    }
                    return false;
                }
                else if(typeId == protobuf::getTypeId<protobuf::Vec3>())
                {
                    auto vec = static_cast<protobuf::Vec3*>(fieldMsg);
                    auto glm = convert<glm::vec3>(*vec);
                    if(ImGui::InputFloat3(label, glm::value_ptr(glm)))
                    {
                        *vec = convert<protobuf::Vec3>(glm);
                        return true;
                    }
                    return false;
                }
                else if(typeId == protobuf::getTypeId<protobuf::Vec4>())
                {
                    auto vec = static_cast<protobuf::Vec4*>(fieldMsg);
                    auto glm = convert<glm::vec4>(*vec);
                    if(ImGui::InputFloat4(label, glm::value_ptr(glm)))
                    {
                        *vec = convert<protobuf::Vec4>(glm);
                        return true;
                    }
                    return false;
                }
                else if(typeId == protobuf::getTypeId<protobuf::Uvec2>())
                {
                    auto vec = static_cast<protobuf::Uvec2*>(fieldMsg);
                    auto glm = convert<glm::uvec2>(*vec);
                    if(ImGui::InputScalarN(label, ImGuiDataType_U32, glm::value_ptr(glm), 2))
                    {
                        *vec = convert<protobuf::Uvec2>(glm);
                        return true;
                    }
                    return false;
                }
                else if(typeId == protobuf::getTypeId<protobuf::Quat>())
                {
                    auto quat = static_cast<protobuf::Quat*>(fieldMsg);
                    auto glm = convert<glm::quat>(*quat);
                    auto angles = glm::degrees(glm::eulerAngles(glm));
                    if(ImGui::InputFloat3(label, glm::value_ptr(angles)))
                    {
                        *quat = convert<protobuf::Quat>(glm::quat{glm::radians(angles)});
                        return true;
                    }
                    return false;
                }
                else if(typeId == protobuf::getTypeId<protobuf::Color>())
                {
                    auto color = static_cast<protobuf::Color*>(fieldMsg);
                    auto glm = Colors::normalize(convert<Color>(*color));
                    if(ImGui::ColorEdit4(label, glm::value_ptr(glm)))
                    {
                        *color = convert<protobuf::Color>(Colors::denormalize(glm));
                        return true;
                    }
                    return false;
                }
                else if(typeId == protobuf::getTypeId<protobuf::Color3>())
                {
                    auto color = static_cast<protobuf::Color3*>(fieldMsg);
                    auto glm = Colors::normalize(convert<Color3>(*color));
                    if(ImGui::ColorEdit3(label, glm::value_ptr(glm)))
                    {
                        *color = convert<protobuf::Color3>(Colors::denormalize(glm));
                        return true;
                    }
                    return false;
                }
            }
            }
            return false;
        }

        bool drawProtobufSliderInput(const char* label, const char* fieldName, Message& msg, double min, double max) noexcept
        {
            auto field = msg.GetDescriptor()->FindFieldByName(fieldName);
            if(!field)
            {
                return false;
            }
            return drawProtobufSliderInput(label, *field, msg, min, max);
        }

        bool drawProtobufSliderInput(const char* label, const FieldDescriptor& field, Message& msg, double min, double max) noexcept
        {
            const auto* refl = msg.GetReflection();
            switch(field.cpp_type())
            {
            case FieldDescriptor::CPPTYPE_INT32: {
                auto v = refl->GetInt32(msg, &field);
                if(ImGui::SliderInt(label, &v, min, max))
                {
                    refl->SetInt32(&msg, &field, v);
                    return true;
                }
                return false;
            }
            case FieldDescriptor::CPPTYPE_INT64: {
                auto v = refl->GetInt64(msg, &field);
                if(ImGui::SliderScalar(label, ImGuiDataType_S64, &v, &min, &max))
                {
                    refl->SetInt64(&msg, &field, v);
                    return true;
                }
                return false;
            }
            case FieldDescriptor::CPPTYPE_UINT32: {
                auto v = refl->GetUInt32(msg, &field);
                if(ImGui::SliderScalar(label, ImGuiDataType_U32, &v, &min, &max))
                {
                    refl->SetUInt32(&msg, &field, v);
                    return true;
                }
                return false;
            }
            case FieldDescriptor::CPPTYPE_UINT64: {
                auto v = refl->GetUInt64(msg, &field);
                if(ImGui::SliderScalar(label, ImGuiDataType_U64, &v, &min, &max))
                {
                    refl->SetUInt64(&msg, &field, v);
                    return true;
                }
                return false;
            }
            case FieldDescriptor::CPPTYPE_DOUBLE: {
                auto v = refl->GetDouble(msg, &field);
                if(ImGui::SliderScalar(label, ImGuiDataType_Double, &v, &min, &max))
                {
                    refl->SetDouble(&msg, &field, v);
                    return true;
                }
                return false;
            }
            case FieldDescriptor::CPPTYPE_FLOAT: {
                auto v = refl->GetFloat(msg, &field);
                if(ImGui::SliderFloat(label, &v, min, max))
                {
                    refl->SetFloat(&msg, &field, v);
                    return true;
                }
                return false;
            }
            }
            return false;
        }

        bool drawProtobufEnumInput(const char* label, const char* fieldName, Message& msg, std::optional<ComboOptions> options) noexcept
        {
            auto field = msg.GetDescriptor()->FindFieldByName(fieldName);
            if(!field)
            {
                return false;
            }
            return drawProtobufEnumInput(label, *field, msg, options);
        }

        bool drawProtobufEnumInput(const char* label, const FieldDescriptor& field, Message& msg, std::optional<ComboOptions> options) noexcept
        {
            auto refl = msg.GetReflection();
            std::vector<std::string> defaultOptions;
            if(!options)
            {
                auto enumDesc = refl->GetEnum(msg, &field)->type();
                defaultOptions = protobuf::getEnumValues(*enumDesc);
                std::ranges::transform(defaultOptions,
                                       defaultOptions.begin(), [](auto& v)
                {
                    StringUtils::camelCaseToHumanReadable(v);
                    return v;
                });
                options = defaultOptions;
            }

            size_t v = refl->GetEnumValue(msg, &field);
            if(drawListCombo(label, v, *options))
            {
                refl->SetEnumValue(&msg, &field, v);
                return true;
            }
            return false;
        }

        glm::uvec2 getAvailableContentRegion() noexcept
        {
            return convert<glm::uvec2>(ImGui::GetContentRegionAvail());
        }

        void drawTexturePreview(const Texture& tex, const glm::uvec2& maxSize) noexcept
        {
            ImguiTextureData texData{tex.getHandle().get()};
            glm::vec2 size{tex.getSize()};
            auto availSize = getAvailableContentRegion();
            if(maxSize != glm::uvec2{0})
            {
                availSize = glm::min(availSize, maxSize);
            }
            auto ratio = glm::min(size.x / availSize.x, size.y / availSize.y);
            size /= ratio;
            drawTexture(tex, size);
        }

        void drawBuffer(const FrameBuffer& buffer, const glm::uvec2& size) noexcept
        {
            if(auto tex = buffer.getTexture())
            {
                drawTexture(*tex, size);
            }
        }

        void drawTexture(const Texture& tex, const glm::uvec2& size) noexcept
        {
            ImTextureRef texRef{tex.getHandle().get().idx};
            auto fsize = size == glm::uvec2{0} ? tex.getSize() : size;
            ImGui::Image(texRef, convert<ImVec2>(fsize));
        }

        bool drawToggleButton(const char* label, bool* active) noexcept
        {
            static const ImVec4 offColor{0.5f, 0.5f, 0.5f, 1.0f};
            static const ImVec4 onColor{0.2f, 0.7f, 0.2f, 1.0f};

            ImGui::PushStyleColor(ImGuiCol_Button, *active ? onColor : offColor);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, *active ? ImVec4{0.3f, 0.8f, 0.3f, 1.0f}
                                                                  : ImVec4{0.6f, 0.6f, 0.6f, 1.0f});
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, *active ? ImVec4{0.1f, 0.6f, 0.1f, 1.0f}
                                                                 : ImVec4{0.4f, 0.4f, 0.4f, 1.0f});

            auto pressed = ImGui::Button(label);
            if(pressed)
            {
                *active = !*active;
            }

            ImGui::PopStyleColor(3);
            return pressed;
        }

        ConfirmPopupAction drawConfirmPopup(const char* title, const char* text) noexcept
        {
            auto action = ConfirmPopupAction::None;

            ImGui::SetNextWindowSize(ImVec2{400, 0}, ImGuiCond_Always);
            if(ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
            {
                ImGui::TextColored(ImVec4{1, 0.25f, 0.25f, 1.0f}, "%s", title);
                ImGui::Separator();
                ImGui::TextWrapped("%s", text);
                ImGui::Spacing();

                ImGui::SetItemDefaultFocus();
                if(ImGui::Button("Ok"))
                {
                    ImGui::CloseCurrentPopup();
                    action = ConfirmPopupAction::Ok;
                }

                ImGui::SameLine();

                if(ImGui::Button("Cancel"))
                {
                    ImGui::CloseCurrentPopup();
                    action = ConfirmPopupAction::Cancel;
                }

                ImGui::EndPopup();
            }
            return action;
        }

        bool drawErrorPopup(const char* title, const char* text) noexcept
        {
            ImGui::SetNextWindowSize(ImVec2{400, 0}, ImGuiCond_Always);
            if(ImGui::BeginPopupModal(title, nullptr,
                                      ImGuiWindowFlags_AlwaysAutoResize))
            {
                ImGui::TextColored(ImVec4{1, 0.25f, 0.25f, 1.0f}, "%s", title);
                ImGui::Separator();
                ImGui::TextWrapped("%s", text);
                ImGui::Spacing();

                ImGui::SetItemDefaultFocus();
                auto result = ImGui::Button("OK", ImVec2{120, 0});
                if(result)
                {
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
                return result;
            }
            return false;
        }

        void drawError(const char* msg) noexcept
        {
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImVec2 size = ImGui::CalcTextSize(msg);

            ImDrawList* draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(
                ImVec2{p.x - 4, p.y - 2},
                ImVec2{p.x + size.x + 4, p.y + size.y + 2},
                IM_COL32(120, 0, 0, 160),
                4.0f);

            ImGui::TextColored(ImVec4{1, 0.6f, 0.6f, 1.0f}, "%s", msg);
        }

        void drawProtobufError(const google::protobuf::Any& def, const std::string& error) noexcept
        {
            auto name = def.type_url();
            static const std::vector<std::string> prefixes{"type.googleapis.com/", "darmok.protobuf."};
            for(auto& prefix : prefixes)
            {
                if(name.starts_with(prefix))
                {
                    name = name.substr(prefix.size());
                }
            }
            drawError(StringUtils::format("{}: {}", name, error).c_str());
        }

        const float frameIndent = 10.f;

        bool beginFrame(const char* name) noexcept
        {
            ImGui::PushID(name);
            auto result = ImGui::CollapsingHeader(name, ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed | ImGuiTreeNodeFlags_SpanAvailWidth);
            ImGui::Indent(frameIndent);
            return result;
        }

        void endFrame() noexcept
        {
            ImGui::Unindent(frameIndent);
            ImGui::PopID();
        }       
    } // namespace ImguiUtils

     SceneFileInput::SceneFileInput(const std::string& label) noexcept
        : _label{label}
    {
    }

    expected<bool, std::string> SceneFileInput::draw(EditorApp& app) noexcept
    {
        FileDialogOptions dialogOptions;
        dialogOptions.filters = {"*.fbx", "*.glb"};
        dialogOptions.filterDesc = "3D Model Files";
        auto changed = false;
        if(!app.drawFileInput(_label.c_str(), path, dialogOptions))
        {
            return false;
        }
        if(path.empty())
        {
            return false;
        }
        auto& assets = app.getAssets();
        auto dataResult = assets.getDataLoader().load(path);
        if(!dataResult)
        {
            return unexpected{std::move(dataResult).error()};
        }
        AssimpLoader loader;
        AssimpLoader::Config config;
        config.setPath(path);
        auto sceneResult = loader.loadFromMemory(dataResult.value(), config);
        if(!sceneResult)
        {
            return unexpected{std::move(sceneResult).error()};
        }
        scene = std::move(*sceneResult);
        return true;
    }

    MeshFileInput::MeshFileInput(const std::string& label) noexcept
        : SceneFileInput(label), _meshIndex{0}
    {
    }

    expected<bool, std::string> MeshFileInput::draw(EditorApp& app) noexcept
    {
        auto sceneResult = SceneFileInput::draw(app);
        if(!sceneResult)
        {
            return unexpected{std::move(sceneResult).error()};
        }
        auto changed = sceneResult.value();
        if(!scene)
        {
            return changed;
        }

        std::vector<std::string> meshNames;
        meshNames.reserve(scene->mNumMeshes);

        for(size_t i = 0; i < scene->mNumMeshes; i++)
        {
            auto& name = scene->mMeshes[i]->mName;
            meshNames.push_back(convert<std::string>(name));
        }

        if(ImguiUtils::drawListCombo("Mesh Name", _meshIndex, meshNames))
        {
            changed = true;
        }
        if(_meshIndex < 0 || _meshIndex >= meshNames.size())
        {
            return unexpected{"invalid mesh index"};
        }
        auto& meshName = meshNames[_meshIndex];

        for(size_t i = 0; i < scene->mNumMeshes; i++)
        {
            auto& m = scene->mMeshes[i];
            if(convert<std::string_view>(m->mName) == meshName)
            {
                mesh = m;
                return true;
            }
        }
        return unexpected{"selected mesh not found in scene"};
    }
}
