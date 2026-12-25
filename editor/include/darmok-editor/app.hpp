#pragma once

#include <darmok/app.hpp>
#include <darmok/imgui.hpp>
#include <darmok/window.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok-editor/project.hpp>
#include <darmok-editor/scene_view.hpp>
#include <darmok-editor/player_view.hpp>
#include <darmok-editor/inspector.hpp>
#include <darmok-editor/assets_view.hpp>
#include <darmok-editor/tree_view.hpp>
#include <darmok-editor/asset_fwd.hpp>
#include <darmok-editor/utils.hpp>

#include <imgui.h>

namespace darmok
{
    class Scene;
    class ImguiAppComponent;
    class Camera;
    class Transform;
    struct Material;
    class ProgramDefinition;

    namespace protobuf
    {
        class Transform;
    }
}

namespace darmok::editor
{
    enum class EditorAppMainMenuSection
    {
        File,
        Edit,
        AddAsset,
        AddSceneComponent,
        AddEntityComponent,
        AddCameraComponent,
        Help,
        Main,
    };

    class EditorApp;

    class IEditorAppComponent
    {
    public:
        virtual ~IEditorAppComponent() = default;
        using MainMenuSection = EditorAppMainMenuSection;
        virtual expected<void, std::string> renderMainMenu(MainMenuSection section) noexcept { return {}; };
        virtual expected<void, std::string> init(EditorApp& app) noexcept { return {}; };
        virtual expected<void, std::string> shutdown() noexcept { return {}; };
        virtual expected<void, std::string> render() noexcept { return {}; };
        virtual expected<void, std::string> update(float deltaTime) noexcept { return {}; };
    };

