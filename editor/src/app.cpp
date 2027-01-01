#include <darmok-editor/app.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/tree_view.hpp>
#include <darmok-editor/IconsMaterialDesign.h>
#include <darmok-editor/components/camera.hpp>
#include <darmok-editor/components/light.hpp>
#include <darmok-editor/components/material.hpp>
#include <darmok-editor/components/physics3d.hpp>
#include <darmok-editor/components/program.hpp>
#include <darmok-editor/components/render.hpp>
#include <darmok-editor/components/rmlui.hpp>
#include <darmok-editor/components/scene.hpp>
#include <darmok-editor/components/script.hpp>
#include <darmok-editor/components/shape.hpp>
#include <darmok-editor/components/skeleton.hpp>
#include <darmok-editor/components/text.hpp>
#include <darmok-editor/components/texture.hpp>
#include <darmok-editor/components/transform.hpp>

#include <darmok/app.hpp>
#include <darmok/window.hpp>
#include <darmok/transform.hpp>
#include <darmok/camera.hpp>
#include <darmok/light.hpp>
#include <darmok/render_scene.hpp>
#include <darmok/render_forward.hpp>
#include <darmok/render_deferred.hpp>
#include <darmok/environment.hpp>
#include <darmok/shadow.hpp>
#include <darmok/culling.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/freelook.hpp>
#include <darmok/anim.hpp>
#include <darmok/stream.hpp>
#include <darmok/lua_script.hpp>

#include <imgui.h>
#include <imgui_stdlib.h>
#include <imgui_internal.h>
#include <CLI/CLI.hpp>

namespace darmok::editor
{
    namespace EditorAppDetails
    {
        const char* aboutPopupTitle = "about darmok##AboutPopup";
    }

    EditorApp::EditorApp(App& app) noexcept
        : _app{ app }
        , _sceneView{ *this }
        , _treeView{ *this, _proj.getSceneDefinition() }
        , _scriptView{ *this, _proj.getSceneDefinition() }
        , _playerView{ *this }
        , _assetsView{ *this }
        , _proj{*this}   
        , _dockLeftId{0}
        , _dockCenterId{0}
        , _dockDownId{0}
        , _symbolsFont{nullptr}
        , _mainToolbarHeight{0.f}
    {
        _app.setAssetAbsolutePathsAllowed(true);
    }

    EditorApp::~EditorApp() noexcept = default;

    expected<int32_t, std::string> EditorApp::setup(const CmdArgs& args) noexcept
    {
        DARMOK_TRY(_inspectorView.setup());

        CLI::App cli{ "darmok editor" };
        std::string version = "VERSION " DARMOK_VERSION;
        cli.set_version_flag("-v,--version", version);

        auto& subCli = *cli.group("Program Compiler");
        subCli.add_option("--bgfx-shaderc", _progCompConfig.shadercPath, "path to the shaderc executable");
        std::vector<std::string> shaderIncludePaths;
        subCli.add_option("--bgfx-shader-include", shaderIncludePaths, "paths to shader files to be included");
            
        CLI11_PARSE(cli, args.size(), args.data());

        for (auto& path : shaderIncludePaths)
        {
            _progCompConfig.includePaths.emplace(path);
        }

        return 0;
    }

