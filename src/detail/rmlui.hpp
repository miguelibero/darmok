#pragma once

#include <RmlUi/Core.h>
#include <bgfx/bgfx.h>
#include <bx/bx.h>
#include <darmok/collection.hpp>
#include <darmok/data.hpp>
#include <darmok/input.hpp>
#include <darmok/material.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/render_chain.hpp>
#include <darmok/rmlui_fwd.hpp>
#include <darmok/window.hpp>
#include <memory>
#include <optional>
#include <unordered_map>
#include <variant>
#include <vector>

namespace darmok
{
    class App;
    class Program;
    class Mesh;
    class Texture;
    class Camera;
    class RmluiCanvas;
    struct CameraRenderContext;
    struct Viewport;
    struct TextureAtlasBounds;
    struct Rectangle;
    struct TextureAtlasElement;

    template <typename T>
    struct Converter<Rml::Vector2<T>, glm::vec<2, T>>
    {
        static Rml::Vector2<T> run(const glm::vec<2, T>& v) noexcept
        {
            return {v.x, v.y};
        }
    };

    template <typename T>
    struct Converter<glm::vec<2, T>, Rml::Vector2<T>>
    {
        static glm::vec<2, T> run(const Rml::Vector2<T>& v) noexcept
        {
            return {v.x, v.y};
        }
    };

    template <typename T>
    struct Converter<Rml::Vector3<T>, glm::vec<3, T>>
    {
        static Rml::Vector3<T> run(const glm::vec<3, T>& v) noexcept
        {
            return {v.x, v.y, v.z};
        }
    };

    template <typename T>
    struct Converter<glm::vec<3, T>, Rml::Vector3<T>>
    {
        static glm::vec<3, T> run(const Rml::Vector3<T>& v) noexcept
        {
            return {v.x, v.y, v.z};
        }
    };

    template <typename T>
    struct Converter<Rml::Vector4<T>, glm::vec<4, T>>
    {
        static Rml::Vector4<T> run(const glm::vec<4, T>& v) noexcept
        {
            return {v.x, v.y, v.z, v.w};
        }
    };

    template <typename T>
    struct Converter<glm::vec<4, T>, Rml::Vector4<T>>
    {
        static glm::vec<4, T> run(const Rml::Vector4<T>& v) noexcept
        {
            return {v.x, v.y, v.z, v.w};
        }
    };

    template <>
    struct Converter<glm::mat4, Rml::Matrix4f>
    {
        static glm::mat4 run(const Rml::Matrix4f& v) noexcept;
    };

    template <>
    struct Converter<Rml::Matrix4f, glm::mat4>
    {
        static Rml::Matrix4f run(const glm::mat4& v) noexcept;
    };

    template <>
    struct Converter<Rectangle, Rml::Rectanglef>
    {
        static Rectangle run(const Rml::Rectanglef& v) noexcept;
    };

    template <>
    struct Converter<Rml::Rectanglef, Rectangle>
    {
        static Rml::Rectanglef run(const Rectangle& v) noexcept;
    };

    template <>
    struct Converter<Color, Rml::Colourf>
    {
        static Color run(const Rml::Colourf& v) noexcept;
    };

    template <>
    struct Converter<Color, Rml::Colourb>
    {
        static Color run(const Rml::Colourb& v) noexcept;
    };

    template <>
    struct Converter<Rml::Colourf, Color>
    {
        static Rml::Colourf run(const Color& v) noexcept;
    };

    template <>
    struct Converter<Rml::Colourb, Color>
    {
        static Rml::Colourb run(const Color& v) noexcept;
    };

    class RmluiCanvasImpl;

    class RmluiRenderInterface final : public Rml::RenderInterface
    {
      public:
        RmluiRenderInterface(App& app, RmluiCanvasImpl& canvas) noexcept;

        Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex> vertices, Rml::Span<const int> indices) noexcept override;
        void RenderGeometry(Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation, Rml::TextureHandle texture) noexcept override;
        void ReleaseGeometry(Rml::CompiledGeometryHandle handle) noexcept override;