    class EditorApp final : 
        public IAppDelegate, public IImguiRenderer,
        IEditorAssetsViewDelegate, IEditorTreeViewDelegate,
        IEditorSceneViewDelegate, public IScenePreviewDelegate
    {
    public:
        using MainMenuSection = EditorAppMainMenuSection;

		EditorApp(App& app) noexcept;
        ~EditorApp() noexcept;

        static constexpr const char* entityDragType = EditorTreeView::entityDragType;

        // IAppDelegate
        expected<int32_t, std::string> setup(const CmdArgs& args) noexcept override;
        expected<void, std::string> init() noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> update(float deltaTime) noexcept override;

        // IImguiRenderer
        expected<void, std::string> imguiSetup() noexcept override;
        expected<void, std::string> imguiRender() noexcept override;

        EditorProject& getProject() noexcept;
        const EditorProject& getProject() const noexcept;
        const EditorInspectorView& getInspectorView() const noexcept;
        EditorInspectorView& getInspectorView() noexcept;
        const EditorSceneView& getSceneView() const noexcept;
        EditorSceneView& getSceneView() noexcept;

        AssetContext& getAssets() noexcept;
        const AssetContext& getAssets() const noexcept;

        template<typename T>
        std::optional<std::string> getAssetDragType() const noexcept
        {
            return _assetsView.getAssetDragType(protobuf::getTypeId<T>());
        }

        bool drawFileInput(const char* label, std::filesystem::path& path, FileDialogOptions options) noexcept;

        expected<void, std::string> addComponent(std::unique_ptr<IEditorAppComponent> comp) noexcept;

        template<typename T, typename... A>
        expected<std::reference_wrapper<T>, std::string> addComponent(A&&... args)
        {
            auto ptr = std::make_unique<T>(std::forward<A>(args)...);
            auto& ref = *ptr;
            auto result = addComponent(std::move(ptr));
            if (!result)
            {
                return unexpected{ std::move(result).error() };
            }
            return std::ref(ref);
        }

        template <typename T, typename Def = T::Definition>
        expected<bool, std::string> drawAssetComponentMenu(const char* name, const Def& asset = T::createDefinition()) noexcept
        {
            if(ImGui::MenuItem(name))
            {
                auto path = _assetsView.getNewAssetPath(asset);
                auto result = _proj.addAsset<T>(path, asset);
                if (!result)
                {
                    return unexpected{std::move(result).error()};
                }
                return true;
            }
            return false;
        }

        template<typename T, typename Def = T::Definition>
        expected<bool, std::string> drawSceneComponentMenu(const char* name, const Def& def = T::createDefinition()) noexcept
        {
            ImGui::BeginDisabled(!canAddSceneComponent(protobuf::getTypeId<Def>()));
            expected<bool, std::string> result{ false };
            if (ImGui::MenuItem(name))
            {
                result = _proj.updateSceneComponent<T, Def>(def).transform([](){ return true; });
            }
            ImGui::EndDisabled();
            return result;
        }

        template<typename T, typename Def = T::Definition>
        expected<bool, std::string> drawEntityComponentMenu(const char* name, const Def& def = T::createDefinition()) noexcept
        {
            ImGui::BeginDisabled(!canAddEntityComponent(protobuf::getTypeId<Def>()));
            expected<bool, std::string> result{ false };
            if (ImGui::MenuItem(name))
            {
                auto entity = _inspectorView.getSelectedEntity();
                result = _proj.updateEntityComponent<T, Def>(entity, def).transform([](){ return true; });
            }
            ImGui::EndDisabled();
            return result;
        }

        template<typename T, typename Def = T::Definition>
        expected<bool, std::string> drawCameraComponentMenu(const char* name, const Def& def = T::createDefinition()) noexcept
        {
            ImGui::BeginDisabled(!canAddCameraComponent(protobuf::getTypeId<Def>()));
            expected<bool, std::string> result{ false };
            if (ImGui::MenuItem(name))
            {
                auto entity = _inspectorView.getSelectedEntity();
                result = _proj.updateCameraComponent<T, Def>(entity, def).transform([](){ return true; });
            }
            ImGui::EndDisabled();
            return result;
        }

        void showError(const std::string& error) noexcept;

    private:
        App& _app;
        ProgramCompilerConfig _progCompConfig;
        std::unordered_map<std::filesystem::path, std::optional<FileDialogResult>> _fileInputResults;
        OptionalRef<ImguiAppComponent> _imgui;
        EditorProject _proj;
        EditorSceneView _sceneView;
        EditorTreeView _treeView;
        EditorPlayerView _playerView;
        EditorInspectorView _inspectorView;
        EditorAssetsView _assetsView;

        ImGuiID _dockDownId;
        ImGuiID _dockRightId;
        ImGuiID _dockLeftId;
        ImGuiID _dockCenterId;

        ImFont* _symbolsFont;
        float _mainToolbarHeight;
        bool _historyPending = false;

        static const ImGuiWindowFlags _fixedFlags;
        std::vector<std::unique_ptr<IEditorAppComponent>> _comps;
        std::string _errorPopup;

        // IEditorTreeViewDelegate
        bool isSceneSelected() const noexcept override;
        void onTreeEntitySelected(EntityId entityId) noexcept override;
        void onTreeEntityFocused(EntityId entityId) noexcept override;
        expected<EntityId, std::string> addEntity(EntityId parentEntity) noexcept override;
        expected<bool, std::string> destroyEntity(EntityId entityId) noexcept override;
        expected<bool, std::string> reparentEntity(EntityId childEntity, EntityId parentEntity) noexcept override;

        // IEditorSceneViewDelegate
        EntityId getSelectedEntity() const noexcept override;
        void selectEntity(EntityId entityId) noexcept override;
        void requestRenderReset() noexcept override;
        bool checkInputEvents(const InputEvents& events) const noexcept override;
        glm::vec2 getMousePosition() const noexcept override;
        float getInputAxis(const InputAxis& axis) const noexcept override;
        Entity getEntity(EntityId entityId) const noexcept override;
        expected<void, std::string> updateEntityTransform(EntityId entityId, const Transform& trans) noexcept override;

        // IScenePreviewDelegate
        expected<std::shared_ptr<Scene>, std::string> addPreviewScene() noexcept override;
        expected<void, std::string> removePreviewScene(const std::shared_ptr<Scene>& scene) noexcept override;

        void onObjectSelected(const SelectableObject& obj) noexcept;

        // IEditorAssetsViewDelegate
        std::optional<std::filesystem::path> getSelectedAssetPath() const noexcept override;
        void onAssetPathSelected(const std::filesystem::path& assetPath) noexcept override;
        void onAssetFolderEntered(const std::filesystem::path& assetPath) noexcept override;
        expected<void, std::string> deleteAsset(const std::filesystem::path& path, AssetType type) noexcept override;
        expected<std::filesystem::path, std::string> changeAssetPath(const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept override;

        expected<void, std::string> renderMainMenu() noexcept;
        expected<void, std::string> handleHistoryShortcuts() noexcept;
        expected<void, std::string> renderMainToolbar() noexcept;
        void renderDockspace() noexcept;
        void renderAboutDialog() noexcept;

        using TransformDefinition = protobuf::Transform;

        expected<void, std::string> onMainMenuRender(MainMenuSection section) noexcept;

        bool canAddSceneComponent(IdType typeId) const noexcept;
        bool canAddEntityComponent(IdType typeId) const noexcept;
        bool canAddCameraComponent(IdType typeId) const noexcept;
        void focusNextWindowOnPlaybackChange(bool played) noexcept;
    };
}