    expected<void, std::string> EditorApp::init() noexcept
    {
        auto& win = _app.getWindow();
        win.requestTitle("darmok editor");
        _app.setDebugFlag(BGFX_DEBUG_TEXT);

        DARMOK_TRY_VALUE_PREFIX(_imgui, _app.getOrAddComponent<ImguiAppComponent>(*this), "imgui component");
        DARMOK_TRY_PREFIX(_proj.init(_progCompConfig), "project");
        DARMOK_TRY_PREFIX(_sceneView.init(_proj.getScene(), _proj.getSceneDefinition(), _proj.getCamera().value()), "scene view");
        DARMOK_TRY_PREFIX(_playerView.init(_proj.getScene()), "player view");
        DARMOK_TRY_PREFIX(_inspectorView.init(_proj.getSceneDefinition()), "inspector view");
        DARMOK_TRY_PREFIX(_inspectorView.getObjectEditorContainer().init(*this), "inspector editors");
        DARMOK_TRY_PREFIX(_assetsView.init(_proj.getSceneDefinition()), "assets view");

        std::vector<std::string> compErrors;
        for (auto& comp : _comps)
        {
            auto result = comp->init(*this);
            if (!result)
            {
                compErrors.push_back(std::move(result).error());
            }
        }
        if (!compErrors.empty())
        {
            return StringUtils::joinExpectedErrors(compErrors);
        }

        DARMOK_TRY(addComponent<CameraEditorAppComponent>());
        DARMOK_TRY(addComponent<LightEditorAppComponent>());
        DARMOK_TRY(addComponent<MaterialEditorAppComponent>());
        DARMOK_TRY(addComponent<MeshEditorAppComponent>());
        DARMOK_TRY(addComponent<Physics3dEditorAppComponent>());
        DARMOK_TRY(addComponent<ProgramEditorAppComponent>());
        DARMOK_TRY(addComponent<RenderableEditorAppComponent>());
        DARMOK_TRY(addComponent<RmluiEditorAppComponent>());
        DARMOK_TRY(addComponent<SceneEditorAppComponent>());
        DARMOK_TRY(addComponent<ScriptEditorAppComponent>());
        DARMOK_TRY(addComponent<ShapeEditorAppComponent>());
        DARMOK_TRY(addComponent<SkeletonEditorAppComponent>());
        DARMOK_TRY(addComponent<TextEditorAppComponent>());
        DARMOK_TRY(addComponent<TextureEditorAppComponent>());
        DARMOK_TRY(addComponent<TransformEditorAppComponent>());

        onSceneDefinitionLoaded(getSceneDefinition(), {});

        return _proj.updateCameraComponents();
    }

    expected<void, std::string> EditorApp::shutdown() noexcept
    {
        std::vector<std::string> compErrors;
        for (auto& comp : _comps)
        {
            auto result = comp->shutdown();
            if (!result)
            {
                compErrors.push_back(std::move(result).error());
            }
        }
        if (!compErrors.empty())
        {
            return StringUtils::joinExpectedErrors(compErrors);
        }
        DARMOK_TRY(_inspectorView.shutdown());
        DARMOK_TRY(_assetsView.shutdown());
        DARMOK_TRY(_sceneView.shutdown());
        DARMOK_TRY(_playerView.shutdown());
        DARMOK_TRY(_proj.shutdown());

        _imgui.reset();
        _app.removeComponent<ImguiAppComponent>();
        _app.removeComponent<SceneAppComponent>();
        _dockDownId = 0;
        _dockRightId = 0;
        _dockLeftId = 0;
        _dockCenterId = 0;
        _symbolsFont = nullptr;
        _mainToolbarHeight = 0.F;
        _fileInputResults.clear();

        return {};
    }

    expected<void, std::string> EditorApp::addComponent(std::unique_ptr<IEditorAppComponent> comp) noexcept
    {
        if (_imgui)
        {
            DARMOK_TRY(comp->init(*this));
        }
        _comps.push_back(std::move(comp));
        return {};
    }

    expected<void, std::string> EditorApp::imguiSetup() noexcept
    {
        ImGuiIO& io = ImGui::GetIO();

        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

        io.Fonts->Clear();
        io.Fonts->AddFontFromFileTTF("assets/noto.ttf", 20);

        ImFontConfig config;
        config.GlyphMinAdvanceX = 30.0f; // Use if you want to make the icon monospaced
        static const ImWchar iconRanges[] = { ImWchar(ICON_MIN_MD), ImWchar(ICON_MAX_MD) , ImWchar(0) };
        _symbolsFont = io.Fonts->AddFontFromFileTTF("assets/MaterialIcons-Regular.ttf", 30.0f, &config, iconRanges);

        io.Fonts->Build();

        return {};
    }

    const ImGuiWindowFlags EditorApp::_fixedFlags = ImGuiWindowFlags_NoDocking
        | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove
        | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

