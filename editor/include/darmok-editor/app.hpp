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
#include <darmok-editor/script_view.hpp>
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
        virtual expected<void, std::string> renderContextMenu(EntityId entityId) noexcept { return {}; };
        virtual expected<void, std::string> init(EditorApp& app) noexcept { return {}; };
        virtual expected<void, std::string> shutdown() noexcept { return {}; };
        virtual expected<void, std::string> render() noexcept { return {}; };
        virtual expected<void, std::string> update(float deltaTime) noexcept { return {}; };
        virtual void onSceneDefinitionLoaded(SceneDefinitionWrapper& wrapper, const std::filesystem::path& path) noexcept {};
    };

    class EditorApp final : 
        public IAppDelegate, public IImguiRenderer,
        IEditorAssetsViewDelegate, IEditorTreeViewDelegate,
        IEditorSceneViewDelegate, IEditorScriptViewDelegate,
        IObjectEditorDelegate, IEditorProjectDelegate,
        IEditorPlayerDelegate
    {
    public:
        using MainMenuSection = EditorAppMainMenuSection;

		EditorApp(App& app) noexcept;
        ~EditorApp() noexcept;

        static constexpr const char* entityDragType = EditorTreeView::entityDragType;

        Scene& getScene() noexcept override;
        const Scene& getScene() const noexcept override;
        EditorProject& getProject() noexcept;
        const EditorProject& getProject() const noexcept;
        IAssetContext& getAssets() noexcept override;
        SceneDefinitionWrapper& getSceneDefinition() noexcept override;
        const ConstSceneDefinitionWrapper& getSceneDefinition() const noexcept override;
        const AssetContext& getAssets() const noexcept;

        const EditorInspectorView& getInspectorView() const noexcept;
        EditorInspectorView& getInspectorView() noexcept;
        const EditorScriptView& getScriptView() const noexcept;
        EditorScriptView& getScriptView() noexcept;
        const EditorSceneView& getSceneView() const noexcept;
        EditorSceneView& getSceneView() noexcept;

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

        expected<bool, std::string> drawAssetComponentMenu(const char* name, const Message& asset) noexcept;
        expected<bool, std::string> drawSceneComponentMenu(const char* name, const Message& def) noexcept;
        expected<bool, std::string> drawEntityComponentMenu(const char* name, const Message& def) noexcept;
        expected<bool, std::string> drawCameraComponentMenu(const char* name, const Message& def) noexcept;

    private:
        App& _app;
        ProgramCompilerConfig _progCompConfig;
        std::unordered_map<std::filesystem::path, std::optional<FileDialogResult>> _fileInputResults;
        OptionalRef<ImguiAppComponent> _imgui;
        EditorProject _proj;
        EditorSceneView _sceneView;
        EditorTreeView _treeView;
        EditorScriptView _scriptView;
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
        bool _aboutPopupRequested = false;

        static const ImGuiWindowFlags _fixedFlags;
        std::vector<std::unique_ptr<IEditorAppComponent>> _comps;
        std::string _errorPopup;

        // IEditorTreeViewDelegate
        bool isSceneSelected() const noexcept override;
        void onTreeEntitySelected(EntityId entityId) noexcept override;
        void onTreeEntityFocused(EntityId entityId) noexcept override;
        expected<EntityId, std::string> addEntity(EntityId parentEntity) noexcept override;
        bool destroyEntity(EntityId entityId) noexcept override;
        expected<void, std::string> renderEntityContextMenu(EntityId entityId) noexcept override;
        expected<EntityId, std::string> reparentEntity(EntityId childEntity, EntityId parentEntity) noexcept override;

        // IEditorScriptViewDelegate
        void onScriptEntitySelected(EntityId entityId) noexcept override;
        std::filesystem::path getScriptRootPath() const noexcept override;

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
        IAssetContext& getAssetContext() noexcept override;

        // IEditorAssetsViewDelegate
        std::optional<std::filesystem::path> getSelectedAssetPath() const noexcept override;
        void onAssetPathSelected(const std::filesystem::path& assetPath) noexcept override;
        void onAssetFolderEntered(const std::filesystem::path& assetPath) noexcept override;
        bool removeAsset(const std::filesystem::path& assetPath) noexcept override;
        bool changeAssetPath(const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept override;

        // IAppDelegate
        expected<int32_t, std::string> setup(const CmdArgs& args) noexcept override;
        expected<void, std::string> init() noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> update(float deltaTime) noexcept override;

        // IObjectEditorDelegate
        OptionalRef<Camera> getEditorCamera() noexcept override;
        Camera::Definition& getEditorCameraDefinition() noexcept override;
        expected<void, std::string> updateEditorCameraComponent(const google::protobuf::Any& def) noexcept override;
        expected<void, std::string> updateSceneDefinition(const Scene::Definition& def, bool reload) noexcept override;
        std::optional<std::string> getAssetDragType(uint32_t assetType) const noexcept override;
        std::filesystem::path getProjectPath() const noexcept override;
        bool drawFileInput(const std::string& label, std::filesystem::path& path, FileDialogOptions options) noexcept override;
        void showError(const std::string& error) noexcept override;
        RenderResult renderObjectEditor(Message& msg, const RenderOptions& options = {}) noexcept override;
        void openScriptView(EntityId entityId) noexcept override;

        // IEditorProjectDelegate
        Task<expected<FileDialogResult, std::string>> openFileDialog(std::stop_token stop, FileDialogOptions options) noexcept override;
        FrameCoroutine& startCoroutine(std::function<Task<expected<void, std::string>>(std::stop_token)> func) noexcept override;
        void onSceneDefinitionLoaded(SceneDefinitionWrapper& wrapper, const std::filesystem::path& path) noexcept override;
        expected<std::reference_wrapper<SceneAppComponent>, std::string> getSceneAppComponent() noexcept override;
        ICallQueue& getWorkerCallQueue() noexcept override;

        // IEditorPlayerDelegate
        void onPlayerPlayed(Scene& scene) noexcept override;
        void onPlayerStopped(Scene& scene) noexcept override;

        // IImguiRenderer
        expected<void, std::string> imguiSetup() noexcept override;
        expected<void, std::string> imguiRender() noexcept override;

        expected<void, std::string> renderMainMenu() noexcept;
        expected<void, std::string> renderMainToolbar() noexcept;
        void renderDockspace() noexcept;
        bool renderAboutPopup() noexcept;
        expected<void, std::string> handleHistoryShortcuts() noexcept;

        expected<void, std::string> onMainMenuRender(MainMenuSection section) noexcept;
        void onObjectSelected(const SelectableObject& obj) noexcept;

        bool canAddSceneComponent(IdType typeId) const noexcept;
        bool canAddEntityComponent(IdType typeId) const noexcept;
        bool canAddCameraComponent(IdType typeId) const noexcept;
        void focusNextWindowOnPlaybackChange(bool played) noexcept;
    };
}
