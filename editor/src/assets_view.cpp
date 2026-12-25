#include <darmok-editor/assets_view.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/data.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/program.hpp>
#include <darmok/mesh.hpp>
#include <darmok/texture.hpp>
#include <darmok/material.hpp>
#include <darmok/skeleton.hpp>
#include <darmok/text_freetype.hpp>

#include <imgui.h>
#include <imgui_stdlib.h>
#include <format>
#include <algorithm>
#include <vector>

namespace darmok::editor
{
    expected<void, std::string> EditorAssetsView::init(const ConstSceneDefinitionWrapper& scene, IEditorAssetsViewDelegate& delegate) noexcept
    {
        _scene = scene;
        _delegate = delegate;

        addAsset<Program::Source>("program", AssetType::Program);
        addAsset<Program::Definition>("program", AssetType::Program);
        addAsset<Texture::Source>("texture", AssetType::Texture);
        addAsset<Texture::Definition>("texture", AssetType::Texture);
        addAsset<Mesh::Source>("mesh", AssetType::Mesh);
        addAsset<Mesh::Definition>("mesh", AssetType::Mesh);
        addAsset<Material::Definition>("material", AssetType::Material);
        addAsset<Armature::Definition>("armature", AssetType::Armature);
        addAsset<SkeletalAnimator::Definition>("skeletal_animator", AssetType::SkeletalAnimator);
        addAsset<protobuf::FreetypeFont>("freetype_font", AssetType::FreetypeFont);
        addAsset<protobuf::Scene>("scene", AssetType::Scene);
        return {};
    }

    const std::string& EditorAssetsView::getWindowName() noexcept
    {
		static const std::string name = "###Assets";
        return name;
    }

    expected<void, std::string> EditorAssetsView::shutdown() noexcept
    {
        _delegate.reset();
        _assetNames.clear();
        _assetTypes.clear();
        return {};
    }

    void EditorAssetsView::focus() noexcept
    {
        ImGui::SetWindowFocus(getWindowName().c_str());
    }