    void EditorApp::renderDockspace() noexcept
    {
        ImGui::SetNextWindowPos(ImVec2(0, _mainToolbarHeight));
        auto& io = ImGui::GetIO();
        auto size = io.DisplaySize;
        size.x /= io.DisplayFramebufferScale.x;
        size.y /= io.DisplayFramebufferScale.y;
        size.y -= _mainToolbarHeight;
        ImGui::SetNextWindowSize(size);

        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::Begin("DockSpace Window", nullptr, _fixedFlags);
        ImGui::PopStyleVar(2);

        // Create the dockspace
        auto dockId = ImGui::GetID("DockSpace");
        ImGui::DockSpace(dockId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);
        ImGui::End();

        if (!_dockCenterId)
        {
            _dockRightId = ImGui::DockBuilderSplitNode(dockId, ImGuiDir_Right, 0.25f, nullptr, &dockId);
            _dockDownId = ImGui::DockBuilderSplitNode(dockId, ImGuiDir_Down, 0.25f, nullptr, &dockId);
            _dockLeftId = ImGui::DockBuilderSplitNode(dockId, ImGuiDir_Left, 0.25F, nullptr, &dockId);
            _dockCenterId = dockId;

            ImGui::DockBuilderDockWindow(EditorTreeView::getWindowName(), _dockLeftId);
            ImGui::DockBuilderDockWindow(_inspectorView.getWindowName().c_str(), _dockRightId);
            ImGui::DockBuilderDockWindow(_sceneView.getWindowName().c_str(), _dockCenterId);
            ImGui::DockBuilderDockWindow(_playerView.getWindowName().c_str(), _dockCenterId);
            ImGui::DockBuilderDockWindow(EditorScriptView::getWindowName(), _dockCenterId);
            ImGui::DockBuilderDockWindow(_assetsView.getWindowName().c_str(), _dockDownId);
        }
    }   

    EntityId EditorApp::getSelectedEntity() const noexcept 
    {
        return _inspectorView.getSelectedEntity();
    }

