#include <darmok/assimp.hpp>
#include <darmok/color_fwd.hpp>
#include <darmok/convert.hpp>
#include <darmok/data.hpp>
#include <darmok/expected.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/protobuf/math.pb.h>
#include <darmok/shape.hpp>

#include <assimp/BaseImporter.h>
#include <assimp/IOSystem.hpp>
#include <assimp/Importer.hpp>
#include <assimp/config.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/gtx/component_wise.hpp>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace darmok
{
    namespace AssimpUtils
    {
        static uint8_t convertColorComp(ai_real v) noexcept
        {
            return 255 * v;
        }

        float getIntensity(const aiColor3D& c) noexcept
        {
            return glm::compMax(glm::vec3{c.r, c.g, c.b});
        }
    }; // namespace AssimpUtils

    std::string_view Converter<std::string_view, aiString>::run(const aiString& v) noexcept
    {
        return std::string_view{v.data, v.length};
    }

    std::string Converter<std::string, aiString>::run(const aiString& v) noexcept
    {
        return std::string{v.data, v.length};
    }

    glm::mat4 Converter<glm::mat4, aiMatrix4x4>::run(const aiMatrix4x4& v) noexcept
    {
        // the a,b,c,d in assimp is the row; the 1,2,3,4 is the column
        return glm::mat4{
            v.a1, v.b1, v.c1, v.d1,
            v.a2, v.b2, v.c2, v.d2,
            v.a3, v.b3, v.c3, v.d3,
            v.a4, v.b4, v.c4, v.d4};
    }

    glm::vec3 Converter<glm::vec3, aiVector3D>::run(const aiVector3D& v) noexcept
    {
        return glm::vec3{v.x, v.y, v.z};
    }

    glm::vec2 Converter<glm::vec2, aiVector2D>::run(const aiVector2D& v) noexcept
    {
        return glm::vec2{v.x, v.y};
    }

    Color Converter<Color, aiColor4D>::run(const aiColor4D& v) noexcept
    {
        return {
            AssimpUtils::convertColorComp(v.r),
            AssimpUtils::convertColorComp(v.g),
            AssimpUtils::convertColorComp(v.b),
            AssimpUtils::convertColorComp(v.a),
        };
    }

    Color3 Converter<Color3, aiColor3D>::run(const aiColor3D& v) noexcept
    {
        return {
            AssimpUtils::convertColorComp(v.r),
            AssimpUtils::convertColorComp(v.g),
            AssimpUtils::convertColorComp(v.b)};
    }

    protobuf::Polygon Converter<protobuf::Polygon, aiMesh>::run(const aiMesh& v) noexcept
    {
        auto const getVertex = [&v](size_t i)
        {
            return convert<protobuf::Vec3>(convert<glm::vec3>(v.mVertices[i]));
        };

        protobuf::Polygon polygon;
        auto& tris = *polygon.mutable_triangles();
        tris.Reserve(v.mNumFaces);
        for(size_t i = 0; i < v.mNumFaces; ++i)
        {
            auto const& face = v.mFaces[i];
            if(face.mNumIndices != 3)
            {
                continue;
            }
            auto& tri = *tris.Add();
            *tri.mutable_vertex1() = getVertex(face.mIndices[0]);
            *tri.mutable_vertex2() = getVertex(face.mIndices[1]);
            *tri.mutable_vertex3() = getVertex(face.mIndices[2]);
        }
        return polygon;
    };

    class RelativeAssimpIOStream final : public Assimp::IOStream
    {
      public:
        RelativeAssimpIOStream(FILE* file, std::string name)
            : _file(file), _name(std::move(name))
        {
        }

        ~RelativeAssimpIOStream() override
        {
            if(_file)
            {
                std::fclose(_file);
            }
        }

        size_t Read(void* buffer, size_t size, size_t count) override
        {
            return std::fread(buffer, size, count, _file);
        }

        size_t Write(const void* buffer, size_t size, size_t count) override
        {
            return std::fwrite(buffer, size, count, _file);
        }

        aiReturn Seek(size_t offset, aiOrigin origin) override
        {
            int whence = SEEK_SET;

            switch(origin)
            {
            case aiOrigin_SET:
                whence = SEEK_SET;
                break;
            case aiOrigin_CUR:
                whence = SEEK_CUR;
                break;
            case aiOrigin_END:
                whence = SEEK_END;
                break;
            }

            return _fseeki64(_file, static_cast<__int64>(offset), whence) == 0
                       ? aiReturn_SUCCESS
                       : aiReturn_FAILURE;
        }

        size_t Tell() const override
        {
            return static_cast<size_t>(_ftelli64(_file));
        }

        size_t FileSize() const override
        {
            auto position = _ftelli64(_file);
            _fseeki64(_file, 0, SEEK_END);
            auto size = _ftelli64(_file);
            _fseeki64(_file, position, SEEK_SET);
            return static_cast<size_t>(size);
        }

        void Flush() override
        {
            std::fflush(_file);
        }

      private:
        FILE* _file;
        std::string _name;
    };

    class RelativeAssimpIOSystem final : public Assimp::IOSystem
    {
      public:
        explicit RelativeAssimpIOSystem(std::filesystem::path basePath)
            : _basePath(std::move(basePath))
        {
        }

        bool Exists(const char* file) const override
        {
            return std::filesystem::exists(resolve(file));
        }

        char getOsSeparator() const override
        {
            return std::filesystem::path::preferred_separator;
        }

        Assimp::IOStream* Open(
            const char* file,
            const char* mode = "rb") override
        {
            auto path = resolve(file);
            auto filename = path.string();

            FILE* handle = std::fopen(filename.c_str(), mode);
            if(!handle)
            {
                return nullptr;
            }

            return new RelativeAssimpIOStream(handle, std::move(filename));
        }

        void Close(Assimp::IOStream* stream) override
        {
            delete stream;
        }

      private:
        std::filesystem::path resolve(const char* file) const
        {
            std::filesystem::path path(file);

            if(path.is_absolute())
            {
                return path;
            }

            return (_basePath / path).lexically_normal();
        }

        std::filesystem::path _basePath;
    };

    class AssimpLoaderImpl final
    {
      public:
        using Config = AssimpLoader::Config;
        using Result = AssimpLoader::Result;
        [[nodiscard]] bool supports(const std::filesystem::path& path) const noexcept;
        [[nodiscard]] Result loadFromFile(const std::filesystem::path& path, const Config& config = {}) const noexcept;
        [[nodiscard]] Result loadFromMemory(DataView data, const Config& config = {}) const noexcept;

      private:
        static unsigned int getImporterFlags(const Config& config = {}) noexcept;
        static std::shared_ptr<aiScene> fixScene(Assimp::Importer& importer) noexcept;
    };

    bool AssimpLoaderImpl::supports(const std::filesystem::path& path) const noexcept
    {
        Assimp::Importer const importer;
        return importer.IsExtensionSupported(path.extension().string());
    }

    unsigned int AssimpLoaderImpl::getImporterFlags(const Config& config) noexcept
    {
        auto flags = // aiProcess_CalcTangentSpace | // produces weird tangents, we use mikktspace instead
            aiProcess_Triangulate |
            aiProcess_JoinIdenticalVertices |
            aiProcess_SortByPType |
            aiProcess_GenSmoothNormals |
            aiProcess_GenBoundingBoxes |
            aiProcess_LimitBoneWeights |
            aiProcess_FlipUVs |
            // apply UnitScaleFactor to everything
            aiProcess_GlobalScale;

        if(config.leftHanded)
        {
            // assimp (and opengl) is right handed (+Z points towards the camera)
            // while bgfx (and darmok and directx) is left handed (+Z points away from the camera)
            flags |= aiProcess_MakeLeftHanded;
        }
        if(config.populateArmature)
        {
            flags |= aiProcess_PopulateArmatureData;
        }
        return flags;
    }

    AssimpLoader::Result AssimpLoaderImpl::loadFromFile(const std::filesystem::path& path, const Config& config) const noexcept
    {
        return catchExceptions([&] -> Result
        {
            Assimp::Importer importer;
            if(!config.format.empty() && importer.GetImporter(config.format.c_str()) != nullptr)
            {
                // a scene read directly with the hint importer is not owned by the importer, so it would
                // not get the post processing, read it from memory with the format as a hint instead
                auto dataResult = Data::fromFile(path);
                if(!dataResult)
                {
                    return unexpected{dataResult.error()};
                }
                auto memConfig = config;
                if(memConfig.basePath.empty())
                {
                    memConfig.basePath = path.parent_path().string();
                }
                return loadFromMemory(dataResult.value(), memConfig);
            }
            const aiScene* ptr = importer.ReadFile(path.string(), getImporterFlags(config));
            if(ptr == nullptr)
            {
                return unexpected{importer.GetErrorString()};
            }
            return fixScene(importer);
        });
    }

    AssimpLoader::Result AssimpLoaderImpl::loadFromMemory(DataView data, const Config& config) const noexcept
    {
        static const std::string_view extSep = ".";
        Assimp::Importer importer;
        if(!config.basePath.empty())
        {
            auto path = std::filesystem::path(config.basePath) / "file";
            if(!config.format.empty())
            {
                if(!config.format.starts_with(extSep))
                {
                    path += extSep;
                }
                path += config.format;
            }
            importer.SetPropertyString("sourceFilePath", path.string());

            importer.SetIOHandler(
                new RelativeAssimpIOSystem(config.basePath));
        }

        return catchExceptions([&] -> Result
        {
            const auto* ptr = importer.ReadFileFromMemory(data.ptr(), data.size(), getImporterFlags(config), config.format.c_str());
            if(ptr == nullptr)
            {
                return unexpected{importer.GetErrorString()};
            }
            return fixScene(importer);
        });
    }

    std::shared_ptr<aiScene> AssimpLoaderImpl::fixScene(Assimp::Importer& importer) noexcept
    {
        auto* scene = importer.GetOrphanedScene();

        // https://github.com/assimp/assimp/issues/3240
        auto scale = importer.GetPropertyFloat(AI_CONFIG_GLOBAL_SCALE_FACTOR_KEY, 1.0F);
        scale *= importer.GetPropertyFloat(AI_CONFIG_APP_SCALE_KEY, 1.0F);

        // scale camera clip planes, seems to be an assimp bug
        for(auto i = 0; std::cmp_less(i, scene->mNumCameras); ++i)
        {
            auto* cam = scene->mCameras[i];
            cam->mClipPlaneNear *= scale;
            cam->mClipPlaneFar *= scale;
        }

        // scale light parameters
        for(auto i = 0; std::cmp_less(i, scene->mNumLights); ++i)
        {
            auto* light = scene->mLights[i];
            light->mColorAmbient = light->mColorAmbient * scale;
            light->mColorDiffuse = light->mColorDiffuse * scale;
            light->mColorSpecular = light->mColorSpecular * scale;
            light->mAttenuationLinear /= scale;
            light->mAttenuationQuadratic /= scale * scale;
        }
        return std::shared_ptr<aiScene>(scene);
    }

    void AssimpLoader::Config::setPath(const std::filesystem::path& path) noexcept
    {
        basePath = path.parent_path().string();
        format = path.extension().string();
    }

    AssimpLoader::AssimpLoader() noexcept
        : _impl{std::make_unique<AssimpLoaderImpl>()}
    {
    }

    AssimpLoader::~AssimpLoader() noexcept = default;

    bool AssimpLoader::supports(const std::filesystem::path& path) const noexcept
    {
        return _impl->supports(path);
    }

    AssimpLoader::Result AssimpLoader::loadFromFile(const std::filesystem::path& path, const Config& config) const noexcept
    {
        return _impl->loadFromFile(path, config);
    }

    AssimpLoader::Result AssimpLoader::loadFromMemory(DataView data, const Config& config) const noexcept
    {
        return _impl->loadFromMemory(data, config);
    }
} // namespace darmok
