#pragma once

#include <darmok/utils.hpp>
#include <darmok/string.hpp>
#include <darmok/glm.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok-editor/asset_fwd.hpp>

#include <imgui.h>

struct aiScene;
struct aiMesh;

namespace darmok
{
	class Window;
    class ConstSceneDefinitionWrapper;
    class Texture;
    class ITextureLoader;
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

        bool drawAsset(const char* label, bool selected = false, AssetType type = AssetType::Unknown);

        using FieldDescriptor = google::protobuf::FieldDescriptor;
        using Message = google::protobuf::Message;

        void drawReferenceInput(const char* label, std::string& value) noexcept;

        ReferenceInputAction drawAssetReferenceInput(const char* label, std::string& assetPath, const char* dragType = nullptr);
        ReferenceInputAction drawProtobufAssetReferenceInput(const char* label, const FieldDescriptor& field, Message& msg, const char* dragType = nullptr) noexcept;
        ReferenceInputAction drawProtobufAssetReferenceInput(const char* label, const char* field, Message& msg, const char* dragType = nullptr) noexcept;

        ReferenceInputAction drawTextureReferenceInput(const char* label, std::string& assetPath, std::shared_ptr<Texture>& tex, ITextureLoader& loader, const glm::vec2& maxSize = {});

        ReferenceInputAction drawEntityReferenceInput(const char* label, EntityId& entity, OptionalRef<ConstSceneDefinitionWrapper> sceneDef = std::nullopt) noexcept;
        ReferenceInputAction drawProtobufEntityReferenceInput(const char* label, const FieldDescriptor& field, Message& msg, OptionalRef<ConstSceneDefinitionWrapper> sceneDef = std::nullopt) noexcept;
        ReferenceInputAction drawProtobufEntityReferenceInput(const char* label, const char* field, Message& msg, OptionalRef<ConstSceneDefinitionWrapper> sceneDef = std::nullopt) noexcept;

        bool drawProtobufInputs(const std::unordered_map<std::string, std::string>& labels, Message& msg) noexcept;
        bool drawProtobufInput(const char* label, const FieldDescriptor& field, Message& msg) noexcept;
        bool drawProtobufInput(const char* label, const char* field, Message& msg) noexcept;
        bool drawProtobufSliderInput(const char* label, const FieldDescriptor& field, Message& msg, double min, double max) noexcept;
        bool drawProtobufSliderInput(const char* label, const char* field, Message& msg, double min, double max) noexcept;
        bool drawProtobufEnumInput(const char* label, const FieldDescriptor& field, Message& msg, std::optional<ComboOptions> options = std::nullopt) noexcept;
        bool drawProtobufEnumInput(const char* label, const char* field, Message& msg, std::optional<ComboOptions> options = std::nullopt) noexcept;

        void drawBuffer(const FrameBuffer& buffer, const glm::uvec2& size = {}) noexcept;
        void drawTexture(const Texture& tex, const glm::uvec2& size = {}) noexcept;
        void drawTexturePreview(const Texture& tex, const glm::uvec2& maxSize = {}) noexcept;
        bool drawToggleButton(const char* label, bool* active) noexcept;
        void drawError(const char* msg) noexcept;
        void drawProtobufError(const google::protobuf::Any& def, const std::string& error) noexcept;
        bool beginFrame(const char* name) noexcept;
        void endFrame() noexcept;

        ConfirmPopupAction drawConfirmPopup(const char* title, const char* text) noexcept;
        bool drawErrorPopup(const char* title, const char* text) noexcept;
        glm::uvec2 getAvailableContentRegion() noexcept;
    };

    struct SceneFileInput
    {
        std::filesystem::path path;
        std::shared_ptr<aiScene> scene;

        SceneFileInput(const std::string& label = "Load Scene from file") noexcept;
        expected<bool, std::string> draw(EditorApp& app) noexcept;

    private:
        std::string _label;
    };

    struct MeshFileInput final : public SceneFileInput
    {
        OptionalRef<aiMesh> mesh;

        MeshFileInput(const std::string& label = "Load Mesh from file") noexcept;
        expected<bool, std::string> draw(EditorApp& app) noexcept;

    private:
        std::string _label;
        size_t _meshIndex = -1;
    };
}