    expected<void, std::string> EditorApp::renderMainMenu() noexcept
    {
        auto& scene = _proj.getSceneDefinition();
        expected<void, std::string> result;
        if (ImGui::BeginMainMenuBar())
        {
            Finally endMainMenu{ImGui::EndMainMenuBar};
            if (auto menu = ImguiUtils::beginMenu("File"))
            {
                if (ImGui::MenuItem("New", "Ctrl+N"))
                {
                    _proj.requestResetScene();
                }
                if (ImGui::MenuItem("Open...", "Ctrl+O"))
                {
                    _proj.openSceneSpawn();
                }
                if (ImGui::MenuItem("Save", "Ctrl+S"))
                {
                    _proj.saveSceneSpawn();
                }
                if (ImGui::MenuItem("Save As...", "Ctrl+Shift+S"))
                {
                    _proj.saveSceneSpawn(true);
                }
                if(ImGui::MenuItem("Import..."))
                {
                    _proj.importSceneSpawn();
                }
                if (ImGui::MenuItem("Export..."))
                {
                    _proj.exportSceneSpawn();
                }
                DARMOK_TRY(onMainMenuRender(MainMenuSection::File));
                ImGui::Separator();
                if (ImGui::MenuItem("Exit"))
                {
                    _app.quit();
                }
            }
            if (auto menu = ImguiUtils::beginMenu("Edit"))
            {
                if (ImGui::MenuItem("Undo", "Ctrl+Z", false, _proj.canUndo()))
                {
                    DARMOK_TRY(_proj.undo());
                }
                if (ImGui::MenuItem("Redo", "Ctrl+Shift+Z", false, _proj.canRedo()))
                {
                    DARMOK_TRY(_proj.redo());
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Add Entity"))
                {
                    DARMOK_TRY(_proj.addEntity(_inspectorView.getSelectedEntity()));
                }
                ImGui::Separator();
                bool snap = _sceneView.getSnapToGrid();
                if (ImGui::MenuItem("Snap to Grid", nullptr, &snap))
                {
                    _sceneView.setSnapToGrid(snap);
                }
                if (snap)
                {
                    float gridSize = _sceneView.getGridSize();
                    ImGui::SetNextItemWidth(100.f);
                    if (ImGui::DragFloat("Grid Size", &gridSize, 0.05f, 0.001f, 1000.f))
                    {
                        _sceneView.setGridSize(gridSize);
                    }
                }
                DARMOK_TRY(onMainMenuRender(MainMenuSection::Edit));
            }
            if (auto menu = ImguiUtils::beginMenu("Asset"))
            {
                if(auto menu2 = ImguiUtils::beginMenu("Add"))
                {
                    DARMOK_TRY(onMainMenuRender(MainMenuSection::AddAsset));
                }
            }
            if(auto menu = ImguiUtils::beginMenu("Component"))
            {
                {
                    auto disabled = ImguiUtils::beginDisabled(getSelectedEntity() == nullEntityId);
                    if(auto menu2 = ImguiUtils::beginMenu("Entity Component"))
                    {
                        if(auto menu3 = ImguiUtils::beginMenu)
                        {
                            DARMOK_TRY(onMainMenuRender(MainMenuSection::AddEntityComponent));
                        }
                    }
                }
                if(auto menu2 = ImguiUtils::beginMenu("Scene Component"))
                {
                    if(auto menu3 = ImguiUtils::beginMenu("Add"))
                    {
                        DARMOK_TRY(onMainMenuRender(MainMenuSection::AddSceneComponent));
                    }
                }
                {
                    auto disabled = ImguiUtils::beginDisabled(!scene.hasComponent<Camera::Definition>(getSelectedEntity()));
                    if(auto menu2 = ImguiUtils::beginMenu("Camera Component"))
                    {
                        if(auto menu3 = ImguiUtils::beginMenu("Add"))
                        {
                            DARMOK_TRY(onMainMenuRender(MainMenuSection::AddCameraComponent));
                        }
                    }
                }

            }
            DARMOK_TRY(onMainMenuRender(MainMenuSection::Main));
            if(auto menu = ImguiUtils::beginMenu("Help"))
            {
                DARMOK_TRY(onMainMenuRender(MainMenuSection::Help));
                if (ImGui::MenuItem("About darmok"))
                {
                    _aboutPopupRequested = true;
                }
            }
        }

        if(_aboutPopupRequested)
        {
            ImGui::OpenPopup(EditorAppDetails::aboutPopupTitle);
            _aboutPopupRequested = false;
        }
        renderAboutPopup();

        return result;
    }

    expected<bool, std::string> EditorApp::drawAssetComponentMenu(const char* name, const Message& asset) noexcept
    {
        if(ImGui::MenuItem(name))
        {
            auto path = _assetsView.getNewAssetPath(asset);
            auto result = _proj.getSceneDefinition().addAsset(path, asset);
            if(!result)
            {
                return unexpected{"failed to add asset"};
            }
            return true;
        }
        return false;
    }

    expected<bool, std::string> EditorApp::drawSceneComponentMenu(const char* name, const Message& def) noexcept
    {
        auto endDisabled = ImguiUtils::beginDisabled(!canAddSceneComponent(protobuf::getTypeId(def)));
        if(ImGui::MenuItem(name))
        {
            if (!_proj.getSceneDefinition().setSceneComponent(def))
            {
                return unexpected{"failed to set scene component"};
            }
            return true;
        }
        return false;
    }

    expected<bool, std::string> EditorApp::drawEntityComponentMenu(const char* name, const Message& def) noexcept
    {
        auto endDisabled = ImguiUtils::beginDisabled(!canAddEntityComponent(protobuf::getTypeId(def)));
        if(ImGui::MenuItem(name))
        {
            auto entity = _inspectorView.getSelectedEntity();
            if (!_proj.getSceneDefinition().setEntityComponent(entity, def))
            {
                return unexpected{"failed to set entity component"};
            }
            return true;
        }
        
        return false;
    }

    expected<bool, std::string> EditorApp::drawCameraComponentMenu(const char* name, const Message& def) noexcept
    {
        auto endDisabled = ImguiUtils::beginDisabled(!canAddCameraComponent(protobuf::getTypeId(def)));
        if(ImGui::MenuItem(name))
        {
            auto entity = _inspectorView.getSelectedEntity();
            if(!_proj.getSceneDefinition().setCameraComponent(entity, def))
            {
                return unexpected{"failed to set camera component"};
            }
            return true;
        }
        return false;
    }

    void EditorApp::showError(const std::string& error) noexcept
    {
        _errorPopup = error;
    }

    expected<void, std::string> EditorApp::onMainMenuRender(MainMenuSection section) noexcept
    {
        std::vector<std::string> errors;
        for (auto& comp : _comps)
        {
            auto result = comp->renderMainMenu(section);
            if (!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        return StringUtils::joinExpectedErrors(errors);
    }    

    expected<void, std::string> EditorApp::renderEntityContextMenu(EntityId entityId) noexcept
    {
        std::vector<std::string> errors;
        for (auto& comp : _comps)
        {
            auto result = comp->renderContextMenu(entityId);
            if (!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        return StringUtils::joinExpectedErrors(errors);
    }

    bool EditorApp::canAddSceneComponent(IdType typeId) const noexcept
    {
        return !_proj.getSceneDefinition().hasSceneComponent(typeId);
    }

    bool EditorApp::canAddEntityComponent(IdType typeId) const noexcept
    {
        auto& scene = _proj.getSceneDefinition();
        auto entity = _inspectorView.getSelectedEntity();
        return entity != nullEntityId && !scene.hasComponent(entity, typeId);
    }

    bool EditorApp::canAddCameraComponent(IdType typeId) const noexcept
    {
        auto& scene = _proj.getSceneDefinition();
        auto entity = _inspectorView.getSelectedEntity();
        auto cam = scene.getComponent<Camera::Definition>(entity);
        if (!cam)
        {
            return false;
        }
        return !CameraDefinitionWrapper{ *cam }.hasComponent(typeId);
    }

    bool EditorApp::renderAboutPopup() noexcept
    {
        if(auto popup = ImguiUtils::beginPopup(EditorAppDetails::aboutPopupTitle))
        {
            static const std::string url = "https://github.com/miguelibero/darmok";
            ImGui::TextWrapped("%s", "darmok is a game engine created by Miguel Ibero <miguel@ibero.me> as a hobby project.");

            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.26f, 0.59f, 0.98f, 1.0f));
            ImGui::TextUnformatted(url.c_str());
            ImGui::PopStyleColor();

            if(ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

                if(ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                {
                    _app.getWindow().openUrl(url);
                }
            }

            ImGui::SetItemDefaultFocus();
            auto result = ImGui::Button("OK", ImVec2{120, 0});
            if(result)
            {
                ImGui::CloseCurrentPopup();
            }
            return true;
        }
        return false;
    }

    expected<void, std::string> EditorApp::renderMainToolbar() noexcept
    {
        expected<void, std::string> result;
             
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
        ImGui::Begin("Main Toolbar", nullptr, _fixedFlags | ImGuiWindowFlags_MenuBar);
        ImGui::PopStyleVar();

        auto renderSeparator = []()
        {
            ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
            ImGui::SameLine();
        };

        ImGui::PushFont(_symbolsFont);

        {
            ImGui::BeginGroup();
            if (ImGui::ButtonEx(ICON_MD_SAVE))
            {
                _proj.saveSceneSpawn();
            }
            ImGui::SameLine();
            if (ImGui::ButtonEx(ICON_MD_FOLDER_OPEN))
            {
                _proj.openSceneSpawn();
            }
            ImGui::EndGroup();
            ImGui::SameLine();
        }

        // an error is returned at the end, after the font and window are closed
        renderSeparator();

        {
            ImGuiMultiSelectFlags flags = ImGuiMultiSelectFlags_SingleSelect;
            auto ms = ImGui::BeginMultiSelect(flags);

            auto renderOption = [this](const char* label, EditorSceneView::TransformMode mode)
            {
                auto selected = _sceneView.getTransformMode() == mode;
                auto size = ImGui::CalcTextSize(label);
                if (ImGui::Selectable(label, selected, 0, size))
                {
                    _sceneView.setTransformMode(mode);
                }
                ImGui::SameLine();
            };

            renderOption(ICON_MD_BACK_HAND, EditorSceneView::TransformMode::Grab);
            renderOption(ICON_MD_OPEN_WITH, EditorSceneView::TransformMode::Translate);
            renderOption(ICON_MD_3D_ROTATION, EditorSceneView::TransformMode::Rotate);
            renderOption(ICON_MD_SCALE, EditorSceneView::TransformMode::Scale);

            ImGui::EndMultiSelect();
            ImGui::SameLine();
        }

        renderSeparator();

        {
            ImGui::BeginGroup();
            if (_playerView.isPlaying())
            {
                if (ImGui::Button(ICON_MD_STOP))
                {
                    result = _playerView.stop();
                }
            }
            else
            {
                if (ImGui::Button(ICON_MD_PLAY_ARROW))
                {
                    result = _playerView.play();
                }
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(!_playerView.isPlaying());
            auto notPaused = !_playerView.isPaused();
            if (ImguiUtils::drawToggleButton(ICON_MD_PAUSE, &notPaused))
            {
                _playerView.pause();
            }
            ImGui::EndDisabled();
            ImGui::EndGroup();
            ImGui::SameLine();
        }

        ImGui::PopFont();
        _mainToolbarHeight = ImGui::GetWindowSize().y;
        ImGui::End();
       
        return result;
    }

    void EditorApp::selectEntity(EntityId entityId) noexcept
    {
        onObjectSelected(entityId);
        _treeView.reveal(entityId);
    }

    bool EditorApp::isSceneSelected() const noexcept
    {
        return _inspectorView.isSceneSelected();
    }

    void EditorApp::onTreeEntitySelected(EntityId entityId) noexcept
    {
        onObjectSelected(entityId);
    }

    void EditorApp::onTreeEntityFocused(EntityId entityId) noexcept
    {
        _sceneView.focusEntity(getEntity(entityId));
    }

    expected<EntityId, std::string> EditorApp::addEntity(EntityId parentEntity) noexcept
    {
        return _proj.addEntity(parentEntity);
    }

    bool EditorApp::destroyEntity(EntityId entityId) noexcept
    {
        return _proj.getSceneDefinition().destroyEntity(entityId);
    }

    expected<EntityId, std::string> EditorApp::reparentEntity(EntityId childEntity, EntityId parentEntity) noexcept
    {
        return _proj.getSceneDefinition().reparentEntity(childEntity, parentEntity);
    }

    Entity EditorApp::getEntity(EntityId entityId) const noexcept
    {
        return _proj.getComponentLoadContext().getEntity(entityId);
    }

    expected<void, std::string> EditorApp::updateEntityTransform(EntityId entityId, const Transform& trans) noexcept
    {
        if (auto def = _proj.getSceneDefinition().getComponent<Transform::Definition>(entityId))
        {
            *def->mutable_position() = convert<protobuf::Vec3>(trans.getPosition());
            *def->mutable_rotation() = convert<protobuf::Quat>(trans.getRotation());
            *def->mutable_scale() = convert<protobuf::Vec3>(trans.getScale());
            if (!_proj.getSceneDefinition().setEntityComponent(entityId, *def))
            {
                return unexpected{"failed to update entity transform"};
            }
        }
        return {};
    }

    void EditorApp::onObjectSelected(const SelectableObject& obj) noexcept
    {
        _inspectorView.selectObject(obj);
        auto entityId = _inspectorView.getSelectedEntity();
        auto entity = _proj.getComponentLoadContext().getEntity(entityId);
        _sceneView.selectEntity(entity);
    }

    void EditorApp::focusNextWindowOnPlaybackChange(bool played) noexcept
    {
        auto change = _playerView.getPlaybackChange();
        if (!change)
        {
            return;
        }
        if (*change == played)
        {
            ImGui::SetNextWindowFocus();
            ImGui::SetNextWindowCollapsed(false);
        }
    }

    expected<void, std::string> EditorApp::handleHistoryShortcuts() noexcept
    {
        static constexpr ImGuiInputFlags flags = ImGuiInputFlags_RouteGlobal | ImGuiInputFlags_Repeat;
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z, flags) ||
            ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Y, flags))
        {
            return _proj.redo();
        }
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z, flags))
        {
            return _proj.undo();
        }
        return {};
    }

