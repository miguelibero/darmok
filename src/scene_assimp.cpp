#include "detail/scene_assimp.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>

#include <darmok/data.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/image.hpp>
#include <darmok/material.hpp>
#include <darmok/math.hpp>
#include <darmok/mesh_assimp.hpp>
#include <darmok/mesh_core.hpp>
#include <darmok/program_core.hpp>
#include <darmok/scene_assimp.hpp>
#include <darmok/shape.hpp>
#include <darmok/skeleton_assimp.hpp>
#include <darmok/string.hpp>
#include <darmok/transform.hpp>
#include <darmok/vertex.hpp>

#include <assimp/GltfMaterial.h>
#include <assimp/scene.h>
#include <assimp/vector3.h>

#include <assimp/color4.h>
#include <assimp/defs.h>
#include <assimp/light.h>
#include <assimp/material.h>
#include <assimp/matrix4x4.h>
#include <assimp/types.h>
#include <bgfx/defines.h>
#include <cmath>
#include <cstddef>
#include <darmok/assimp.hpp>
#include <darmok/color_fwd.hpp>
#include <darmok/convert.hpp>
#include <darmok/expected.hpp>
#include <darmok/image_fwd.hpp>
#include <darmok/loader.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/protobuf/light.pb.h>
#include <darmok/protobuf/material.pb.h>
#include <darmok/protobuf/math.pb.h>
#include <darmok/scene_fwd.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/skeleton.hpp>
#include <darmok/task.hpp>
#include <darmok/texture.hpp>
#include <entt/entity/entity.hpp>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/matrix.hpp>
#include <google/protobuf/repeated_ptr_field.h>
#include <magic_enum/magic_enum.hpp>
#include <memory>
#include <nlohmann/json_fwd.hpp>
#include <ostream>
#include <regex>
#include <string>
#include <utility>
#include <vector>

namespace darmok
{
    namespace AssimpUtils
    {
        static bool match(const std::string& str, const google::protobuf::RepeatedPtrField<std::string>& regexes) noexcept
        {
            for(const auto& regex : regexes)
            {
                if(std::regex_match(str, std::regex{regex}))
                {
                    return true;
                }
            }
            return false;
        }
    }; // namespace AssimpUtils

    AssimpSceneDefinitionLoaderImpl::AssimpSceneDefinitionLoaderImpl(bx::AllocatorI& allocator, OptionalRef<ITextureSourceLoader> texLoader) noexcept
        : _allocator{allocator}, _texLoader{std::move(texLoader)}
    {
    }

    void AssimpSceneDefinitionLoaderImpl::setConfig(const Config& config) noexcept
    {
        _config = config;
    }

    bool AssimpSceneDefinitionLoaderImpl::supports(const std::filesystem::path& path) const noexcept
    {
        return _assimpLoader.supports(path);
    }

    AssimpSceneDefinitionLoaderImpl::Result AssimpSceneDefinitionLoaderImpl::decode(const std::filesystem::path& path, const Data& data)
    {
        AssimpLoader::Config config;
        config.setPath(path);
        auto sceneResult = _assimpLoader.loadFromMemory(data, config);
        if(!sceneResult)
        {
            return unexpected{sceneResult.error()};
        }
        auto outcome = blockOn(convert(std::stop_token{}, **sceneResult, {}));
        if(!outcome)
        {
            return unexpected<std::string>{"task stopped"};
        }
        return std::move(outcome).value();
    }

    Task<AssimpSceneDefinitionLoaderImpl::Result> AssimpSceneDefinitionLoaderImpl::convert(std::stop_token stop, const aiScene& scene, const Textures& textures)
    {
        auto model = std::make_shared<Model>();
        AssimpSceneDefinitionConverter converter{scene, *model, _config, _allocator, _texLoader};
        for(const auto& [path, source] : textures)
        {
            converter.addTexture(path, source);
        }
        auto result = co_await converter.run(stop);
        if(!result)
        {
            co_return unexpected{std::move(result).error()};
        }
        co_return model;
    }

    Task<AssimpSceneDefinitionLoaderImpl::Result> AssimpSceneDefinitionLoaderImpl::loadAsync(std::stop_token stop, IDataLoader& dataLoader, std::filesystem::path path)
    {
        auto dataResult = co_await dataLoader.loadAsync(stop, path);
        if(!dataResult)
        {
            co_return unexpected{std::move(dataResult).error()};
        }

        AssimpLoader::Config config;
        config.setPath(path);
        auto sceneResult = _assimpLoader.loadFromMemory(dataResult.value(), config);

        if(!sceneResult)
        {
            co_return unexpected{std::move(sceneResult).error()};
        }
        auto const scene = std::move(sceneResult).value();

        // external textures are loaded all at the same time by the texture loader's own async load,
        // one that fails is left out and the converter reports it
        Textures textures;
        if(_texLoader)
        {
            std::vector<std::string> paths;
            std::vector<Task<ITextureSourceLoader::Result>> tasks;
            for(auto const& dep : AssimpSceneDefinitionConverter::getDependencies(*scene))
            {
                if(std::find(paths.begin(), paths.end(), dep) != paths.end())
                {
                    continue;
                }
                paths.push_back(dep);
                tasks.push_back(_texLoader->loadAsync(stop, dep));
            }
            auto results = co_await whenAll(stop, std::move(tasks));
            for(size_t i = 0; i < results.size(); ++i)
            {
                if(results[i])
                {
                    textures.emplace(std::move(paths[i]), *results[i].value());
                }
            }
        }
        co_return co_await convert(stop, *scene, textures);
    }

