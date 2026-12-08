#pragma once

#include <darmok/vertex_fwd.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/program.hpp>
#include <darmok/scene_assimp.hpp>
#include <darmok/image.hpp>
#include <darmok/texture.hpp>
#include <darmok/glm.hpp>
#include <darmok/assimp.hpp>

#include <darmok/protobuf.hpp>
#include <darmok/protobuf/scene.pb.h>
#include <darmok/protobuf/asset.pb.h>
#include <darmok/protobuf/mesh.pb.h>
#include <darmok/protobuf/material.pb.h>
#include <darmok/protobuf/texture.pb.h>
#include <darmok/protobuf/light.pb.h>
#include <darmok/protobuf/assimp.pb.h>
#include <darmok/protobuf/skeleton.pb.h>
#include <darmok/protobuf/varying.pb.h>
#include <darmok/protobuf/camera.pb.h>

#include <string_view>
#include <memory>
#include <vector>
#include <unordered_map>
#include <optional>
#include <filesystem>

#include <bgfx/bgfx.h>
#include <assimp/material.h>
#include <nlohmann/json.hpp>
#include <bx/allocator.h>
#include <bx/file.h>

struct aiNode;
struct aiMaterial;
struct aiMesh;
struct aiScene;
struct aiCamera;
struct aiLight;
struct aiBone;

namespace Assimp
{
    class Importer;
}

namespace darmok
{
    class IImageLoader;
    class IDataLoader;
    class IProgramLoader;
    class Image;
    class Data;
    class VertexDataWriter;

    class AssimpSceneDefinitionConverterImpl final
    {
    public:
        using ImportConfig = protobuf::AssimpSceneImportConfig;
        using Definition = protobuf::Scene;
        using MeshSource = protobuf::MeshSource;
        using ArmatureDefinition = protobuf::Armature;
        using TransformDefinition = protobuf::Transform;
        using CameraDefinition = protobuf::Camera;
        using RenderableDefinition = protobuf::Renderable;
        using SkinnableDefinition = protobuf::Skinnable;
        using MaterialDefinition = protobuf::Material;
        using TextureSource = protobuf::TextureSource;
        using TextureType = protobuf::MaterialTexture::Type;
        using Message = google::protobuf::Message;

        AssimpSceneDefinitionConverterImpl(const aiScene& assimpScene, Definition& sceneDef, const ImportConfig& config,
            bx::AllocatorI& alloc, OptionalRef<ITextureSourceLoader> texLoader = nullptr, OptionalRef<IProgramSourceLoader> progLoader = nullptr) noexcept;
        static std::vector<std::string> getDependencies(const aiScene& scene) noexcept;
        void addTexture(const std::string& path, const TextureSource& source) noexcept;
        /// converts the scene, it yields in the middle (between meshes and nodes) so that
        /// it can be stopped and other tasks can run: on the queue if there is one
        Task<expected<void, std::string>> run(std::stop_token stop, OptionalRef<ICallQueue> queue = nullptr) noexcept;
    private:
        bx::AllocatorI& _allocator;
        std::unordered_map<std::string, TextureSource> _loadedTextures;
        OptionalRef<ITextureSourceLoader> _texLoader;
        OptionalRef<IProgramSourceLoader> _progLoader;
        const aiScene& _assimpScene;
		SceneDefinitionWrapper _scene;
        ImportConfig _config;

        struct AssimpMaterialTexture final
        {
            aiTextureType assimpType;
            unsigned int assimpIndex;
            protobuf::MaterialTexture::Type darmokType;
        };

        static const std::vector<AssimpMaterialTexture> _materialTextures;

        std::unordered_map<const aiMesh*, std::string> _meshPaths;
        std::unordered_map<const aiMesh*, std::string> _armaturePaths;
        std::unordered_map<const aiMaterial*, std::string> _materialPaths;
        std::unordered_set<std::string> _texturePaths;

        static float getLightRange(const glm::vec3& attenuation) noexcept;
        static std::vector<std::string> getTexturePaths(const aiScene& scene) noexcept;

        expected<std::string, std::string> getMesh(int index) noexcept;
        std::string getArmature(int index) noexcept;
        std::string getMaterial(int index) noexcept;
        std::string getTexture(const aiMaterial& assimpMat, aiTextureType type, unsigned int index, bool srgb) noexcept;
        bool loadTexture(const std::string& path, bool srgb) noexcept;
        // color textures are stored gamma encoded, the rest (normals, metallic/roughness, occlusion...) are linear data
        static bool isSrgbTexture(protobuf::MaterialTexture::Type type) noexcept;