    expected<void, std::string> EditorApp::imguiRender() noexcept
    {
        DARMOK_LOG_TRY_PREFIX(handleHistoryShortcuts(), "history");
        DARMOK_LOG_TRY_PREFIX(_sceneView.beforeRender(), "scene view");
        DARMOK_LOG_TRY_PREFIX(renderMainMenu(), "main menu");
        renderDockspace();
        DARMOK_LOG_TRY_PREFIX(renderMainToolbar(), "main toolbar");
        DARMOK_LOG_TRY_PREFIX(_treeView.render(), "scene tree");
        auto boolResult = _inspectorView.render();
        DARMOK_LOG_TRY_PREFIX(boolResult, "inspector");

        DARMOK_LOG_TRY_PREFIX(_proj.render(), "project");
        focusNextWindowOnPlaybackChange(false);
        DARMOK_LOG_TRY_PREFIX(_sceneView.render(), "scene");
        focusNextWindowOnPlaybackChange(true);
        DARMOK_LOG_TRY_PREFIX(_playerView.render(), "player");
        DARMOK_LOG_TRY_PREFIX(_scriptView.render(), "script editor");
        DARMOK_LOG_TRY_PREFIX(_assetsView.render(), "assets");
        if(auto visited = ImguiUtils::consumeVisitedAsset())
        {
            onAssetPathSelected(*visited);
            _assetsView.focus();
        }

        static const char* errorPopupName = "Darmok Editor Error";
        if (!_errorPopup.empty())
        {
            ImGui::OpenPopup(errorPopupName);
        }
        if (ImguiUtils::drawErrorPopup(errorPopupName, _errorPopup.c_str()))
        {
            _errorPopup.clear();
        }

        return {};
    }

