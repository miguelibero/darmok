#pragma once

#include <darmok/utils.hpp>
#include <darmok/string.hpp>
#include <darmok/expected.hpp>
#include <darmok/glm.hpp>
#include <darmok/scene_fwd.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf/program.pb.h>
#include <darmok/protobuf/input.pb.h>
#include <google/protobuf/repeated_ptr_field.h>
#include <darmok-editor/asset_fwd.hpp>

#include <imgui.h>
#include <memory>
#include <optional>
#include <string>

namespace bgfx
{
    struct VertexLayout;
}

namespace darmok
{
	class Window;
    class ConstSceneDefinitionWrapper;
    class Texture;
    class ITextureLoader;
    class IAssetContext;
    class IProgramFromDefinitionLoader;
    class FrameBuffer;
    class Scene;
    class Camera;
    struct BoundingBox;

    namespace protobuf
    {
        class Vec2;
        class Vec3;
        class Quat;
        class Color;
        class Color3;
    }
}

namespace google::protobuf
{
    class Any;
    class Message;
    class FieldDescriptor;
}

namespace darmok::editor
{
    class EditorApp;

    enum class ReferenceInputAction
    {
        None,
        Changed,
        Visit
    };

    enum class ConfirmPopupAction
    {
        None,
        Ok,
        Cancel
    };

    struct ProgramRef final
    {
        std::string assetPath;
        std::optional<protobuf::StandardProgram_Type> standardType;

        expected<std::shared_ptr<protobuf::Program>, std::string> loadDefinition(IProgramFromDefinitionLoader& loader) const noexcept;
        expected<bgfx::VertexLayout, std::string> getVertexLayout(IProgramFromDefinitionLoader& loader) const noexcept;
    };

    namespace ImguiUtils
    {
        std::optional<Finally<>> beginMenu(const char* label, bool enabled = true) noexcept;
        std::optional<Finally<>> beginPopupContextItem(const char* strId = nullptr, ImGuiPopupFlags flags = ImGuiPopupFlags_MouseButtonRight) noexcept;
        Finally<> beginDisabled(bool disabled = true) noexcept;

        using ComboOptions = std::span<const std::string>;
        bool drawListCombo(const char* label, size_t& current, ComboOptions options) noexcept;

        template<typename T>
        bool drawEnumCombo(const char* label, T& value)
        {
            size_t current = -1;
            auto enumValues = StringUtils::getEnumValues<T>();
            std::vector<std::string> options;
			options.reserve(enumValues.size());
            size_t i = 0;
            for (auto& [val, name] : enumValues)
            {
                options.push_back(name);
                if(val == value)
                {
                    current = i;
                }
                ++i;
            }
            if (drawListCombo(label, current, options))
            {
                auto currentOption = options[current];
                auto itr = std::ranges::find_if(enumValues,
					[&currentOption](const auto& pair) { return pair.second == currentOption; });
                if(itr != enumValues.end())
                {
                    value = itr->first;
                    return true;
                }
            }
            return false;
        }

        ImFont* getSymbolsFont();

        const ImVec2& getAssetSize();

        struct AssetDrawState
        {
            enum class Action
            {
                None,
                Click,
                Rename,
                Delete,
            };

            Action action = Action::None;
            std::optional<std::string> renamedLabel;
        };

        AssetDrawState drawAsset(const char* label, bool selected = false, AssetType type = AssetType::Unknown, bool editable = false);

        using FieldDescriptor = google::protobuf::FieldDescriptor;
        using Message = google::protobuf::Message;

        void drawReferenceInput(const char* label, std::string& value) noexcept;

        std::optional<std::string> acceptAssetDragDrop(const std::string& dragType) noexcept;

        std::optional<std::string> consumeVisitedAsset() noexcept;

        ReferenceInputAction drawAssetReferenceInput(const char* label, std::string& assetPath, const char* dragType = nullptr);
        ReferenceInputAction drawProtobufAssetReferenceInput(const char* label, const FieldDescriptor& field, Message& msg, const char* dragType = nullptr) noexcept;
        ReferenceInputAction drawProtobufAssetReferenceInput(const char* label, const char* field, Message& msg, const char* dragType = nullptr) noexcept;

        ReferenceInputAction drawTextureReferenceInput(const char* label, std::string& assetPath, std::shared_ptr<Texture>& tex, ITextureLoader& loader, const glm::vec2& maxSize = {});
        ReferenceInputAction drawProgramReferenceInput(const char* label, ProgramRef& ref, const glm::vec2& maxSize = {});