        Rml::TextureHandle LoadTexture(Rml::Vector2i& dimensions, const Rml::String& source) noexcept override;
        Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte> source, Rml::Vector2i dimensions) noexcept override;
        void ReleaseTexture(Rml::TextureHandle handle) noexcept override;

        void EnableScissorRegion(bool enable) noexcept override;
        void SetScissorRegion(Rml::Rectanglei region) noexcept override;

        void EnableClipMask(bool enable) noexcept override;
        void RenderToClipMask(Rml::ClipMaskOperation operation, Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation) noexcept override;

        void SetTransform(const Rml::Matrix4f* transform) noexcept override;

        Rml::LayerHandle PushLayer() noexcept override;
        void CompositeLayers(Rml::LayerHandle source, Rml::LayerHandle destination, Rml::BlendMode blendMode, Rml::Span<const Rml::CompiledFilterHandle> filters) noexcept override;
        void PopLayer() noexcept override;

        Rml::TextureHandle SaveLayerAsTexture() noexcept override;
        Rml::CompiledFilterHandle SaveLayerAsMaskImage() noexcept override;

        Rml::CompiledFilterHandle CompileFilter(const Rml::String& name, const Rml::Dictionary& params) noexcept override;
        void ReleaseFilter(Rml::CompiledFilterHandle filter) noexcept override;

        Rml::CompiledShaderHandle CompileShader(const Rml::String& name, const Rml::Dictionary& params) noexcept override;
        void RenderShader(Rml::CompiledShaderHandle shader, Rml::CompiledGeometryHandle geometry, Rml::Vector2f trans, Rml::TextureHandle texture) noexcept override;
        void ReleaseShader(Rml::CompiledShaderHandle shader) noexcept override;

        expected<void, std::string> renderCanvas(bgfx::Encoder& encoder) noexcept;
        expected<void, std::string> renderFrame(const CameraRenderContext& ctx, OptionalRef<Camera> cam = nullptr) noexcept;
        bgfx::ViewId renderReset(bgfx::ViewId viewId) noexcept;

      private:
        struct Layer final
        {
            bgfx::ViewId viewId = 0;
            FrameBuffer framebuffer;
        };

        struct FilterData final
        {
            enum class Type
            {
                MaskImage
            };
            Type type = Type::MaskImage;
            FrameBuffer framebuffer; // owns the framebuffer to keep the texture alive
        };

        struct GradientStop final
        {
            glm::vec4 color{0};
            float position = 0;
        };

        struct ShaderData final
        {
            enum class Type
            {
                LinearGradient,
                Unknown
            };
            Type type = Type::Unknown;
            glm::vec2 p0{0};
            glm::vec2 p1{0};
            bool repeating = false;
            std::unique_ptr<Texture> gradientTexture;
        };

        App& _app;
        RmluiCanvasImpl& _canvas;
        std::unique_ptr<Program> _program;
        UniformHandle _textureUniform;
        UniformHandle _dataUniform;
        UniformHandle _gradientUniform;
        UniformHandle _maskUniform;
        std::unordered_map<Rml::String, std::reference_wrapper<Texture>> _textureSources;
        std::unordered_map<Rml::TextureHandle, std::unique_ptr<Texture>> _textures;
        std::unordered_map<Rml::CompiledGeometryHandle, std::unique_ptr<Mesh>> _meshes;
        glm::mat4 _trans;
        glm::ivec4 _scissor;
        bool _scissorEnabled{false};
        OptionalRef<bgfx::Encoder> _encoder;
        std::unordered_map<Rml::CompiledFilterHandle, FilterData> _filters;
        std::unordered_map<Rml::CompiledShaderHandle, ShaderData> _shaders;
        // handles are never reused, the maps shrink when handles are released
        Rml::CompiledFilterHandle _nextFilterHandle = 1;
        Rml::CompiledShaderHandle _nextShaderHandle = 1;
        std::vector<Layer> _layers;
        size_t _maxLayerDepth = 1;
        bgfx::ViewId _baseViewId = 0;

        OptionalRef<Layer> getCurrentLayer() noexcept;
        [[nodiscard]] OptionalRef<const Layer> getCurrentLayer() const noexcept;

        static std::unique_ptr<Texture> bakeGradientTexture(
            const std::vector<GradientStop>& stops, bool repeating) noexcept;

        OptionalRef<Texture> getSpriteTexture(const Rml::Sprite& sprite) noexcept;
        glm::mat4 getTransformMatrix(const glm::vec2& position) noexcept;
        expected<void, std::string> renderSprite(const Rml::Sprite& sprite, const glm::vec2& position) noexcept;

        void submit(const glm::vec2& position, const OptionalRef<Texture>& texture) noexcept;
        void onError(std::string_view prefix, std::string_view msg) noexcept;
    };

    class RmluiSystemInterface final : public Rml::SystemInterface
    {
      public:
        RmluiSystemInterface(App& app) noexcept;
        void update(float deltaTime) noexcept;
        double GetElapsedTime() override;

        [[nodiscard]] const std::string& getMouseCursor() const noexcept;
        void SetMouseCursor(const Rml::String& name) noexcept override;

      private:
        double _elapsedTime{0};
        std::string _mouseCursor;
    };

    class IDataLoader;

    class RmluiFileInterface final : public Rml::FileInterface
    {
      public:
        RmluiFileInterface(App& app);
        Rml::FileHandle Open(const Rml::String& path) noexcept override;
        void Close(Rml::FileHandle file) noexcept override;
        size_t Read(void* buffer, size_t size, Rml::FileHandle file) noexcept override;
        bool Seek(Rml::FileHandle file, long offset, int origin) noexcept override;
        size_t Tell(Rml::FileHandle file) noexcept override;
        size_t Length(Rml::FileHandle file) noexcept override;
        bool LoadFile(const Rml::String& path, Rml::String& outData) noexcept override;

      private:
        struct Element
        {
            Data data;
            size_t position;
        };

        OptionalRef<IDataLoader> _dataLoader;
        using ElementMap = std::unordered_map<Rml::FileHandle, Element>;
        ElementMap _elements;

        OptionalRef<Element> find(Rml::FileHandle file) noexcept;
    };

    class RmluiRendererImpl;
    class RmluiSceneComponentImpl;
    class RmluiCanvas;
    class Transform;

    class RmluiCanvasImpl final
    {
      public:
        using MousePositionMode = RmluiCanvasMousePositionMode;
        using Definition = RmluiCanvas::Definition;

        RmluiCanvasImpl(RmluiCanvas& canvas, const std::string& name, const std::optional<glm::uvec2>& size = std::nullopt) noexcept;
        ~RmluiCanvasImpl() noexcept;

        expected<void, std::string> load(const Definition& def, IComponentLoadContext& context) noexcept;
        expected<void, std::string> init(App& app, RmluiSceneComponentImpl& comp) noexcept;
        expected<void, std::string> shutdown() noexcept;
        bool update(float deltaTime) noexcept;
        bgfx::ViewId renderReset(bgfx::ViewId viewId) noexcept;
        expected<void, std::string> render(bgfx::Encoder& encoder) noexcept;
        expected<void, std::string> afterRender(const CameraRenderContext& ctx) noexcept;

        void setCamera(const OptionalRef<Camera>& camera) noexcept;
        [[nodiscard]] const OptionalRef<Camera>& getCamera() const noexcept;
        [[nodiscard]] OptionalRef<Camera> getCurrentCamera() const noexcept;
        [[nodiscard]] OptionalRef<Texture> getFrameTexture() const noexcept;

        [[nodiscard]] const std::string& getName() const noexcept;

        void setVisible(bool visible) noexcept;
        [[nodiscard]] bool isVisible() const noexcept;

        void setMousePositionMode(MousePositionMode mode) noexcept;
        [[nodiscard]] MousePositionMode getMousePositionMode() const noexcept;

        [[nodiscard]] const std::optional<glm::uvec2>& getSize() const noexcept;
        void setSize(const std::optional<glm::uvec2>& size) noexcept;
        [[nodiscard]] glm::uvec2 getCurrentSize() const noexcept;

        [[nodiscard]] const glm::vec3& getOffset() const noexcept;
        void setOffset(const glm::vec3& offset) noexcept;

        Rml::Context& getContext();
        [[nodiscard]] const Rml::Context& getContext() const;

        [[nodiscard]] bool isInputEnabled() const noexcept;
        void setInputEnabled(bool enabled) noexcept;

        void setScrollBehavior(Rml::ScrollBehavior behaviour, float speedFactor) noexcept;

        void applyViewportMousePositionDelta(const glm::vec2& delta) noexcept;
        void setViewportMousePosition(const glm::vec2& position) noexcept;
        [[nodiscard]] glm::vec2 getViewportMousePosition() const noexcept;

        [[nodiscard]] const glm::vec2& getMousePosition() const noexcept;
        void setMousePosition(const glm::vec2& position) noexcept;

        void processKey(Rml::Input::KeyIdentifier key, int state, bool down) noexcept;
        void processTextInput(const Rml::String& str) noexcept;
        void processMouseLeave() noexcept;
        void processMouseWheel(const Rml::Vector2f& val, int keyState) noexcept;
        void processMouseButton(int num, int keyState, bool down) noexcept;

        [[nodiscard]] OptionalRef<const Rml::Sprite> getMouseCursorSprite() const noexcept;

        void setDelegate(IRmluiCanvasDelegate& dlg) noexcept;
        void setDelegate(std::unique_ptr<IRmluiCanvasDelegate>&& dlg) noexcept;
        [[nodiscard]] OptionalRef<IRmluiCanvasDelegate> getDelegate() const noexcept;

        bool onCustomEvent(Rml::Event& event, const std::string& value, Rml::Element& element);
        bool loadScript(Rml::ElementDocument& doc, std::string_view content, std::string_view sourcePath, int sourceLine);

        [[nodiscard]] glm::mat4 getRenderMatrix() const noexcept;
        [[nodiscard]] std::optional<float> getForcedDepth() const noexcept;

        Rml::DataModelConstructor createDataModel(const std::string& name);
        Rml::DataModelConstructor getDataModel(const std::string& name) noexcept;
        bool removeDataModel(const std::string& name) noexcept;
        Rml::DataTypeRegister& getDefaultDataTypeRegister();

        [[nodiscard]] uint64_t getDefaultTextureFlags() const noexcept;
        void setDefaultTextureFlags(uint64_t flags) noexcept;
        [[nodiscard]] uint64_t getTextureFlags(const std::string& source) const noexcept;
        void setTextureFlags(const std::string& source, uint64_t flags) noexcept;

        void configureView(bgfx::ViewId viewId) const noexcept;

      private:
        RmluiCanvas& _canvas;
        std::unique_ptr<RmluiRenderInterface> _render;
        // std::optional<RmluiRenderInterface> _render;

        OptionalRef<Rml::Context> _context;
        OptionalRef<RmluiSceneComponentImpl> _comp;
        OptionalRef<Camera> _cam;
        OptionalRef<Camera> _defaultCam;
        bool _inputEnabled{false};
        glm::vec2 _mousePosition;
        bool _visible{true};
        std::optional<glm::uvec2> _size;
        glm::vec3 _offset;
        std::string _name;
        MousePositionMode _mousePositionMode{MousePositionMode::Relative};
        std::optional<FrameBuffer> _frameBuffer;
        OptionalRef<IRmluiCanvasDelegate> _delegate;
        std::unique_ptr<IRmluiCanvasDelegate> _delegatePtr;
        std::unordered_map<std::string, std::unique_ptr<Rml::DataTypeRegister>> _dataTypeRegisters;
        OptionalRef<Rml::DataTypeRegister> _defaultDataTypeRegister;
        uint64_t _defaultTextureFlags;
        std::unordered_map<std::string, uint64_t> _textureFlags;

        bool updateCurrentSize() noexcept;
        void updateDefaultCamera() noexcept;

        [[nodiscard]] glm::mat4 getModelMatrix() const noexcept;
        [[nodiscard]] glm::mat4 getProjectionMatrix() const noexcept;
        [[nodiscard]] OptionalRef<Transform> getTransform() const noexcept;
        void doShutdown() noexcept;
        [[nodiscard]] std::string getViewName() const noexcept;
        [[nodiscard]] glm::mat4 getDefaultProjectionMatrix() const noexcept;
    };

    class Transform;

    class RmluiEventForwarder final : public Rml::EventListener
    {
      public:
        RmluiEventForwarder(const std::string& value, Rml::Element& element) noexcept;
        ~RmluiEventForwarder() noexcept override;
        void remove() noexcept;
        void ProcessEvent(Rml::Event& event) override;
        Rml::Element& getElement() noexcept;
        [[nodiscard]] const std::string& getValue() const noexcept;

      private:
        std::string _value;
        Rml::Element& _element;
        static const std::string _eventAttrPrefix;
    };

    class RmluiPlugin final : Rml::Plugin, Rml::EventListenerInstancer, Rml::ElementInstancer
    {
      public:
        ~RmluiPlugin() noexcept override;
        static std::shared_ptr<RmluiPlugin> getInstance(App& app) noexcept;
        static std::weak_ptr<RmluiPlugin> getWeakInstance() noexcept;
        RmluiSystemInterface& getSystem() noexcept;

        void addComponent(RmluiSceneComponentImpl& comp) noexcept;
        bool removeComponent(const RmluiSceneComponentImpl& comp) noexcept;

        void onCustomEvent(Rml::Event& event, const std::string& value, Rml::Element& element);

        bool loadScript(Rml::ElementDocument& doc, std::string_view content, std::string_view sourcePath, int sourceLine = -1);
        bool loadExternalScript(Rml::ElementDocument& doc, const std::string& sourcePath);

        void recycleRender(std::unique_ptr<RmluiRenderInterface>&& render) noexcept;

      private:
        RmluiPlugin(App& app) noexcept;
        static std::weak_ptr<RmluiPlugin> _instance;
        App& _app;
        RmluiSystemInterface _system;
        RmluiFileInterface _file;
        std::vector<std::unique_ptr<RmluiEventForwarder>> _eventForwarders;
        std::vector<std::reference_wrapper<RmluiSceneComponentImpl>> _components;
        std::vector<std::unique_ptr<RmluiRenderInterface>> _renders;

        Rml::EventListener* InstanceEventListener(const Rml::String& value, Rml::Element* element) override;
        void OnDocumentUnload(Rml::ElementDocument* doc) noexcept override;

        Rml::ElementPtr InstanceElement(Rml::Element* parent, const Rml::String& tag, const Rml::XMLAttributes& attributes) noexcept override;
        void ReleaseElement(Rml::Element* element) noexcept override;
    };

    class RmluiDocument final : public Rml::ElementDocument
    {
      public:
        RmluiDocument(RmluiPlugin& plugin, const Rml::String& tag);
        void LoadInlineScript(const Rml::String& content, const Rml::String& sourcePath, int sourceLine) override;
        void LoadExternalScript(const Rml::String& sourcePath) override;

      private:
        RmluiPlugin& _plugin;
    };

    class RmluiSceneComponentImpl final : ITypeKeyboardListener<RmluiSceneComponentImpl>, ITypeMouseListener<RmluiSceneComponentImpl>
    {
      public:
        using Definition = RmluiSceneComponent::Definition;
        ~RmluiSceneComponentImpl() override;

        expected<void, std::string> init(Scene& scene, App& app) noexcept;
        expected<void, std::string> load(const Definition& def, IComponentLoadContext& context) noexcept;
        expected<void, std::string> shutdown() noexcept;
        expected<void, std::string> update(float deltaTime) noexcept;
        expected<bgfx::ViewId, std::string> renderReset(bgfx::ViewId viewId) noexcept;

        RmluiSystemInterface& getRmluiSystem() noexcept;
        [[nodiscard]] const OptionalRef<Scene>& getScene() const noexcept;

        [[nodiscard]] int getKeyModifierState() const noexcept;

        void onCustomEvent(Rml::Event& event, const std::string& value, Rml::Element& element);
        bool loadScript(Rml::ElementDocument& doc, std::string_view content, std::string_view sourcePath, int sourceLine);

        void recycleRender(std::unique_ptr<RmluiRenderInterface>&& render) noexcept;

      private:
        OptionalRef<Scene> _scene;
        OptionalRef<App> _app;
        std::shared_ptr<RmluiPlugin> _plugin;

        void onCanvasConstructed(EntityRegistry& registry, Entity entity);
        void onCanvasDestroyed(EntityRegistry& registry, Entity entity);

        using KeyboardMap = std::unordered_map<KeyboardKey, Rml::Input::KeyIdentifier>;
        static const KeyboardMap& getKeyboardMap() noexcept;

        using KeyboardModifierMap = std::unordered_map<std::variant<KeyboardModifier, KeyboardKey>, Rml::Input::KeyModifier>;
        static const KeyboardModifierMap& getKeyboardModifierMap() noexcept;

        expected<void, std::string> onKeyboardKey(KeyboardKey key, const KeyboardModifiers& modifiers, bool down) noexcept override;
        expected<void, std::string> onKeyboardChar(char32_t chr) noexcept override;
        expected<void, std::string> onMouseActive(bool active) noexcept override;
        expected<void, std::string> onMousePositionChange(const glm::vec2& delta, const glm::vec2& absolute) noexcept override;
        expected<void, std::string> onMouseScrollChange(const glm::vec2& delta, const glm::vec2& absolute) noexcept override;
        expected<void, std::string> onMouseButton(MouseButton button, bool down) noexcept override;
    };

    class RmluiRendererImpl final
    {
      public:
        expected<void, std::string> init(Camera& cam, Scene& scene, App& app) noexcept;
        expected<void, std::string> shutdown() noexcept;
        expected<bgfx::ViewId, std::string> renderReset(bgfx::ViewId viewId) noexcept;
        expected<void, std::string> afterRender(const CameraRenderContext& ctx) noexcept;
        expected<void, std::string> render() noexcept;

      private:
        OptionalRef<Camera> _cam;
        OptionalRef<Scene> _scene;
    };
} // namespace darmok