    expected<void, std::string> EditorApp::update(float deltaTime) noexcept
    {
        DARMOK_TRY(_sceneView.update(deltaTime));
        DARMOK_TRY(_playerView.update(deltaTime));
        return {};
    }

    EditorProject& EditorApp::getProject() noexcept
    {
        return _proj;
    }

    const EditorProject& EditorApp::getProject() const noexcept
    {
        return _proj;
    }

    const EditorInspectorView& EditorApp::getInspectorView() const noexcept
    {
        return _inspectorView;
    }

    EditorInspectorView& EditorApp::getInspectorView() noexcept
    {
        return _inspectorView;
    }

    const EditorScriptView& EditorApp::getScriptView() const noexcept
    {
        return _scriptView;
    }

    EditorScriptView& EditorApp::getScriptView() noexcept
    {
        return _scriptView;
    }

    void EditorApp::onScriptEntitySelected(EntityId entityId) noexcept
    {
        onObjectSelected(entityId);
    }

    const EditorSceneView& EditorApp::getSceneView() const noexcept
    {
        return _sceneView;
    }

    EditorSceneView& EditorApp::getSceneView() noexcept
    {
        return _sceneView;
    }

    Scene& EditorApp::getScene() noexcept
    {
        return *_proj.getScene();
    }