        ReferenceInputAction drawEntityReferenceInput(const char* label, EntityId& entity, OptionalRef<const ConstSceneDefinitionWrapper> sceneDef = std::nullopt) noexcept;
        ReferenceInputAction drawProtobufEntityReferenceInput(const char* label, const FieldDescriptor& field, Message& msg, OptionalRef<const ConstSceneDefinitionWrapper> sceneDef = std::nullopt) noexcept;
        ReferenceInputAction drawProtobufEntityReferenceInput(const char* label, const char* field, Message& msg, OptionalRef<const ConstSceneDefinitionWrapper> sceneDef = std::nullopt) noexcept;

        bool drawProtobufInputs(const std::unordered_map<std::string, std::string>& labels, Message& msg) noexcept;
        bool drawProtobufInput(const char* label, const FieldDescriptor& field, Message& msg) noexcept;
        bool drawProtobufInput(const char* label, const char* field, Message& msg) noexcept;
        bool drawProtobufSliderInput(const char* label, const FieldDescriptor& field, Message& msg, double min, double max) noexcept;
        bool drawProtobufSliderInput(const char* label, const char* field, Message& msg, double min, double max) noexcept;
        bool drawProtobufEnumInput(const char* label, const FieldDescriptor& field, Message& msg, std::optional<ComboOptions> options = std::nullopt) noexcept;
        bool drawProtobufEnumInput(const char* label, const char* field, Message& msg, std::optional<ComboOptions> options = std::nullopt) noexcept;

        bool drawInputEvents(const char* label, google::protobuf::RepeatedPtrField<protobuf::InputEvent>& events) noexcept;
        bool drawInputDirs(const char* label, google::protobuf::RepeatedPtrField<protobuf::InputDir>& dirs) noexcept;

        void drawBuffer(const FrameBuffer& buffer, const glm::uvec2& size = {}) noexcept;
        void drawTexture(const Texture& tex, const glm::uvec2& size = {}, bool buffer = false) noexcept;
        void drawTexturePreview(const Texture& tex, const glm::uvec2& maxSize = {}) noexcept;
        bool drawToggleButton(const char* label, bool* active) noexcept;
        void drawError(const char* msg) noexcept;
        void drawProtobufError(const google::protobuf::Any& def, const std::string& error) noexcept;
        std::optional<Finally<>> beginFrame(const char* name) noexcept;

        std::optional<Finally<>> beginPopup(const char* name, ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize, const ImVec2& size = {400, 0}) noexcept;
        ConfirmPopupAction drawConfirmPopup(const char* title, const char* text) noexcept;
        bool drawErrorPopup(const char* title, const char* text) noexcept;
        bool drawProgressPopup(const char* title, const char* text, float fraction) noexcept;
        glm::uvec2 getAvailableContentRegion() noexcept;
    };

    class BX_NO_VTABLE IScenePreviewDelegate
    {
    public:
        virtual ~IScenePreviewDelegate() = default;
        virtual expected<std::shared_ptr<Scene>, std::string> addPreviewScene() noexcept = 0;
        virtual expected<void, std::string> removePreviewScene(const std::shared_ptr<Scene>& scene) noexcept = 0;
        virtual void requestRenderReset() noexcept = 0;
        virtual IAssetContext& getAssetContext() noexcept = 0;
    };

    class ScenePreview
    {
    public:
        ScenePreview(std::string title, const glm::uvec2& contentSize = glm::uvec2{ 200 }) noexcept;
        virtual ~ScenePreview() noexcept;
        ScenePreview(const ScenePreview&) = delete;
        ScenePreview& operator=(const ScenePreview&) = delete;

        virtual expected<void, std::string> init(IScenePreviewDelegate& delegate) noexcept;
        virtual expected<void, std::string> shutdown() noexcept;

        expected<void, std::string> draw() noexcept;

    protected:
        OptionalRef<IAssetContext> getAssets() noexcept;
        expected<void, std::string> ensureScene() noexcept;
        Scene& getScene() noexcept;
        const Scene& getScene() const noexcept;
        bool hasScene() const noexcept;

        void setBounds(const BoundingBox& bounds) noexcept;
        void setActive(bool active) noexcept;
        bool isActive() const noexcept;

    private:
        std::string _title;
        glm::uvec2 _contentSize;
        OptionalRef<IScenePreviewDelegate> _delegate;
        std::shared_ptr<Scene> _scene;
        OptionalRef<Camera> _cam;
        Entity _camEntity;
        glm::vec3 _center;
        float _radius;
        glm::vec2 _pitchYaw;
        bool _active;

        float _fovy = glm::radians(45.F);
        float _dragSpeed = 0.01F;

        void updateCamera() noexcept;
        expected<void, std::string> drawContent() noexcept;
    };
}