    AssimpSceneDefinitionConverterImpl::AssimpSceneDefinitionConverterImpl(const aiScene& assimpScene, Definition& sceneDef, ImportConfig config,
                                                                           bx::AllocatorI& alloc, OptionalRef<ITextureSourceLoader> texLoader, OptionalRef<IProgramSourceLoader> progLoader) noexcept
        : _assimpScene{assimpScene}, _scene{sceneDef}, _config{std::move(config)}, _allocator{alloc}, _texLoader{std::move(texLoader)}, _progLoader{std::move(progLoader)}
    {
    }

    std::vector<std::string> AssimpSceneDefinitionConverterImpl::getDependencies(const aiScene& scene) noexcept
    {
        std::vector<std::string> deps = getTexturePaths(scene);
        return deps;
    }

    std::vector<std::string> AssimpSceneDefinitionConverterImpl::getTexturePaths(const aiScene& scene) noexcept
    {
        std::vector<std::string> paths;
        for(size_t i = 0; i < scene.mNumMaterials; ++i)
        {
            auto const& assimpMat = *scene.mMaterials[i];
            for(const auto& elm : _materialTextures)
            {
                aiString path{""};
                if(assimpMat.GetTexture(elm.assimpType, elm.assimpIndex, &path) != AI_SUCCESS)
                {
                    continue;
                }
                const auto* embeddedTex = scene.GetEmbeddedTexture(path.C_Str());
                if(embeddedTex == nullptr)
                {
                    paths.emplace_back(path.C_Str());
                }
            }
        }
        return paths;
    }

    expected<void, std::string> AssimpSceneDefinitionConverterImpl::addMeshComponents(EntityId entity, int index, bool addChild) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(index < 0 || std::cmp_greater_equal(index, _assimpScene.mNumMeshes))
            {
                return unexpected<std::string>{"invalid mesh index"};
            }
            auto const* assimpMesh = _assimpScene.mMeshes[index];
            auto meshResult = getMesh(index);
            if(!meshResult)
            {
                return unexpected{meshResult.error()};
            }
            auto& meshPath = meshResult.value();
            auto matPath = getMaterial(assimpMesh->mMaterialIndex);

            if(addChild)
            {
                auto const childEntity = _scene.createEntity();
                TransformDefinition trans;
                trans.set_name(convert<std::string>(assimpMesh->mName));
                trans.set_parent(entt::to_integral(entity));
                *trans.mutable_scale() = convert<protobuf::Vec3>(glm::vec3{1.F});
                _scene.setComponent(childEntity, trans);
                entity = childEntity;
            }

            BoundingBox::Definition bounds;
            auto const& assimpAabb = assimpMesh->mAABB;
            *bounds.mutable_min() = convert<protobuf::Vec3>(convert<glm::vec3>(assimpAabb.mMin));
            *bounds.mutable_max() = convert<protobuf::Vec3>(convert<glm::vec3>(assimpAabb.mMax));
            _scene.setComponent(entity, bounds);

            if(!meshPath.empty())
            {
                RenderableDefinition renderable;
                renderable.set_mesh_path(meshPath);
                renderable.set_material_path(matPath);
                _scene.setComponent(entity, renderable);
            }

            auto armPath = getArmature(index);
            if(!armPath.empty())
            {
                SkinnableDefinition skinnable;
                skinnable.set_armature_path(armPath);
                _scene.setComponent(entity, skinnable);
            }