    OptionalRef<Camera> EditorApp::getEditorCamera() noexcept
    {
        return _proj.getCamera();
    }

    Camera::Definition& EditorApp::getEditorCameraDefinition() noexcept
    {
        return _proj.getCameraDefinition();
    }

    expected<void, std::string> EditorApp::updateEditorCameraComponent(const google::protobuf::Any& def) noexcept
    {
        return _proj.updateCameraComponent(def);
    }

    const Scene& EditorApp::getScene() const noexcept
    {
        return *std::as_const(_proj).getScene();
    }

    SceneDefinitionWrapper& EditorApp::getSceneDefinition() noexcept
    {
        return _proj.getSceneDefinition();
    }

    const ConstSceneDefinitionWrapper& EditorApp::getSceneDefinition() const noexcept
    {
        return std::as_const(_proj).getSceneDefinition();
    }

    expected<void, std::string> EditorApp::updateSceneDefinition(const Scene::Definition& def, bool reload) noexcept
    {
        return _proj.updateSceneDefinition(def, reload);
    }

    std::optional<std::string> EditorApp::getAssetDragType(uint32_t assetType) const noexcept
    {
        return _assetsView.getAssetDragType(assetType);
    }

    std::filesystem::path EditorApp::getProjectPath() const noexcept
    {
        return _proj.getPath();
    }

    EditorApp::RenderResult EditorApp::renderObjectEditor(Message& msg, const RenderOptions& options) noexcept
    {
        return _inspectorView.getObjectEditorContainer().render(msg, options);
    }

    std::filesystem::path EditorApp::getScriptRootPath() const noexcept
    {
        return _proj.getScriptRootPath();
    }

    void EditorApp::openScriptView(EntityId entityId) noexcept
    {
        _scriptView.open(entityId);
    }

    Task<expected<FileDialogResult, std::string>> EditorApp::openFileDialog(std::stop_token stop, FileDialogOptions options) noexcept
    {
        return _app.getWindow().openFileDialog(stop, options);
    }

    FrameCoroutine& EditorApp::startCoroutine(std::function<Task<expected<void, std::string>>(std::stop_token)> func) noexcept
    {
        return _app.startCoroutine(func);
    }

    void EditorApp::onSceneDefinitionLoaded(SceneDefinitionWrapper& wrapper, const std::filesystem::path& path) noexcept
    {
        for(auto& comp : _comps)
        {
            comp->onSceneDefinitionLoaded(wrapper, path);
        }
    }

    expected<std::reference_wrapper<SceneAppComponent>, std::string> EditorApp::getSceneAppComponent() noexcept
    {
        return _app.getOrAddComponent<SceneAppComponent>();
    }

    ICallQueue& EditorApp::getWorkerCallQueue() noexcept
    {
        return _app.getWorkerCallQueue();
    }

