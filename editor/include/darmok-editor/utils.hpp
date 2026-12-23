#pragma once

#include <darmok/utils.hpp>
#include <darmok/string.hpp>
#include <darmok/glm.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf/program.pb.h>
#include <darmok/protobuf/input.pb.h>
#include <google/protobuf/repeated_ptr_field.h>
#include <darmok-editor/asset_fwd.hpp>

#include <imgui.h>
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
    class IProgramFromDefinitionLoader;
    class FrameBuffer;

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
        bool beginFrame(const char* name) noexcept;
        void endFrame() noexcept;

        ConfirmPopupAction drawConfirmPopup(const char* title, const char* text) noexcept;
        bool drawErrorPopup(const char* title, const char* text) noexcept;
        bool drawProgressPopup(const char* title, const char* text, float fraction) noexcept;
        glm::uvec2 getAvailableContentRegion() noexcept;
    };
}
