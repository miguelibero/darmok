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
#include <darmok/app.hpp>
#include <darmok/camera.hpp>
#include <darmok/light.hpp>
#include <darmok/render_forward.hpp>
#include <darmok/scene.hpp>
#include <darmok/shape.hpp>
#include <darmok/transform.hpp>
#include <darmok-editor/IconsMaterialDesign.h>

#include <imgui_stdlib.h>
#include <format>
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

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
            case AssetType::SkeletalAnimator:
                return ICON_MD_DIRECTIONS_RUN;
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

        AssetDrawState drawAsset(const char* label, bool selected, AssetType type, bool editable)
        {
            AssetDrawState state;
            const ImVec2 size = getAssetSize();
            ImFont* iconFont = getSymbolsFont();
            const char* icon = getAssetTypeIcon(type);

            const float labelHeight = ImGui::GetTextLineHeight();
            const float spacing = ImGui::GetStyle().ItemSpacing.y;

            const ImVec2 totalSize(size.x, size.y + spacing + labelHeight);
            const ImVec2 pos = ImGui::GetCursorScreenPos();

            static std::string renameBuffer;
            auto storage = ImGui::GetStateStorage();
            const auto renameId = ImGui::GetID("asset-rename");
            const auto renameFocusId = ImGui::GetID("asset-rename-focus");
            const auto deleteConfirmId = ImGui::GetID("asset-delete-confirm");
            if (editable && storage->GetBool(renameId, false))
            {
                state.renamedLabel = renameBuffer;
            }

            bool hovered = false;
            if (state.renamedLabel)
            {
                ImGui::Dummy(size);
                hovered = ImGui::IsItemHovered();
            }
            else
            {
                if (ImGui::InvisibleButton("asset", totalSize))
                {
                    state.action = AssetDrawState::Action::Click;
                }
                hovered = ImGui::IsItemHovered();
                auto requestDelete = [&state, storage, deleteConfirmId, type]()
                {
                    if (type == AssetType::Folder)
                    {
                        storage->SetBool(deleteConfirmId, true);
                    }
                    else
                    {
                        state.action = AssetDrawState::Action::Delete;
                    }
                };
                if (editable && selected && ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Delete))
                {
                    requestDelete();
                }
                std::optional<Finally<>> itemPopup;
                if (editable)
                {
                    itemPopup = ImguiUtils::beginPopupContextItem();
                }
                if (itemPopup)
                {
                    if (ImGui::MenuItem("Rename"))
                    {
                        storage->SetBool(renameId, true);
                        storage->SetBool(renameFocusId, true);
                        renameBuffer = label;
                        state.renamedLabel = renameBuffer;
                    }
                    if (ImGui::MenuItem("Delete"))
                    {
                        requestDelete();
                    }
                }
                if (storage->GetBool(deleteConfirmId, false))
                {
                    storage->SetBool(deleteConfirmId, false);
                    ImGui::OpenPopup("Delete Folder");
                }
                if (ImGui::BeginPopupModal("Delete Folder", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
                {
                    ImGui::Text("Delete folder \"%s\" and all the assets inside it?", label);
                    if (ImGui::Button("Delete"))
                    {
                        state.action = AssetDrawState::Action::Delete;
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Cancel"))
                    {
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::EndPopup();
                }
            }

            ImDrawList* drawList = ImGui::GetWindowDrawList();

            const ImU32 borderColor = selected
                                          ? IM_COL32(80, 150, 255, 255)
                                      : hovered
                                          ? IM_COL32(160, 160, 160, 255)
                                          : IM_COL32(80, 80, 80, 255);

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

            if (state.renamedLabel)
            {
                ImGui::SetNextItemWidth(size.x);
                if (storage->GetBool(renameFocusId, false))
                {
                    ImGui::SetKeyboardFocusHere();
                    storage->SetBool(renameFocusId, false);
                }
                auto entered = ImGui::InputText("##rename", &renameBuffer, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
                state.renamedLabel = renameBuffer;
                if (entered)
                {
                    state.action = AssetDrawState::Action::Rename;
                    storage->SetBool(renameId, false);
                }
                else if (ImGui::IsItemDeactivated() || ImGui::IsKeyPressed(ImGuiKey_Escape))
                {
                    state.renamedLabel.reset();
                    storage->SetBool(renameId, false);
                }
                return state;
            }

            const ImVec2 labelSize = ImGui::CalcTextSize(label);

            const ImVec2 labelPos(
                pos.x + (size.x - labelSize.x) * 0.5f,
                pos.y + size.y + spacing);

            drawList->AddText(
                labelPos,
                ImGui::GetColorU32(ImGuiCol_Text),
                label);

            return state;
        }

        void drawReferenceInput(const char* label, std::string& value) noexcept
        {
            ImVec4 bg = ImGui::GetStyle().Colors[ImGuiCol_FrameBg];
            bg.w *= 0.5f;
            ImGui::PushStyleColor(ImGuiCol_FrameBg, bg);
            ImGui::InputText(label, &value, ImGuiInputTextFlags_ReadOnly);
            ImGui::PopStyleColor();
        }

        std::optional<std::string> acceptAssetDragDrop(const std::string& dragType) noexcept
        {
            if(const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(dragType.c_str()))
            {
                std::string::size_type len = payload->DataSize / sizeof(std::string::value_type);
                return std::string{static_cast<const char*>(payload->Data), len};
            }
            return std::nullopt;
        }

        static std::optional<std::string> _visitedAsset;

        std::optional<std::string> consumeVisitedAsset() noexcept
        {
            auto result = std::move(_visitedAsset);
            _visitedAsset.reset();
            return result;
        }

        ReferenceInputAction handleAssetReferenceInput(std::string& assetPath, const char* dragType)
        {
            if(ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0))
            {
                if(!assetPath.empty())
                {
                    _visitedAsset = assetPath;
                }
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
                    if(auto result = acceptAssetDragDrop(dragTypePart))
                    {
                        assetPath = *result;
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

        ReferenceInputAction drawProgramReferenceInput(const char* label, ProgramRef& ref, const glm::vec2& maxSize)
        {
            auto action = ReferenceInputAction::None;
            StandardProgramLoader::Type standardType = StandardProgramLoader::Type::StandardProgram_Type_Forward;
            if(drawEnumCombo("Standard Program", standardType))
            {
                action = ReferenceInputAction::Changed;
                ref.standardType = standardType;
                ref.assetPath.clear();
            }
            drawReferenceInput(label, ref.assetPath);
            auto refAction = handleAssetReferenceInput(ref.assetPath, "PROGRAM");
            if(refAction == ReferenceInputAction::Changed)
            {
                action = ReferenceInputAction::Changed;
                ref.standardType = std::nullopt;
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

        ReferenceInputAction drawEntityReferenceInput(const char* label, EntityId& entity, OptionalRef<const ConstSceneDefinitionWrapper> sceneDef) noexcept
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

        ReferenceInputAction drawProtobufEntityReferenceInput(const char* label, const FieldDescriptor& field, Message& msg, OptionalRef<const ConstSceneDefinitionWrapper> sceneDef) noexcept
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

        ReferenceInputAction drawProtobufEntityReferenceInput(const char* label, const char* fieldName, Message& msg, OptionalRef<const ConstSceneDefinitionWrapper> sceneDef) noexcept
        {
            auto field = msg.GetDescriptor()->FindFieldByName(fieldName);
            if(!field)
            {
                return ReferenceInputAction::None;
            }
            return drawProtobufEntityReferenceInput(label, *field, msg, sceneDef);
        }

        std::optional<Finally<>> beginMenu(const char* label, bool enabled) noexcept
        {
            if (ImGui::BeginMenu(label, enabled))
            {
                return Finally{ImGui::EndMenu};
            }
            return std::nullopt;
        }

        std::optional<Finally<>> beginPopupContextItem(const char* strId, ImGuiPopupFlags flags) noexcept
        {
            if (ImGui::BeginPopupContextItem(strId, flags))
            {
                return Finally{ImGui::EndPopup};
            }
            return std::nullopt;
        }

        Finally<> beginDisabled(bool disabled) noexcept
        {
            ImGui::BeginDisabled(disabled);
            return Finally{ImGui::EndDisabled};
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
            default:
                return false;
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
                const auto* enumDesc = field.enum_type();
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
                drawTexture(*tex, size, true);
            }
        }

        void drawTexture(const Texture& tex, const glm::uvec2& size, bool buffer) noexcept
        {
            ImTextureRef texRef{tex.getHandle().get().idx};
            auto fsize = size == glm::uvec2{0} ? tex.getSize() : size;
            auto imsize = convert<ImVec2>(fsize);
            ImVec2 uv0{0.F, 0.F};
            ImVec2 uv1{1.F, 1.F};
            if(buffer && bgfx::getCaps()->originBottomLeft)
            {
                std::swap(uv0.y, uv1.y);
            }
            ImGui::Image(texRef, imsize, uv0, uv1);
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

        std::optional<Finally<>> beginPopup(const char* name, ImGuiWindowFlags flags, const ImVec2& size) noexcept
        {
            // io.DisplaySize is in framebuffer pixels, ImGui coordinates are not
            const auto& io = ImGui::GetIO();
            const ImVec2 center{
                io.DisplaySize.x / io.DisplayFramebufferScale.x * 0.5f,
                io.DisplaySize.y / io.DisplayFramebufferScale.y * 0.5f
            };

            ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));

            ImGui::SetNextWindowSize(size, ImGuiCond_Always);

            if(!ImGui::BeginPopupModal(name, nullptr, flags))
            {
                return std::nullopt;
            }
            return Finally{ImGui::EndPopup};
        }

        ConfirmPopupAction drawConfirmPopup(const char* title, const char* text) noexcept
        {
            auto action = ConfirmPopupAction::None;

            if(auto popup = beginPopup(title))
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

            }
            return action;
        }

        bool drawErrorPopup(const char* title, const char* text) noexcept
        {
            if(auto popup = beginPopup(title))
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
                return result;
            }
            return false;
        }

        bool drawProgressPopup(const char* title, const char* text, float fraction) noexcept
        {
            if(auto popup = beginPopup(title))
            {
                ImGui::TextUnformatted(text);
                ImGui::ProgressBar(fraction, ImVec2{300.F, 0.F});
                return fraction >= 1.0F;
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

        namespace InputEditorUtils
        {
            static const std::vector<std::string> inputEventKinds = { "Keyboard", "Mouse", "Gamepad Button", "Gamepad Stick" };
            static const std::vector<std::string> inputDirKinds = { "Mouse", "Gamepad", "Event" };

            bool drawKeyboardModifiers(protobuf::Keyboard::InputEvent& ev) noexcept
            {
                static const std::pair<protobuf::Keyboard::Modifier, const char*> mods[] =
                {
                    { protobuf::Keyboard::ModifierAlt, "Alt" },
                    { protobuf::Keyboard::ModifierCtrl, "Ctrl" },
                    { protobuf::Keyboard::ModifierShift, "Shift" },
                    { protobuf::Keyboard::ModifierMeta, "Meta" },
                };
                auto changed = false;
                for (auto& [mod, name] : mods)
                {
                    auto& list = *ev.mutable_modifiers();
                    auto itr = std::find(list.begin(), list.end(), mod);
                    auto active = itr != list.end();
                    if (ImGui::Checkbox(name, &active))
                    {
                        if (active)
                        {
                            ev.add_modifiers(mod);
                        }
                        else
                        {
                            list.erase(itr);
                        }
                        changed = true;
                    }
                    ImGui::SameLine();
                }
                ImGui::NewLine();
                return changed;
            }

            bool drawInputEvent(protobuf::InputEvent& ev) noexcept
            {
                auto changed = false;
                size_t kind = 0;
                if (ev.has_mouse())
                {
                    kind = 1;
                }
                else if (ev.has_gamepad())
                {
                    kind = 2;
                }
                else if (ev.has_gamepad_stick())
                {
                    kind = 3;
                }
                if (drawListCombo("Kind", kind, inputEventKinds))
                {
                    ev.clear_event();
                    switch (kind)
                    {
                    case 0: ev.mutable_keyboard(); break;
                    case 1: ev.mutable_mouse(); break;
                    case 2: ev.mutable_gamepad(); break;
                    case 3: ev.mutable_gamepad_stick(); break;
                    }
                    changed = true;
                }
                if (ev.has_keyboard())
                {
                    auto& kb = *ev.mutable_keyboard();
                    changed |= drawProtobufEnumInput("Key", "key", kb);
                    changed |= drawKeyboardModifiers(kb);
                }
                else if (ev.has_mouse())
                {
                    auto& mouse = *ev.mutable_mouse();
                    changed |= drawProtobufEnumInput("Button", "button", mouse);
                    changed |= drawProtobufInput("Click", "click", mouse);
                }
                else if (ev.has_gamepad())
                {
                    auto& pad = *ev.mutable_gamepad();
                    changed |= drawProtobufEnumInput("Button", "button", pad);
                    changed |= drawProtobufInput("Gamepad", "gamepad", pad);
                }
                else if (ev.has_gamepad_stick())
                {
                    auto& stick = *ev.mutable_gamepad_stick();
                    changed |= drawProtobufEnumInput("Stick", "stick", stick);
                    changed |= drawProtobufEnumInput("Direction", "dir", stick);
                    changed |= drawProtobufInput("Gamepad", "gamepad", stick);
                }
                return changed;
            }

            bool drawInputDir(protobuf::InputDir& dir) noexcept
            {
                auto changed = false;
                size_t kind = 0;
                if (dir.has_gamepad())
                {
                    kind = 1;
                }
                else if (dir.has_event())
                {
                    kind = 2;
                }
                if (drawListCombo("Kind", kind, inputDirKinds))
                {
                    dir.clear_dir();
                    switch (kind)
                    {
                    case 0: dir.mutable_mouse(); break;
                    case 1: dir.mutable_gamepad(); break;
                    case 2: dir.mutable_event(); break;
                    }
                    changed = true;
                }
                if (dir.has_mouse())
                {
                    auto& mouse = *dir.mutable_mouse();
                    changed |= drawProtobufEnumInput("Analog", "analog", mouse);
                    changed |= drawProtobufEnumInput("Direction", "type", mouse);
                }
                else if (dir.has_gamepad())
                {
                    auto& pad = *dir.mutable_gamepad();
                    changed |= drawProtobufEnumInput("Stick", "stick", pad);
                    changed |= drawProtobufEnumInput("Direction", "type", pad);
                    changed |= drawProtobufInput("Gamepad", "gamepad", pad);
                }
                else if (dir.has_event())
                {
                    changed |= drawInputEvent(*dir.mutable_event());
                }
                return changed;
            }

            template<typename T, typename F>
            bool drawRepeatedList(const char* label, google::protobuf::RepeatedPtrField<T>& items, F&& drawItem) noexcept
            {
                auto changed = false;
                ImGui::PushID(label);
                ImGui::SeparatorText(label);
                int removeIdx = -1;
                for (int i = 0; i < items.size(); ++i)
                {
                    ImGui::PushID(i);
                    ImGui::BeginGroup();
                    if (drawItem(*items.Mutable(i)))
                    {
                        changed = true;
                    }
                    if (ImGui::SmallButton("Remove"))
                    {
                        removeIdx = i;
                    }
                    ImGui::EndGroup();
                    ImGui::Separator();
                    ImGui::PopID();
                }
                if (removeIdx >= 0)
                {
                    items.DeleteSubrange(removeIdx, 1);
                    changed = true;
                }
                if (ImGui::SmallButton("Add"))
                {
                    items.Add();
                    changed = true;
                }
                ImGui::PopID();
                return changed;
            }
        }

        bool drawInputEvents(const char* label, google::protobuf::RepeatedPtrField<protobuf::InputEvent>& events) noexcept
        {
            return InputEditorUtils::drawRepeatedList(label, events, [](auto& ev) { return InputEditorUtils::drawInputEvent(ev); });
        }

        bool drawInputDirs(const char* label, google::protobuf::RepeatedPtrField<protobuf::InputDir>& dirs) noexcept
        {
            return InputEditorUtils::drawRepeatedList(label, dirs, [](auto& dir) { return InputEditorUtils::drawInputDir(dir); });
        }

        const float frameIndent = 10.f;

        std::optional<Finally<>> beginFrame(const char* name) noexcept
        {
            ImGui::PushID(name);
            auto result = ImGui::CollapsingHeader(name, ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed | ImGuiTreeNodeFlags_SpanAvailWidth);
            if (!result)
            {
                ImGui::PopID();
                return std::nullopt;
            }

            ImGui::Indent(frameIndent);
            return Finally{[]()
            {
                ImGui::Unindent(frameIndent);
                ImGui::PopID();
            }};
        }
    } // namespace ImguiUtils    
   
    expected<std::shared_ptr<protobuf::Program>, std::string> ProgramRef::loadDefinition(IProgramFromDefinitionLoader& loader) const noexcept
    {
        if(standardType)
        {
            return StandardProgramLoader::loadDefinition(*standardType);
        }
        else if(!assetPath.empty())
        {
            return loader.loadDefinition(assetPath);
        }
        return unexpected{"empty ref"};
    }

    expected<bgfx::VertexLayout, std::string> ProgramRef::getVertexLayout(IProgramFromDefinitionLoader& loader) const noexcept
    {
        auto result = loadDefinition(loader);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        auto prog = result.value();
        if(!prog)
        {
            return unexpected{"failed to load program definition"};
        }
        return ConstVertexLayoutWrapper{result.value()->varying().vertex()}.getBgfx();
    };

    ScenePreview::ScenePreview(std::string title, const glm::uvec2& contentSize) noexcept
        : _title{ std::move(title) }
        , _contentSize{ contentSize }
        , _camEntity{ entt::null }
        , _center{ 0.F }
        , _radius{ 1.F }
        , _pitchYaw{glm::radians(glm::vec2{25.F, 35.F})}
        , _active{ false }
    {
    }

    ScenePreview::~ScenePreview() noexcept = default;

    expected<void, std::string> ScenePreview::init(IScenePreviewDelegate& delegate) noexcept
    {
        _delegate = delegate;
        return {};
    }

    OptionalRef<IAssetContext> ScenePreview::getAssets() noexcept
    {
        if (!_delegate)
        {
            return nullptr;
        }
        return _delegate->getAssetContext();
    }

    expected<void, std::string> ScenePreview::shutdown() noexcept
    {
        _active = false;
        _cam.reset();
        _camEntity = entt::null;
        auto scene = std::move(_scene);
        _scene.reset();
        auto delegate = _delegate;
        _delegate.reset();
        if (scene && delegate)
        {
            return delegate->removePreviewScene(scene);
        }
        return {};
    }

    expected<void, std::string> ScenePreview::ensureScene() noexcept
    {
        if (_scene)
        {
            return {};
        }
        if (!_delegate)
        {
            return unexpected<std::string>{ "scene preview not initialized" };
        }
        std::shared_ptr<Scene> scene;
        DARMOK_TRY_VALUE(scene, _delegate->addPreviewScene());

        _camEntity = scene->createEntity();
        scene->addComponent<Transform>(_camEntity).setName("Preview Camera");
        auto& cam = scene->addComponent<Camera>(_camEntity);
        cam.setPerspective(_fovy, 0.01F, 1000.F);
        cam.setEnabled(_active);
        DARMOK_TRY(cam.addComponent<LightingRenderComponent>());
        DARMOK_TRY(cam.addComponent<ForwardRenderer>());

        auto lightEntity = scene->createEntity();
        scene->addComponent<Transform>(lightEntity)
            .setPosition(glm::vec3{ 1.F, 2.F, -1.F })
            .lookAt(glm::vec3{ 0.F })
            .setName("Preview Light");
        scene->addComponent<DirectionalLight>(lightEntity, 1.F);
        scene->addComponent<AmbientLight>(lightEntity, 0.3F);

        _scene = std::move(scene);
        _cam = cam;
        updateCamera();
        _delegate->requestRenderReset();
        return {};
    }

    Scene& ScenePreview::getScene() noexcept
    {
        return *_scene;
    }

    const Scene& ScenePreview::getScene() const noexcept
    {
        return *_scene;
    }

    bool ScenePreview::hasScene() const noexcept
    {
        return _scene != nullptr;
    }

    void ScenePreview::setBounds(const BoundingBox& bounds) noexcept
    {
        _center = (bounds.min + bounds.max) * 0.5F;
        _radius = glm::length(bounds.max - bounds.min) * 0.5F;
        if (_radius <= 0.F)
        {
            _radius = 1.F;
        }
        updateCamera();
    }

    void ScenePreview::setActive(bool active) noexcept
    {
        _active = active;
        if (_cam)
        {
            _cam->setEnabled(active);
        }
    }

    bool ScenePreview::isActive() const noexcept
    {
        return _active;
    }

    void ScenePreview::updateCamera() noexcept
    {
        if (!_scene || _camEntity == entt::null)
        {
            return;
        }
        auto trans = _scene->getComponent<Transform>(_camEntity);
        if (!trans)
        {
            return;
        }

        glm::quat pitch = glm::angleAxis(_pitchYaw.x, glm::vec3(1, 0, 0));
        glm::quat yaw = glm::angleAxis(_pitchYaw.y, glm::vec3(0, 1, 0));
        glm::vec3 dir = yaw * pitch * glm::vec3(0, 0, -1);

        auto distance = 1.1F * _radius / std::sin(_fovy * 0.5F);
        trans->setPosition(_center + dir * distance).lookAt(_center);
    }

    expected<void, std::string> ScenePreview::draw() noexcept
    {
        if (!_active || !_cam)
        {
            return {};
        }
        if (auto frame = ImguiUtils::beginFrame(_title.c_str()))
        {
            return drawContent();
        }
        return {};
    }

    expected<void, std::string> ScenePreview::drawContent() noexcept
    {
        auto avail = ImguiUtils::getAvailableContentRegion();
        auto resizeResult = _cam->setRenderOutputSize(_contentSize);
        if (!resizeResult)
        {
            return unexpected{ std::move(resizeResult).error() };
        }
        if (*resizeResult)
        {
            _delegate->requestRenderReset();
        }

        auto output = _cam->getRenderOutput();
        if (!output || !output->getTexture())
        {
            ImGui::Dummy(convert<ImVec2>(_contentSize));
            return {};
        }
        ImguiUtils::drawBuffer(*output, _contentSize);
        if (ImGui::IsItemHovered() && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
        {
            auto delta = ImGui::GetIO().MouseDelta;
            _pitchYaw += glm::vec2(delta.y, -delta.x) * _dragSpeed;
            auto limit = glm::half_pi<float>() - 0.05F;
            _pitchYaw.x = std::clamp(_pitchYaw.x, -limit, limit);
            updateCamera();
        }
        return {};
    }
}