    expected<bool, std::string> EditorAssetsView::render() noexcept
    {
        static const ImVec2 cellPadding{ 10.0f, 10.0f };
        if (!_scene)
        {
            return unexpected<std::string>{ "scene not loaded" };
        }
        expected<bool, std::string> result = false;
        std::string title{ "Assets" };
        if (!_currentPath.empty())
        {
            title += " - " + _currentPath.string();
        }

        title += getWindowName();

        std::optional<std::filesystem::path> selectedPath;
        if (_delegate)
        {
            selectedPath = _delegate->getSelectedAssetPath();
        }

        int i = 0;
        auto filter = StringUtils::toLower(_filter);
        auto matchesFilter = [&filter](const std::filesystem::path& path)
        {
            return filter.empty() || StringUtils::toLower(path.filename().string()).find(filter) != std::string::npos;
        };
        auto drawItem = [this, &i, &selectedPath, &result](const std::filesystem::path& path, OptionalRef<const google::protobuf::Any> asset, bool editable = true)
        {
            ImGui::PushID(i);
            ImGui::TableNextColumn();
            auto selected = selectedPath == path;
            if (!asset)
            {
                result = drawFolder(path, selected, editable);
            }
            else
            {
                result = drawAsset(*asset, path, selected);
            }
            ImGui::PopID();
            ++i;
        };

        if (ImGui::Begin(title.c_str()))
        {
            {
                static const std::vector<std::pair<std::optional<AssetType>, const char*>> typeOptions
                {
                    { std::nullopt, "All types" },
                    { AssetType::Program, "Program" },
                    { AssetType::Texture, "Texture" },
                    { AssetType::Mesh, "Mesh" },
                    { AssetType::Material, "Material" },
                    { AssetType::Armature, "Armature" },
                    { AssetType::SkeletalAnimator, "Skeletal Animator" },
                    { AssetType::FreetypeFont, "Freetype Font" },
                    { AssetType::Scene, "Scene" },
                };
                const float comboWidth = 160.0f;
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - comboWidth - ImGui::GetStyle().ItemSpacing.x);
                if (ImGui::InputTextWithHint("##filter", "Filter assets...", &_filter))
                {
                    filter = StringUtils::toLower(_filter);
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(comboWidth);
                auto current = std::find_if(typeOptions.begin(), typeOptions.end(), [this](auto& o) { return o.first == _typeFilter; });
                if (ImGui::BeginCombo("##typeFilter", current != typeOptions.end() ? current->second : typeOptions[0].second))
                {
                    for (auto& [type, label] : typeOptions)
                    {
                        if (ImGui::Selectable(label, type == _typeFilter))
                        {
                            _typeFilter = type;
                        }
                    }
                    ImGui::EndCombo();
                }
            }
            auto winSize = ImGui::GetWindowSize();
            float colWidth = ImguiUtils::getAssetSize().x + (2 * cellPadding.x);
            int cols = winSize.x / colWidth;
            if (cols > 0)
            {
                ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, cellPadding);
                ImGui::BeginTable("main", cols);
                if (!_currentPath.empty() && filter.empty())
                {
                    drawItem("..", nullptr, false);
                }
                if (result)
                {
                    for(auto [path, asset] : _scene->getAssets(_currentPath))
                    {
                        if (!matchesFilter(path))
                        {
                            continue;
                        }
                        if (_typeFilter && asset && getAssetType(*asset) != *_typeFilter)
                        {
                            continue;
                        }
                        drawItem(path, asset);
                        if (!result || *result)
                        {
                            break;
                        }
                    }
                }
                ImGui::TableNextColumn();
                ImGui::EndTable();
                ImGui::PopStyleVar();
            }
        }
        ImGui::End();
        return result;
    }

    expected<bool, std::string> EditorAssetsView::drawFolder(const std::filesystem::path& path, bool selected, bool editable) noexcept
    {
        std::string name = path.filename().string();
        auto selectionChanged = false;
        auto state = ImguiUtils::drawAsset(name.c_str(), selected, AssetType::Folder, editable);
        if (state.action == ImguiUtils::AssetDrawState::Action::Click)
        {
            selected = !selected;
            selectionChanged = true;
        }
        if (state.action == ImguiUtils::AssetDrawState::Action::Delete)
        {
            auto folderPath = (_currentPath / path).lexically_normal();
            for (auto& assetPath : _scene->getFolderAssetPaths(folderPath))
            {
                auto asset = _scene->getAsset(assetPath);
                if (!asset)
                {
                    continue;
                }
                auto result = _delegate->deleteAsset(assetPath, getAssetType(*asset));
                if (!result)
                {
                    return prefixError("deleting folder", result.error());
                }
            }
            return true;
        }
        if (state.action == ImguiUtils::AssetDrawState::Action::Rename && state.renamedLabel)
        {
            auto folderPath = (_currentPath / path).lexically_normal();
            auto newFilename = std::filesystem::path{ *state.renamedLabel };
            if (newFilename.empty() || newFilename == folderPath.filename())
            {
                return false;
            }
            auto result = _delegate->changeAssetPath(folderPath, (folderPath.parent_path() / newFilename).lexically_normal());
            if (!result)
            {
                return prefixError("renaming folder", result.error());
            }
            return true;
        }
        if (state.renamedLabel)
        {
            return false;
        }
        if (selectionChanged && selected)
        {
            _delegate->onAssetPathSelected(path);
        }
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            _currentPath = (_currentPath / path).lexically_normal();
            if(_currentPath == ".")
            {
                _currentPath.clear();
			}
            _delegate->onAssetFolderEntered(_currentPath);
        }
        expected<bool, std::string> result = false;
        if(ImGui::BeginDragDropTarget())
        {
            for(auto [typeId, assetName] : _assetNames)
            {
                if(auto assetPathStr = ImguiUtils::acceptAssetDragDrop(StringUtils::toUpper(assetName)))
                {
                    std::filesystem::path assetPath{*assetPathStr};
                    auto newPath = (_currentPath / path / assetPath.filename()).lexically_normal();
                    auto changeResult = _delegate->changeAssetPath(assetPath, newPath);
                    if (!changeResult)
                    {
                        result = prefixError("changing asset path", changeResult.error());
                    }
                    else
                    {
                        result = true;
                    }
                }
            }
            ImGui::EndDragDropTarget();
        }
        return result;
    }

    AssetType EditorAssetsView::getAssetType(const google::protobuf::Any& asset) const noexcept
    {
        auto typeId = protobuf::getTypeId(asset);
        auto itr = _assetTypes.find(typeId);
        if(itr != _assetTypes.end())
        {
            return itr->second;
        }
        return AssetType::Unknown;
    }

    expected<bool, std::string> EditorAssetsView::drawAsset(const google::protobuf::Any& asset, const std::filesystem::path& path, bool selected) noexcept
    {
        std::string name = path.filename().string();
        auto selectionChanged = false;
        auto assetType = getAssetType(asset);
        auto state = ImguiUtils::drawAsset(name.c_str(), selected, assetType, true);
        if (state.action == ImguiUtils::AssetDrawState::Action::Click)
        {
            selected = !selected;
            selectionChanged = true;
        }
        if (state.action == ImguiUtils::AssetDrawState::Action::Delete)
        {
            auto result = _delegate->deleteAsset(path, assetType);
            if (!result)
            {
                return prefixError("deleting asset", result.error());
            }
            return true;
        }
        if (state.action == ImguiUtils::AssetDrawState::Action::Rename && state.renamedLabel)
        {
            auto newFilename = std::filesystem::path{ *state.renamedLabel };
            if (newFilename.empty() || newFilename == path.filename())
            {
                return false;
            }
            auto newPath = (path.parent_path() / newFilename).lexically_normal();
            auto result = _delegate->changeAssetPath(path, newPath);
            if (!result)
            {
                return prefixError("renaming asset", result.error());
            }
            return true;
        }
		auto dragType = getAssetDragType(protobuf::getTypeId(asset));
        if (dragType && !state.renamedLabel && ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
        {
            if (!path.empty())
            {
				auto pathStr = path.string();
                auto accepted = ImGui::SetDragDropPayload(dragType->c_str(), pathStr.c_str(), sizeof(std::string::value_type) * pathStr.size());
                ImguiUtils::drawAsset(name.c_str(), accepted, assetType);
            }
            ImGui::EndDragDropSource();
        }
        if (selectionChanged && selected)
        {
			_delegate->onAssetPathSelected(path);
        }
        return false;
    }

    std::optional<std::string> EditorAssetsView::getAssetTypeName(uint32_t assetType) const noexcept
    {
        auto itr = _assetNames.find(assetType);
        if (itr != _assetNames.end())
        {
            return itr->second;
        }
        return std::nullopt;
    }

    std::filesystem::path EditorAssetsView::getNewAssetPath(const Message& asset) noexcept
    {
        auto path = _currentPath;
        auto name = getAssetTypeName(protobuf::getTypeId(asset)).value_or("asset");
        path = path / name;
        return path.lexically_normal();
    }

    std::optional<std::string> EditorAssetsView::getAssetDragType(uint32_t assetType) const noexcept
    {
        if (auto name = getAssetTypeName(assetType))
        {
            return StringUtils::toUpper(*name);
        }
        return std::nullopt;
    }
}