        // creates the entity of a node, 0 if the node is skipped
        EntityId addNode(const aiNode& assimpNode, EntityId parentEntity) noexcept;
        void updateNodeComponents(EntityId entity, const aiNode& assimpNode) noexcept;
        void updateMaterial(MaterialDefinition& matDef, const aiMaterial& assimpMat) noexcept;
        expected<bool, std::string> updateMesh(MeshSource& meshSrc, const aiMesh& assimpMesh) noexcept;
        void updateArmature(ArmatureDefinition& armDef, const aiMesh& assimpMesh) noexcept;
        void updateCamera(EntityId entity, const aiCamera& assimpCam) noexcept;
        void updateLight(EntityId entity, const aiLight& assimpLight) noexcept;

        bool updateBoneData(const std::vector<aiBone*>& bones, VertexDataWriter& writer) const noexcept;
        expected<void, std::string> addMeshComponents(EntityId entity, int index, bool addChild) noexcept;
    };

    class AssimpSceneDefinitionLoaderImpl final
    {
    public:
        using Config = protobuf::AssimpSceneImportConfig;
        using Model = protobuf::Scene;
        using Result = expected<std::shared_ptr<Model>, std::string>;
        AssimpSceneDefinitionLoaderImpl(bx::AllocatorI& allocator, OptionalRef<ITextureSourceLoader> texLoader = nullptr) noexcept;
        void setConfig(const Config& config) noexcept;
        bool supports(const std::filesystem::path& path) const noexcept;
        Result operator()(const std::filesystem::path& path, const Data& data);
        /// loads the data and the textures with the async loaders, the assimp parsing
        /// and the conversion run on workers
        Task<Result> loadAsync(std::stop_token stop, IDataLoader& dataLoader, OptionalRef<ICallQueue> queue, std::filesystem::path path);

    private:
        using Textures = std::unordered_map<std::string, protobuf::TextureSource>;
        Task<Result> convert(std::stop_token stop, OptionalRef<ICallQueue> queue, const aiScene& scene, const Textures& textures);

        Config _config;
        bx::AllocatorI& _allocator;
        OptionalRef<ITextureSourceLoader> _texLoader;
        AssimpLoader _assimpLoader;
    };

    class AssimpSceneFileImporterImpl final
    {
    public:
        using Input = FileImportInput;
        using ImportConfig = FileImportConfig;
        using Effect = FileImportEffect;
        using AssimpConfig = protobuf::AssimpSceneImportConfig;
        using CompilerConfig = SceneDefinitionCompilerConfig;
        using OutputFormat = protobuf::Format;
        using Definition = protobuf::Scene;

        AssimpSceneFileImporterImpl(bx::AllocatorI& alloc);

        const std::string& getName() const noexcept;
        void setLogOutput(OptionalRef<std::ostream> log) noexcept;
        expected<Effect, std::string> prepare(const Input& input) noexcept;
        Task<expected<void, std::string>> run(std::stop_token stop, const Input& input, ImportConfig& config) noexcept;

        void setBgfxShadercPath(const std::filesystem::path& path) noexcept;
        void addBgfxShaderIncludePath(const std::filesystem::path& path) noexcept;
        void addSlangShaderIncludePath(const std::filesystem::path& path) noexcept;
    private:
        bx::AllocatorI& _alloc;
        bx::FileReader _fileReader;
        FileDataLoader _dataLoader;
        ImageTextureSourceLoader _texLoader;
        DataProgramDefinitionLoader _progLoader;
        AssimpLoader _assimpLoader;

        std::optional<AssimpConfig> _currentConfig;
        OutputFormat _outputFormat = OutputFormat::Binary;
        std::shared_ptr<aiScene> _currentScene;
        CompilerConfig _defaultCompilerConfig;
        std::optional<CompilerConfig> _compilerConfig;

		using ReadProgramCompilerConfig = ProgramCompilerConfig::ReadConfig;

        expected<void, std::string> loadConfig(const nlohmann::ordered_json& json, const ReadProgramCompilerConfig& progReadConfig, AssimpConfig& config) noexcept;
    };
}