            return {};
        });
    }

    Task<expected<void, std::string>> AssimpSceneDefinitionConverterImpl::run(std::stop_token stop) noexcept
    {
        _scene.setName(convert<std::string>(_assimpScene.mName));
        if(!_config.root_mesh_regex().empty())
        {
            std::regex const regex{_config.root_mesh_regex()};
            auto const entity = _scene.createEntity();
            auto const addChild = _assimpScene.mNumMeshes > 1;
            for(unsigned int i = 0; i < _assimpScene.mNumMeshes; ++i)
            {
                if(!std::regex_match(_assimpScene.mMeshes[i]->mName.C_Str(), regex))
                {
                    continue;
                }
                auto result = addMeshComponents(entity, i, addChild);
                if(!result)
                {
                    co_return unexpected{std::move(result).error()};
                }
                _progress.report(i + 1, _assimpScene.mNumMeshes, "Converting meshes");
                co_await stopPoint();
                co_await scheduleOn(_queue);
            }
            co_return expected<void, std::string>{};
        }

        // depth first, the same order the entities would be created recursively
        struct Pending final
        {
            const aiNode* node;
            EntityId parent;
        };
        std::vector<Pending> pending{{.node = _assimpScene.mRootNode, .parent = 0}};
        size_t total = 0;
        {
            std::vector<const aiNode*> nodes{_assimpScene.mRootNode};
            while(!nodes.empty())
            {
                auto const node = nodes.back();
                nodes.pop_back();
                ++total;
                nodes.insert(nodes.end(), node->mChildren, node->mChildren + node->mNumChildren);
            }
        }
        size_t done = 0;
        while(!pending.empty())
        {
            auto [node, parent] = pending.back();
            pending.pop_back();
            auto const entity = addNode(*node, parent);
            if(entity == 0)
            {
                continue;
            }
            for(size_t i = 0; i < node->mNumMeshes; ++i)
            {
                auto result = addMeshComponents(entity, node->mMeshes[i], true);
                if(!result)
                {
                    co_return unexpected{std::move(result).error()};
                }
                co_await stopPoint();
            }
            updateNodeComponents(entity, *node);
            for(auto i = node->mNumChildren; i > 0; --i)
            {
                pending.push_back({.node = node->mChildren[i - 1], .parent = entity});
            }
            co_await stopPoint();
            _progress.report(++done, total, "Converting nodes");
        }
        co_return expected<void, std::string>{};
    }

    EntityId AssimpSceneDefinitionConverterImpl::addNode(const aiNode& assimpNode, EntityId parentEntity) noexcept
    {
        auto const name = convert<std::string>(assimpNode.mName);
        if(AssimpUtils::match(name, _config.skip_nodes_regex()))
        {
            return 0;
        }
        auto const entity = _scene.createEntity();
        TransformDefinition trans;
        TransformDefinitionWrapper{trans}
            .setName(name)
            .setParent(parentEntity)
            .setLocalMatrix(convert<glm::mat4>(assimpNode.mTransformation));

        _scene.setComponent(entity, trans);
        return entity;
    }

    void AssimpSceneDefinitionConverterImpl::updateNodeComponents(EntityId entity, const aiNode& assimpNode) noexcept
    {
        for(size_t i = 0; i < _assimpScene.mNumCameras; ++i)
        {
            auto const* assimpCam = _assimpScene.mCameras[i];
            if(assimpCam->mName == assimpNode.mName)
            {
                updateCamera(entity, *assimpCam);
                break;
            }
        }
        for(size_t i = 0; i < _assimpScene.mNumLights; ++i)
        {
            auto const* assimpLight = _assimpScene.mLights[i];
            if(assimpLight->mName == assimpNode.mName)
            {
                updateLight(entity, *assimpLight);
                break;
            }
        }
    }

    void AssimpSceneDefinitionConverterImpl::updateCamera(EntityId entity, const aiCamera& assimpCam) noexcept
    {
        aiMatrix4x4 mat;
        assimpCam.GetCameraMatrix(mat);

        if(!mat.IsIdentity())
        {
            TransformDefinition trans;
            TransformDefinitionWrapper{trans}
                .setParent(entity)
                .setName(convert<std::string>(assimpCam.mName))
                .setLocalMatrix(convert<glm::mat4>(mat));
            entity = _scene.createEntity();
            _scene.setComponent(entity, trans);
        }
        CameraDefinition cam;
        cam.set_near(assimpCam.mClipPlaneNear);
        cam.set_far(assimpCam.mClipPlaneFar);
        if(assimpCam.mOrthographicWidth == 0.0F)
        {
            auto const aspect = assimpCam.mAspect;
            auto fovy = 0.F;
            if(aspect != 0.F)
            {
                auto const fovx = assimpCam.mHorizontalFOV;
                fovy = 2.F * atan(tan(0.5F * fovx) / aspect);
            }
            cam.set_perspective_fovy(fovy);
        }
        else
        {
            float const w = assimpCam.mOrthographicWidth;
            float const h = w / assimpCam.mAspect;

            auto const forward = assimpCam.mLookAt;
            auto right = forward ^ assimpCam.mUp;
            right.Normalize();
            auto up = right ^ forward;
            up.Normalize();

            auto const center = assimpCam.mPosition + forward * assimpCam.mClipPlaneNear;
            auto const bottomLeft = center - (right * (w / 2.0F)) - (up * (h / 2.0F));
            auto const offset = center - bottomLeft;

            auto& uv = *cam.mutable_ortho_center();
            uv.set_x((offset * right) / w);
            uv.set_y((offset * up) / h);
        }

        _scene.setComponent(entity, cam);
    }

    float AssimpSceneDefinitionConverterImpl::getLightRange(const glm::vec3& attenuation) noexcept
    {
        static const float intensityThreshold = 0.001F;
        auto const thres = intensityThreshold;

        auto const quat = attenuation[2];
        auto const lin = attenuation[1];
        auto const cons = attenuation[0];

        if(quat == 0.F)
        {
            if(lin == 0)
            {
                return 0.0F;
            }
            return (thres - cons) / lin;
        }

        float const disc = (lin * lin) - (4 * quat * (cons - thres));
        if(disc < 0.0F)
        {
            return 0.0F;
        }

        float const d1 = (-lin + sqrt(disc)) / (2 * quat);
        float const d2 = (-lin - sqrt(disc)) / (2 * quat);
        return glm::max(d1, d2);
    }

    void AssimpSceneDefinitionConverterImpl::updateLight(EntityId entity, const aiLight& assimpLight) noexcept
    {
        // the light and its transform (position and direction) go together on a child of the node
        auto const lightEntity = _scene.createEntity();
        auto const pos = convert<glm::vec3>(assimpLight.mPosition);
        auto mat = glm::translate(glm::mat4{1.F}, pos);

        auto intensity = AssimpUtils::getIntensity(assimpLight.mColorDiffuse);
        auto color = convert<Color3>(assimpLight.mColorDiffuse * (1.F / intensity));
        auto pbColor = convert<protobuf::Color3>(color);

        if(assimpLight.mType == aiLightSource_POINT)
        {
            protobuf::PointLight light;
            auto const attn = glm::vec3(
                assimpLight.mAttenuationConstant,
                assimpLight.mAttenuationLinear,
                assimpLight.mAttenuationQuadratic);
            light.set_range(getLightRange(attn));
            light.set_intensity(intensity);
            light.set_shadow_type(_config.shadow_type());
            *light.mutable_color() = pbColor;
            // we're not supporting different specular color in lights
            _scene.setComponent(lightEntity, light);
        }
        else if(assimpLight.mType == aiLightSource_DIRECTIONAL)
        {
            protobuf::DirectionalLight light;
            light.set_intensity(intensity);
            light.set_shadow_type(_config.shadow_type());
            *light.mutable_color() = pbColor;
            _scene.setComponent(lightEntity, light);

            auto const dir = convert<glm::vec3>(assimpLight.mDirection);
            glm::mat4 const view = glm::lookAt(pos, pos + dir, glm::vec3{0, 1, 0});
            mat *= glm::inverse(view);
        }
        else if(assimpLight.mType == aiLightSource_SPOT)
        {
            protobuf::SpotLight light;
            light.set_intensity(intensity);
            *light.mutable_color() = pbColor;
            light.set_cone_angle(assimpLight.mAngleOuterCone);
            light.set_inner_cone_angle(assimpLight.mAngleInnerCone);
            light.set_shadow_type(_config.shadow_type());
            _scene.setComponent(lightEntity, light);
        }
        else if(assimpLight.mType == aiLightSource_AMBIENT)
        {
            protobuf::AmbientLight light;
            intensity = AssimpUtils::getIntensity(assimpLight.mColorAmbient);
            color = convert<Color3>(assimpLight.mColorAmbient * (1.F / intensity));
            pbColor = convert<protobuf::Color3>(color);
            light.set_intensity(intensity);
            *light.mutable_color() = pbColor;
            _scene.setComponent(lightEntity, light);
        }

        TransformDefinition trans;
        TransformDefinitionWrapper{trans}
            .setParent(entity)
            .setName(convert<std::string>(assimpLight.mName))
            .setLocalMatrix(mat);

        _scene.setComponent(lightEntity, trans);
    }

    bool AssimpSceneDefinitionConverterImpl::isSrgbTexture(protobuf::MaterialTexture::Type type) noexcept
    {
        return type == Material::TextureDefinition::BaseColor || type == Material::TextureDefinition::Emissive;
    }

    std::string AssimpSceneDefinitionConverterImpl::getTexture(const aiMaterial& assimpMat, aiTextureType type, unsigned int index, bool srgb) noexcept
    {
        aiString aiPath{};
        if(assimpMat.GetTexture(type, index, &aiPath) != AI_SUCCESS)
        {
            return {};
        }
        std::string path{aiPath.C_Str()};
        if(!loadTexture(path, srgb))
        {
            // the material does not reference a texture that was not added to the assets
            return {};
        }
        return path;
    }

    bool AssimpSceneDefinitionConverterImpl::loadTexture(const std::string& path, bool srgb) noexcept
    {
        if(_texturePaths.contains(path))
        {
            return true;
        }

        auto texSrc = Texture::createSource();
        const auto* assimpTex = _assimpScene.GetEmbeddedTexture(path.c_str());
        if(assimpTex != nullptr)
        {
            size_t size = 0;
            if(assimpTex->mHeight == 0)
            {
                // compressed;
                size = assimpTex->mWidth;
            }
            else
            {
                size = static_cast<size_t>(assimpTex->mWidth * assimpTex->mHeight * 4);
            }
            auto encoding = Image::readEncoding(assimpTex->achFormatHint);
            if(encoding == ImageEncoding::Count)
            {
                encoding = Image::getEncodingForPath(path);
            }
            DataView const data{assimpTex->pcData, size};
            auto name = convert<std::string>(assimpTex->mFilename);
            if(name.empty())
            {
                name = path;
            }
            texSrc.set_name(name);
            auto const loadResult = TextureSourceWrapper{texSrc}.loadData(data, encoding);
            if(!loadResult)
            {
                return false;
            }
        }
        else if(auto const itr = _loadedTextures.find(path); itr != _loadedTextures.end())
        {
            texSrc = itr->second;
        }
        else if(_texLoader)
        {
            auto result = (*_texLoader).load(path);
            if(!result || !*result)
            {
                return false;
            }
            texSrc = **result;
        }
        else
        {
            return false;
        }
        auto flags = _config.texture_flags();
        if(srgb)
        {
            flags |= BGFX_TEXTURE_SRGB;
        }
        texSrc.set_flags(flags);
        _texturePaths.insert(path);
        if(!_scene.addAsset(path, texSrc))
        {
            return false;
        }
        return true;
    }

    void AssimpSceneDefinitionConverterImpl::addTexture(const std::string& path, const TextureSource& source) noexcept
    {
        _loadedTextures.insert_or_assign(path, source);
    }

    LoadProgress& AssimpSceneDefinitionConverterImpl::getProgress() noexcept
    {
        return _progress;
    }

    void AssimpSceneDefinitionConverterImpl::setWorkCallQueue(OptionalRef<ICallQueue> queue) noexcept
    {
        _queue = queue;
    }

    const std::vector<AssimpSceneDefinitionConverterImpl::AssimpMaterialTexture> AssimpSceneDefinitionConverterImpl::_materialTextures =
        {
            {AI_MATKEY_BASE_COLOR_TEXTURE, Material::TextureDefinition::BaseColor},
            {.assimpType = aiTextureType_DIFFUSE, .assimpIndex = 0, .darmokType = Material::TextureDefinition::BaseColor},
            {.assimpType = aiTextureType_SPECULAR, .assimpIndex = 0, .darmokType = Material::TextureDefinition::Specular},
            {AI_MATKEY_METALLIC_TEXTURE, Material::TextureDefinition::MetallicRoughness},
            {AI_MATKEY_GLTF_PBRMETALLICROUGHNESS_METALLICROUGHNESS_TEXTURE, Material::TextureDefinition::MetallicRoughness},
            {.assimpType = aiTextureType_NORMALS, .assimpIndex = 0, .darmokType = Material::TextureDefinition::Normal},
            {.assimpType = aiTextureType_AMBIENT_OCCLUSION, .assimpIndex = 0, .darmokType = Material::TextureDefinition::Occlusion},
            {.assimpType = aiTextureType_LIGHTMAP, .assimpIndex = 0, .darmokType = Material::TextureDefinition::Occlusion},
            {.assimpType = aiTextureType_EMISSIVE, .assimpIndex = 0, .darmokType = Material::TextureDefinition::Emissive},
    };

    void AssimpSceneDefinitionConverterImpl::updateMaterial(MaterialDefinition& matDef, const aiMaterial& assimpMat) noexcept
    {
        matDef.set_name(convert<std::string>(assimpMat.GetName()));

        auto& textures = *matDef.mutable_textures();
        for(const auto& elm : _materialTextures)
        {
            auto texPath = getTexture(assimpMat, elm.assimpType, elm.assimpIndex, isSrgbTexture(elm.darmokType));
            if(!texPath.empty())
            {
                auto& matTex = *textures.Add();
                matTex.set_type(elm.darmokType);
                matTex.set_texture_path(texPath);
            }
        }

        auto const itr = std::ranges::find_if(textures, [](auto& tex)
        {
            return tex.type() == Material::TextureDefinition::BaseColor;
        });

        if(itr == textures.end() && !_config.default_texture_path().empty())
        {
            auto texPath = _config.default_texture_path();
            if(loadTexture(texPath, true))
            {
                auto& matTex = *textures.Add();
                matTex.set_type(Material::TextureDefinition::BaseColor);
                matTex.set_texture_path(texPath);
            }
        }

        // TODO: convert aiTextureType_METALNESS + aiTextureType_DIFFUSE_ROUGHNESS
        // TODO: also other conversions from FBX

        bool twoSided = false;
        if(assimpMat.Get(AI_MATKEY_TWOSIDED, twoSided) == AI_SUCCESS)
        {
            matDef.set_twosided(twoSided);
        }

        aiColor4D baseColor;
        if(assimpMat.Get(AI_MATKEY_BASE_COLOR, baseColor) == AI_SUCCESS)
        {
            *matDef.mutable_base_color() = convert<protobuf::Color>(convert<Color>(baseColor));
        }
        else if(assimpMat.Get(AI_MATKEY_COLOR_DIFFUSE, baseColor) == AI_SUCCESS)
        {
            *matDef.mutable_base_color() = convert<protobuf::Color>(convert<Color>(baseColor));
        }
        aiColor3D specularColor;
        if(assimpMat.Get(AI_MATKEY_COLOR_SPECULAR, specularColor) == AI_SUCCESS)
        {
            *matDef.mutable_specular_color() = convert<protobuf::Color3>(convert<Color3>(specularColor));
        }
        ai_real v = 0;
        if(assimpMat.Get(AI_MATKEY_METALLIC_FACTOR, v) == AI_SUCCESS)
        {
            matDef.set_metallic_factor(glm::clamp(v, 0.0F, 1.0F));
        }
        if(assimpMat.Get(AI_MATKEY_SHININESS, v) == AI_SUCCESS)
        {
            matDef.set_shininess(v);
        }
        if(assimpMat.Get(AI_MATKEY_ROUGHNESS_FACTOR, v) == AI_SUCCESS)
        {
            matDef.set_roughness_factor(glm::clamp(v, 0.0F, 1.0F));
        }
        if(assimpMat.Get(AI_MATKEY_GLTF_TEXTURE_SCALE(aiTextureType_NORMALS, 0), v) == AI_SUCCESS)
        {
            matDef.set_normal_scale(v);
        }
        if(assimpMat.Get(AI_MATKEY_GLTF_TEXTURE_STRENGTH(aiTextureType_LIGHTMAP, 0), v) == AI_SUCCESS)
        {
            matDef.set_occlusion_strength(glm::clamp(v, 0.0F, 1.0F));
        }
        aiColor3D emissiveColor;
        if(assimpMat.Get(AI_MATKEY_COLOR_EMISSIVE, emissiveColor) == AI_SUCCESS)
        {
            *matDef.mutable_emissive_color() = convert<protobuf::Color3>(convert<Color3>(emissiveColor));
        }

        if(_config.has_opacity())
        {
            matDef.set_opacity_type(_config.opacity());
        }
        else
        {
            aiString aiAlphaMode;
            if(assimpMat.Get(AI_MATKEY_GLTF_ALPHAMODE, aiAlphaMode) == AI_SUCCESS)
            {
                std::string const alphaMode = aiAlphaMode.C_Str();
                if(alphaMode == "OPAQUE")
                {
                    matDef.set_opacity_type(Material::Definition::Opaque);
                }
                else if(alphaMode == "MASK")
                {
                    matDef.set_opacity_type(Material::Definition::Mask);
                    float cutoff = 0.5F;
                    assimpMat.Get(AI_MATKEY_GLTF_ALPHACUTOFF, cutoff);
                    matDef.set_alpha_cutoff(cutoff);
                }
                else
                {
                    matDef.set_opacity_type(Material::Definition::Transparent);
                }
            }
            else
            {
                int blendMode = aiBlendMode_Default;
                if(assimpMat.Get(AI_MATKEY_BLEND_FUNC, blendMode) == AI_SUCCESS)
                {
                    switch(blendMode)
                    {
                    case aiBlendMode_Additive:
                        matDef.set_opacity_type(Material::Definition::Transparent);
                        break;
                    case aiBlendMode_Default:
                        matDef.set_opacity_type(Material::Definition::Opaque);
                        break;
                    }
                }
            }
        }
    }

    expected<bool, std::string> AssimpSceneDefinitionConverterImpl::updateMesh(MeshSource& meshSrc, const aiMesh& assimpMesh) noexcept
    {
        const auto name = convert<std::string>(assimpMesh.mName);
        if(AssimpUtils::match(name, _config.skip_meshes_regex()))
        {
            return false;
        }

        AssimpMeshSourceConverter converter{assimpMesh, *meshSrc.mutable_data()};
        auto convertResult = converter();
        if(!convertResult)
        {
            return unexpected{convertResult.error()};
        }

        return true;
    }

    void AssimpSceneDefinitionConverterImpl::updateArmature(ArmatureDefinition& armDef, const aiMesh& assimpMesh) noexcept
    {
        AssimpArmatureDefinitionConverter convert{assimpMesh, armDef};
        (void)convert();
    }

    expected<std::string, std::string> AssimpSceneDefinitionConverterImpl::getMesh(int index) noexcept
    {
        return catchExceptions([&] -> expected<std::string, std::string>
        {
            if(index < 0 || std::cmp_greater_equal(index, _assimpScene.mNumMeshes))
            {
                return {};
            }
            const aiMesh* assimpMesh = _assimpScene.mMeshes[index];
            auto const itr = _meshPaths.find(assimpMesh);
            if(itr != _meshPaths.end())
            {
                return itr->second;
            }
            Mesh::Source meshSrc;
            auto result = updateMesh(meshSrc, *assimpMesh);
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }
            if(!result.value())
            {
                return std::string{};
            }
            auto const path = "mesh_" + std::to_string(index);
            if(meshSrc.name().empty())
            {
                meshSrc.set_name(convert<std::string>(assimpMesh->mName));
            }
            _meshPaths.emplace(assimpMesh, path);
            auto assetResult = _scene.addAsset(path, meshSrc);
            if(!assetResult)
            {
                return unexpected{std::move(assetResult).error()};
            }
            return assetResult->string();
        });
    }

    std::string AssimpSceneDefinitionConverterImpl::getArmature(int index) noexcept
    {
        if(index < 0 || std::cmp_greater_equal(index, _assimpScene.mNumMeshes))
        {
            return {};
        }
        const aiMesh* assimpMesh = _assimpScene.mMeshes[index];
        auto const itr = _armaturePaths.find(assimpMesh);
        if(itr != _armaturePaths.end())
        {
            return itr->second;
        }
        auto armDef = Armature::createDefinition();
        updateArmature(armDef, *assimpMesh);
        if(armDef.joints_size() == 0)
        {
            return {};
        }
        auto path = "armature_" + std::to_string(index);
        if(armDef.name().empty())
        {
            armDef.set_name(path);
        }
        _armaturePaths.emplace(assimpMesh, path);
        auto assetResult = _scene.addAsset(path, armDef);
        if(!assetResult)
        {
            return {};
        }
        return assetResult->string();
    }

    std::string AssimpSceneDefinitionConverterImpl::getMaterial(int index) noexcept
    {
        if(index < 0 || std::cmp_greater_equal(index, _assimpScene.mNumMaterials))
        {
            return {};
        }
        const aiMaterial* assimpMat = _assimpScene.mMaterials[index];
        auto const itr = _materialPaths.find(assimpMat);
        if(itr != _materialPaths.end())
        {
            return itr->second;
        }
        auto matDef = Material::createDefinition();
        updateMaterial(matDef, *assimpMat);
        auto path = "material_" + std::to_string(index);
        if(matDef.name().empty())
        {
            matDef.set_name(path);
        }
        _materialPaths.emplace(assimpMat, path);
        if(!_scene.addAsset(path, matDef))
        {
            return {};
        }
        return path;
    }

    AssimpSceneDefinitionConverter::AssimpSceneDefinitionConverter(const aiScene& assimpScene, Definition& sceneDef, const ImportConfig& config,
                                                                   bx::AllocatorI& alloc, OptionalRef<ITextureSourceLoader> texLoader, OptionalRef<IProgramSourceLoader> progLoader) noexcept
        : _impl{std::make_unique<AssimpSceneDefinitionConverterImpl>(assimpScene, sceneDef, config, alloc, texLoader, progLoader)}
    {
    }

    AssimpSceneDefinitionConverter::~AssimpSceneDefinitionConverter() noexcept = default;

    std::vector<std::string> AssimpSceneDefinitionConverter::getDependencies(const aiScene& scene) noexcept
    {
        return AssimpSceneDefinitionConverterImpl::getDependencies(scene);
    }

    AssimpSceneDefinitionConverter& AssimpSceneDefinitionConverter::addTexture(const std::string& path, const protobuf::TextureSource& source) noexcept
    {
        _impl->addTexture(path, source);
        return *this;
    }

    LoadProgress& AssimpSceneDefinitionConverter::getProgress() noexcept
    {
        return _impl->getProgress();
    }

    AssimpSceneDefinitionConverter& AssimpSceneDefinitionConverter::setWorkCallQueue(OptionalRef<ICallQueue> queue) noexcept
    {
        _impl->setWorkCallQueue(queue);
        return *this;
    }

    Task<expected<void, std::string>> AssimpSceneDefinitionConverter::run(std::stop_token stop) noexcept
    {
        return _impl->run(std::move(stop));
    }

    AssimpSceneDefinitionLoader::AssimpSceneDefinitionLoader(IDataLoader& dataLoader, bx::AllocatorI& allocator, OptionalRef<ITextureSourceLoader> texLoader) noexcept
        : DataDecodingLoader<ISceneDefinitionLoader>{dataLoader}, _impl{std::make_unique<AssimpSceneDefinitionLoaderImpl>(allocator, texLoader)}
    {
    }

    AssimpSceneDefinitionLoader::~AssimpSceneDefinitionLoader() noexcept = default;

    AssimpSceneDefinitionLoader& AssimpSceneDefinitionLoader::setConfig(const Config& config) noexcept
    {
        _impl->setConfig(config);
        return *this;
    }

    bool AssimpSceneDefinitionLoader::supports(const std::filesystem::path& path) const noexcept
    {
        return _impl->supports(path);
    }

    Task<AssimpSceneDefinitionLoader::Result> AssimpSceneDefinitionLoader::loadAsync(std::stop_token stop, std::filesystem::path path) noexcept
    {
        co_return co_await _impl->loadAsync(stop, _dataLoader, std::move(path));
    }

    AssimpSceneDefinitionLoader::Result AssimpSceneDefinitionLoader::decode(const std::filesystem::path& path, Data&& data) noexcept
    {
        return _impl->decode(path, data);
    }

    AssimpSceneFileImporterImpl::AssimpSceneFileImporterImpl(bx::AllocatorI& alloc)
        : _dataLoader{alloc}, _texLoader{_dataLoader}, _alloc{alloc}, _progLoader{_dataLoader}
    {
    }

    void AssimpSceneFileImporterImpl::setLogOutput(OptionalRef<std::ostream> log) noexcept
    {
        _defaultCompilerConfig.progCompiler.log = log;
    }

    void AssimpSceneFileImporterImpl::setBgfxShadercPath(const std::filesystem::path& path) noexcept
    {
        _defaultCompilerConfig.progCompiler.shadercPath = path;
    }

    void AssimpSceneFileImporterImpl::addBgfxShaderIncludePath(const std::filesystem::path& path) noexcept
    {
        _defaultCompilerConfig.progCompiler.includePaths.insert(path);
    }

    void AssimpSceneFileImporterImpl::addSlangShaderIncludePath(const std::filesystem::path& path) noexcept
    {
        // TODO
    }

    expected<void, std::string> AssimpSceneFileImporterImpl::loadConfig(const nlohmann::ordered_json& json, const ReadProgramCompilerConfig& progReadConfig, AssimpConfig& config) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            auto itr = json.find("shadingModel");
            if(itr != json.end())
            {
                auto const val = itr->get<std::string>();
                protobuf::Material::ShadingModel model;
                if(!protobuf::Material::ShadingModel_Parse(val, &model))
                {
                    return unexpected("invalid shading model: " + val);
                }
                config.set_shading_model(model);
            }
            itr = json.find("defaultTexture");
            if(itr != json.end())
            {
                config.set_default_texture_path(itr->get<std::string>());
            }
            itr = json.find("rootMesh");
            if(itr != json.end())
            {
                auto const val = itr->get<std::string>();
                config.set_root_mesh_regex(StringUtils::globToRegex(val));
            }
            itr = json.find("opacity");
            if(itr != json.end())
            {
                auto const val = itr->get<std::string>();
                Material::OpacityType opacity;
                if(!Material::Definition::OpacityType_Parse(val, &opacity))
                {
                    return unexpected("invalid opacity: " + val);
                }
                config.set_opacity(opacity);
            }
            auto const addRegexes = [](auto& repeated, const auto& json)
            {
                if(json.is_array())
                {
                    for(auto& elm : json)
                    {
                        repeated.Add(StringUtils::globToRegex(std::string{elm}));
                    }
                }
                else
                {
                    repeated.Add(StringUtils::globToRegex(std::string{json}));
                }
            };
            itr = json.find("skipMeshes");
            if(itr != json.end())
            {
                addRegexes(*config.mutable_skip_meshes_regex(), *itr);
            }
            itr = json.find("skipNodes");
            if(itr != json.end())
            {
                addRegexes(*config.mutable_skip_nodes_regex(), *itr);
            }

            config.set_embed_textures(true);
            itr = json.find("embedTextures");
            if(itr != json.end())
            {
                config.set_embed_textures(*itr);
            }

            config.set_compile(true);
            itr = json.find("programCompilerConfig");
            if(itr != json.end())
            {
                _compilerConfig->progCompiler.read(*itr, progReadConfig);
            }
            itr = json.find("compile");
            if(itr != json.end())
            {
                config.set_compile(*itr);
            }
            itr = json.find("generateTextureMips");
            if(itr != json.end())
            {
                _compilerConfig->generateTextureMips = *itr;
            }
            itr = json.find("textureFlags");
            if(itr != json.end())
            {
                config.set_texture_flags(Texture::readFlags(*itr));
            }
            else
            {
                config.set_texture_flags(defaultTextureLoadFlags);
            }

            itr = json.find("shadowType");
            if(itr != json.end())
            {
                auto val = itr->get<std::string>();
                static const std::string suffix = "Shadow";
                if(!val.ends_with(suffix))
                {
                    val += suffix;
                }
                protobuf::Light::ShadowType shadowType;
                if(!protobuf::Light::ShadowType_Parse(val, &shadowType))
                {
                    return unexpected("invalid shadow type: " + val);
                }
                config.set_shadow_type(shadowType);
            }

            return {};
        });
    }

    expected<AssimpSceneFileImporterImpl::Effect, std::string> AssimpSceneFileImporterImpl::prepare(const Input& input) noexcept
    {
        return catchExceptions([&] -> expected<AssimpSceneFileImporterImpl::Effect, std::string>
        {
            Effect effect;
            if(input.config.is_null())
            {
                return effect;
            }
            if(!_assimpLoader.supports(input.path))
            {
                return effect;
            }
            _compilerConfig = _defaultCompilerConfig;

            auto& config = _currentConfig.emplace();
            config.set_shading_model(Material::Definition::Lit);
            config.set_texture_flags(defaultTextureLoadFlags);

            nlohmann::json configJson = input.config;
            if(!input.dirConfig.empty())
            {
                configJson.update(input.dirConfig);
            }
            ReadProgramCompilerConfig const readProgConfig{
                .rootPath = input.basePath,
                .basePath = input.path.parent_path(),
            };
            auto loadResult = loadConfig(configJson, readProgConfig, config);
            if(!loadResult)
            {
                return unexpected(loadResult.error());
            }

            std::filesystem::path outputPath;
            auto itr = configJson.find("outputPath");
            if(itr != configJson.end())
            {
                outputPath = itr->get<std::filesystem::path>();
            }

            itr = configJson.find("outputFormat");
            _outputFormat = OutputFormat::Binary;
            if(itr != configJson.end())
            {
                std::string const val{*itr};
                _outputFormat = protobuf::getFormat(val).value();
            }
            else if(!outputPath.empty())
            {
                _outputFormat = protobuf::getPathFormat(outputPath);
            }

            AssimpLoader::Config sceneConfig;
            {
                auto itr = input.config.find("format");
                if(itr != input.config.end())
                {
                    sceneConfig.format = *itr;
                }
                itr = input.config.find("loadPath");
                if(itr != input.config.end())
                {
                    sceneConfig.basePath = *itr;
                }
            }
            auto result = _assimpLoader.loadFromFile(input.path, sceneConfig);
            if(!result)
            {
                return unexpected{result.error()};
            }
            _currentScene = *result;
            if(_currentScene == nullptr)
            {
                return unexpected{"empty scene"};
            }

            if(outputPath.empty())
            {
                const std::string stem = input.path.stem().string();
                outputPath = stem + std::string{protobuf::getExtension(_outputFormat)};
            }

            auto const basePath = input.getRelativePath().parent_path();
            outputPath = basePath / outputPath;
            auto const binary = _outputFormat == protobuf::Format::Binary;
            effect.outputs.emplace_back(outputPath, binary);

            if(_currentConfig->embed_textures())
            {
                for(auto const& depPath : AssimpSceneDefinitionConverter::getDependencies(*_currentScene))
                {
                    effect.dependencies.insert(basePath / depPath);
                }
            }
            return effect;
        });
    }

    Task<expected<void, std::string>> AssimpSceneFileImporterImpl::run(std::stop_token stop, const Input& input, ImportConfig& config) noexcept
    {
        if(!_currentConfig)
        {
            co_return unexpected{"missing config"};
        }
        Definition def;
        auto const basePath = input.getRelativePath().parent_path();
        OptionalRef<ITextureSourceLoader> texLoader = _texLoader;
        if(!_currentConfig->embed_textures())
        {
            texLoader = nullptr;
        }
        std::vector<std::filesystem::path> addedRootPaths;

        auto const addRootPath = [&](const std::filesystem::path& path)
        {
            if(_dataLoader.addRootPath(path))
            {
                addedRootPaths.push_back(path);
            }
        };

        auto const fixDataLoaderPaths = [&]
        {
            for(auto const& addedRootPath : addedRootPaths)
            {
                _dataLoader.removeRootPath(addedRootPath);
            }
            _dataLoader.setBasePath({});
        };

        addRootPath(input.basePath);
        _dataLoader.setBasePath(basePath);

        AssimpSceneDefinitionConverter converter{*_currentScene, def, *_currentConfig, _alloc, texLoader};
        auto convertResult = co_await converter.run(stop);
        if(!convertResult)
        {
            fixDataLoaderPaths();
            co_return unexpected{"failed to convert scene: " + convertResult.error()};
        }
        if(_currentConfig->compile())
        {
            if(!_compilerConfig)
            {
                fixDataLoaderPaths();
                co_return unexpected{"compiler config missing"};
            }
            co_await stopPoint();
            SceneDefinitionCompiler compiler{*_compilerConfig, _progLoader};
            auto compileResult = compiler(def);
            if(!compileResult)
            {
                fixDataLoaderPaths();
                co_return unexpected{"failed to compile scene: " + compileResult.error()};
            }
        }
        fixDataLoaderPaths();

        co_await stopPoint();
        for(auto& out : config.outputStreams)
        {
            if(!out)
            {
                continue;
            }
            auto writeResult = protobuf::write(def, *out, _outputFormat);
            if(!writeResult)
            {
                co_return unexpected{"failed to write output: " + writeResult.error()};
            }
        }

        co_return {};
    }

    const std::string& AssimpSceneFileImporterImpl::getName() const noexcept
    {
        static const std::string name{"scene"};
        return name;
    }

    AssimpSceneFileImporter::AssimpSceneFileImporter(bx::AllocatorI& alloc) noexcept
        : _impl{std::make_unique<AssimpSceneFileImporterImpl>(alloc)}
    {
    }

    AssimpSceneFileImporter::~AssimpSceneFileImporter() noexcept = default;

    const std::string& AssimpSceneFileImporter::getName() const noexcept
    {
        return _impl->getName();
    }

    Task<expected<AssimpSceneFileImporter::Effect, std::string>> AssimpSceneFileImporter::prepare(std::stop_token /*stop*/, const Input& input) noexcept
    {
        co_return _impl->prepare(input);
    }

    Task<expected<void, std::string>> AssimpSceneFileImporter::run(std::stop_token stop, const Input& input, Config& config) noexcept
    {
        co_return co_await _impl->run(stop, input, config);
    }

    AssimpSceneFileImporter& AssimpSceneFileImporter::setBgfxShadercPath(const std::filesystem::path& path) noexcept
    {
        _impl->setBgfxShadercPath(path);
        return *this;
    }

    AssimpSceneFileImporter& AssimpSceneFileImporter::addBgfxShaderIncludePath(const std::filesystem::path& path) noexcept
    {
        _impl->addBgfxShaderIncludePath(path);
        return *this;
    }

    AssimpSceneFileImporter& AssimpSceneFileImporter::addSlangShaderIncludePath(const std::filesystem::path& path) noexcept
    {
        _impl->addSlangShaderIncludePath(path);
        return *this;
    }

} // namespace darmok