    void EditorApp::onPlayerPlayed(Scene& scene) noexcept
    {
        std::vector<std::string> errors;
        for(auto comp : scene.getSceneComponents())
        {
            auto result = comp.get().shutdown();
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        for(auto comp : scene.getSceneComponents())
        {
            auto result = comp.get().init(scene, _app);
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        if(!errors.empty())
        {
            showError(StringUtils::joinExpectedErrors(errors).error());
        }
    }
    
    void EditorApp::onPlayerStopped(Scene& scene) noexcept
    {
        auto result =_proj.updateScene();
        if(!result)
        {
            showError(std::move(result).error());
        }
    }

    IAssetContext& EditorApp::getAssets() noexcept
    {
        return _app.getAssets();
    }

    const AssetContext& EditorApp::getAssets() const noexcept
    {
        return _app.getAssets();
    }

    bool EditorApp::checkInputEvents(const InputEvents& events) const noexcept
    {
        return _app.getInput().checkEvents(events);
    }

    glm::vec2 EditorApp::getMousePosition() const noexcept
    {
        return _app.getInput().getMouse().getPosition();
    }

    float EditorApp::getInputAxis(const InputAxis& axis) const noexcept
    {
        return _app.getInput().getAxis(axis);
    }

    expected<std::shared_ptr<Scene>, std::string> EditorApp::addPreviewScene() noexcept
    {
        OptionalRef<SceneAppComponent> comp;
        DARMOK_TRY_VALUE(comp, _app.getOrAddComponent<SceneAppComponent>());
        auto scene = comp->addScene();
        if (!scene)
        {
            return unexpected<std::string>{ "failed to add the preview scene" };
        }
        return scene;
    }

    IAssetContext& EditorApp::getAssetContext() noexcept
    {
        return getProject().getAssets();
    }

    expected<void, std::string> EditorApp::removePreviewScene(const std::shared_ptr<Scene>& scene) noexcept
    {
        auto comp = _app.getComponent<SceneAppComponent>();
        if (!comp)
        {
            return {};
        }
        auto result = comp->removeScene(scene);
        if (!result)
        {
            return unexpected{ std::move(result).error() };
        }
        _app.requestRenderReset();
        return {};
    }

    void EditorApp::requestRenderReset() noexcept
    {
        _app.requestRenderReset();
    }

    bool EditorApp::drawFileInput(const std::string& label, std::filesystem::path& path, FileDialogOptions options) noexcept
    {
        auto pathStr = path.string();
        auto changed = false;
        if(ImGui::InputText("", &pathStr))
        {
            if(std::filesystem::exists(pathStr))
            {
                path = pathStr;
                changed = true;
            }
        }
        ImGui::SameLine();
        auto buttonPressed = ImGui::Button(label.c_str());

        auto itr = _fileInputResults.find(path);
        if (itr != _fileInputResults.end())
        {
            const auto selected = itr->second && !itr->second.value().empty();
            if (selected)
            {
                path = itr->second.value()[0];
                changed = true;
            }
            // a cancelled dialog is done too, the button must be able to open it again
            _fileInputResults.erase(itr);
        }

        if (!buttonPressed)
        {
            return changed;
        }
        if(options.title.empty())
        {
            options.title = label;
		}

        _app.startCoroutine([this, path, options = std::move(options)](std::stop_token stop) -> Task<expected<void, std::string>>
        {
            _fileInputResults[path] = std::nullopt;
            auto result = co_await _app.getWindow().openFileDialog(stop, std::move(options));
            if(!result)
            {
                co_return unexpected{std::move(result).error()};
            }
            _fileInputResults[path] = std::move(result).value();
            co_return expected<void, std::string>{};
        });
        return true;
    }

    std::optional<std::filesystem::path> EditorApp::getSelectedAssetPath() const noexcept
    {
        return _inspectorView.getSelectedAssetPath();
    }

    void EditorApp::onAssetPathSelected(const std::filesystem::path& assetPath) noexcept
    {
		_inspectorView.selectObject(assetPath);
    }

    void EditorApp::onAssetFolderEntered(const std::filesystem::path& assetPath) noexcept
    {
    }

    bool EditorApp::removeAsset(const std::filesystem::path& path) noexcept
    {
        return _proj.getSceneDefinition().removeAsset(path);
    }

    bool EditorApp::changeAssetPath(const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept
    {
        return _proj.getSceneDefinition().changeAssetPath(oldPath, newPath);
    }
}
