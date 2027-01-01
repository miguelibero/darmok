#include "detail/scene_serialize.hpp"
#include <darmok/scene.hpp>
#include <darmok/scene_serialize.hpp>

#include <darmok/anim.hpp>
#include <darmok/camera.hpp>
#include <darmok/culling.hpp>
#include <darmok/environment.hpp>
#include <darmok/freelook.hpp>
#include <darmok/light.hpp>
#include <darmok/mesh_core.hpp>
#include <darmok/physics3d.hpp>
#include <darmok/physics3d_character.hpp>
#include <darmok/physics3d_debug.hpp>
#include <darmok/prefab.hpp>
#include <darmok/program_core.hpp>
#include <darmok/render_deferred.hpp>
#include <darmok/render_forward.hpp>
#include <darmok/render_scene.hpp>
#include <darmok/rmlui.hpp>
#include <darmok/shadow.hpp>
#include <darmok/shape.hpp>
#include <darmok/skeleton.hpp>
#include <darmok/string.hpp>
#include <darmok/transform.hpp>
#include <darmok/convert.hpp>
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/program.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/scene_fwd.hpp>
#include <darmok/task.hpp>
#include <darmok/text.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <filesystem>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include <bgfx/bgfx.h>
#include <entt/entity/entity.hpp>
#include <entt/entity/fwd.hpp>
#include <glm/trigonometric.hpp>

namespace darmok
{
    ConstSceneDefinitionWrapper::ConstSceneDefinitionWrapper(const Definition& def) noexcept
        : _def{def}
    {
    }

    const std::string& ConstSceneDefinitionWrapper::getName() const noexcept
    {
        return _def->name();
    }

    const ConstSceneDefinitionWrapper::Definition& ConstSceneDefinitionWrapper::getDefinition() const noexcept
    {
        return *_def;
    }

    OptionalRef<const ConstSceneDefinitionWrapper::Any> ConstSceneDefinitionWrapper::getSceneComponent(IdType typeId) const noexcept
    {
        const auto& components = _def->scene_components();
        auto const itr = components.find(typeId);
        if(itr == components.end())
        {
            return std::nullopt;
        }
        return itr->second;
    }

    bool ConstSceneDefinitionWrapper::hasSceneComponent(IdType typeId) const noexcept
    {
        const auto& components = _def->scene_components();
        auto const itr = components.find(typeId);
        return itr != components.end();
    }

    std::vector<std::reference_wrapper<const ConstSceneDefinitionWrapper::Any>> ConstSceneDefinitionWrapper::getSceneComponents() noexcept
    {
        return protobuf::mapToSortedVector(_def->scene_components());
    }

    std::vector<EntityId> ConstSceneDefinitionWrapper::getEntities() const noexcept
    {
        std::vector<EntityId> entities;
        for(const auto& [type, typeComps] : _def->registry().components())
        {
            for(const auto& [entityId, comp] : typeComps.components())
            {
                if(std::ranges::find(entities, entityId) == entities.end())
                {
                    entities.push_back(entityId);
                }
            }
        }
        std::ranges::sort(entities);
        return entities;
    }

    EntityId ConstSceneDefinitionWrapper::getRootEntity() const noexcept
    {
        auto entities = getRootEntities();
        if(entities.empty())
        {
            return nullEntityId;
        }
        return entities.back();
    }

    std::vector<EntityId> ConstSceneDefinitionWrapper::getRootEntities() const noexcept
    {
        std::vector<EntityId> entities;
        for(auto& [entity, trans] : getTypeComponents<Transform>())
        {
            if(!trans.has_parent() || trans.parent() == 0)
            {
                entities.push_back(entity);
            }
        }
        for(auto const& entity : getEntities())
        {
            if(std::ranges::find(entities, entity) != entities.end())
            {
                continue;
            }
            if(!getComponent<Transform>(entity))
            {
                entities.push_back(entity);
            }
        }
        std::ranges::sort(entities);
        return entities;
    }

    std::vector<EntityId> ConstSceneDefinitionWrapper::getChildren(EntityId entity) const noexcept
    {
        std::vector<EntityId> entities;
        for(auto& [childEntity, trans] : getTypeComponents<Transform>())
        {
            if(trans.parent() == entity)
            {
                entities.push_back(childEntity);
            }
        }
        return entities;
    }

    OptionalRef<const ConstSceneDefinitionWrapper::RegistryComponents> ConstSceneDefinitionWrapper::getTypeComponents(IdType typeId) const noexcept
    {
        const auto& comps = _def->registry().components();
        auto const itr = comps.find(typeId);
        if(itr == comps.end())
        {
            return std::nullopt;
        }
        return itr->second;
    }

    std::vector<std::reference_wrapper<const ConstSceneDefinitionWrapper::Any>> ConstSceneDefinitionWrapper::getComponents(EntityId entity) const noexcept
    {
        std::vector<std::pair<uint32_t, std::reference_wrapper<const Any>>> comps;
        for(const auto& [typeId, typeComps] : _def->registry().components())
        {
            const auto& components = typeComps.components();
            auto const itr = components.find(entity);
            if(itr != components.end())
            {
                comps.emplace_back(typeId, itr->second);
            }
        }
        return protobuf::pairsToSortedVector(comps);
    }

    bool ConstSceneDefinitionWrapper::isDescendant(EntityId entity1, EntityId entity2) const noexcept
    {
        static const size_t kMaxAncestor = 1024;
        bool isDescendant = false;
        for(size_t i = 0; entity1 != 0 && i < kMaxAncestor; ++i)
        {
            if(entity1 == entity2)
            {
                isDescendant = true;
                break;
            }
            auto ancestorTrans = getComponent<Transform>(entity1);
            if(!ancestorTrans)
            {
                break;
            }
            entity1 = ancestorTrans->parent();
        }
        return isDescendant;
    }

    OptionalRef<const ConstSceneDefinitionWrapper::Any> ConstSceneDefinitionWrapper::getComponent(EntityId entity, IdType typeId) const noexcept
    {
        auto const typeComps = getTypeComponents(typeId);
        if(!typeComps)
        {
            return std::nullopt;
        }
        const auto& components = typeComps->components();
        auto const itr = components.find(entity);
        if(itr == components.end())
        {
            return std::nullopt;
        }
        return itr->second;
    }

    bool ConstSceneDefinitionWrapper::hasComponent(EntityId entity, IdType typeId) const noexcept
    {
        auto const typeComps = getTypeComponents(typeId);
        if(!typeComps)
        {
            return false;
        }
        const auto& components = typeComps->components();
        return components.find(entity) != components.end();
    }

    bool ConstSceneDefinitionWrapper::empty() const noexcept
    {
        return _def->registry().components_size() == 0 && _def->assets().assets_size() == 0;
    }

    BoundingBox ConstSceneDefinitionWrapper::getEntityBounds(EntityId entity) const noexcept
    {
        if(auto def = getComponent<BoundingBox::Definition>(entity))
        {
            return {*def};
        }
        if(auto renderable = getComponent<Renderable::Definition>(entity))
        {
            const auto& path = renderable->mesh_path();
            if(!path.empty())
            {
                if(auto mesh = getAsset<Mesh::Source>(path))
                {
                    return ConstMeshSourceWrapper{*mesh}.getBoundingBox();
                }
                if(auto mesh = getAsset<Mesh::Definition>(path))
                {
                    return ConstMeshDefinitionWrapper{*mesh}.getBoundingBox();
                }
            }
        }
        return {};
    }

    glm::mat4 ConstSceneDefinitionWrapper::getWorldMatrix(EntityId entity) const noexcept
    {
        glm::mat4 result{1.F};

        forEachParent(entity, [&result](EntityId, const protobuf::Transform& trans)
        {
            result = ConstTransformDefinitionWrapper(trans)
                         .getLocalMatrix() *
                     result;
            return false;
        });

        return result;
    }

    std::vector<ConstSceneDefinitionWrapper::RaycastHit> ConstSceneDefinitionWrapper::raycastAll(const Ray& ray, float maxDistance) const noexcept
    {
        struct Hit
        {
            RaycastHit hit;
            float far;
        };
        std::vector<Hit> hits;
        const auto dirLength = glm::length(ray.direction);

        for(const auto entity : getEntities())
        {
            const auto bounds = getEntityBounds(entity);
            if(bounds.empty())
            {
                continue;
            }

            // direction is not renormalized, so local ray parameters are valid in world space
            const auto localRay = ray * glm::inverse(getWorldMatrix(entity));
            const auto range = localRay.intersect(bounds);
            if(!range)
            {
                continue;
            }

            const auto tNear = range->enterDistance;
            const auto distance = tNear * dirLength;
            if(distance >= maxDistance)
            {
                continue;
            }
            Hit hit{
                RaycastHit{
                    .entity = entity,
                    .distance = distance,
                    .position = ray * tNear,
                    .length = (range->exitDistance - tNear) * dirLength,
                },
                range->exitDistance * dirLength,
            };
            const auto pos = std::lower_bound(hits.begin(), hits.end(), hit,
                                              [](const Hit& a, const Hit& b)
            {
                return a.hit.distance < b.hit.distance;
            });
            hits.insert(pos, std::move(hit));
        }
        if(hits.empty())
        {
            return {};
        }

        // boxes overlapping the closest one along the ray compete, shortest chord first
        const auto closestFar = hits.front().far;
        const auto overlapEnd = std::find_if(hits.begin(), hits.end(),
                                             [closestFar](const Hit& h)
        {
            return h.hit.distance > closestFar;
        });
        std::stable_sort(hits.begin(), overlapEnd,
                         [](const Hit& a, const Hit& b)
        {
            return a.hit.length < b.hit.length;
        });

        std::vector<RaycastHit> result;
        result.reserve(hits.size());
        for(auto& h : hits)
        {
            result.push_back(std::move(h.hit));
        }
        return result;
    }

    std::optional<ConstSceneDefinitionWrapper::RaycastHit> ConstSceneDefinitionWrapper::raycast(const Ray& ray, float maxDistance) const noexcept
    {
        auto hits = raycastAll(ray, maxDistance);
        if(hits.empty())
        {
            return std::nullopt;
        }
        return hits.front();
    }

    size_t ConstSceneDefinitionWrapper::getComponentCount(IdType typeId) const noexcept
    {
        auto const typeComps = getTypeComponents(typeId);
        if(!typeComps)
        {
            return 0;
        }
        return typeComps->components_size();
    }

    EntityId ConstSceneDefinitionWrapper::getEntity(const Any& anyComp) const noexcept
    {
        auto const typeId = protobuf::getTypeId(anyComp);
        auto const typeComps = getTypeComponents(typeId);
        if(!typeComps)
        {
            return nullEntityId;
        }
        const auto& comps = typeComps->components();
        auto const itr = std::ranges::find_if(comps,
                                              [&anyComp](const auto& pair)
        {
            return &pair.second == &anyComp;
        });
        if(itr != comps.end())
        {
            return itr->first;
        }
        return nullEntityId;
    }

    std::vector<std::filesystem::path> ConstSceneDefinitionWrapper::getAssetPaths(IdType typeId) const noexcept
    {
        const auto& assetPack = _def->assets();
        std::vector<std::filesystem::path> paths;
        paths.reserve(assetPack.assets_size());
        for(const auto& [path, any] : assetPack.assets())
        {
            if(protobuf::getTypeId(any) != typeId)
            {
                continue;
            }
            paths.emplace_back(path);
        }
        return paths;
    }

    std::optional<std::filesystem::path> ConstSceneDefinitionWrapper::getChildPath(const std::filesystem::path& path, const std::filesystem::path& parentPath) noexcept
    {
        static const char sep = '/';

        auto const normalize = [](const std::filesystem::path& path)
        {
            auto str = path.lexically_normal().generic_string();
            StringUtils::replace(str, std::filesystem::path::preferred_separator, sep);
            return str;
        };

        auto pathStr = normalize(path);
        auto parentPathStr = normalize(parentPath);
        if(parentPathStr == ".")
        {
            parentPathStr.clear();
        }

        auto pos = pathStr.find(parentPathStr);
        if(pos != 0)
        {
            return std::nullopt;
        }
        pos += parentPathStr.size();
        // the parent must end at a path separator, "a" is not the parent of "ab/c"
        if(pos < pathStr.size() && !parentPathStr.empty() && parentPathStr.back() != sep && pathStr[pos] != sep)
        {
            return std::nullopt;
        }
        while(pos < pathStr.size() && pathStr[pos] == sep)
        {
            ++pos;
        }
        auto const endPos = pathStr.find(sep, pos);
        return pathStr.substr(pos, endPos == std::string::npos ? endPos : endPos - pos);
    }

    std::vector<std::filesystem::path> ConstSceneDefinitionWrapper::getFolderAssetPaths(const std::filesystem::path& folderPath) const noexcept
    {
        std::vector<std::filesystem::path> paths;
        auto const folder = folderPath.lexically_normal();
        for(const auto& [pathStr, any] : _def->assets().assets())
        {
            std::filesystem::path const path{pathStr};
            auto const relative = path.lexically_normal().lexically_relative(folder);
            if(!relative.empty() && relative != "." && *relative.begin() != "..")
            {
                paths.push_back(path);
            }
        }
        return paths;
    }

    std::unordered_map<std::filesystem::path, OptionalRef<const ConstSceneDefinitionWrapper::Any>> ConstSceneDefinitionWrapper::getAssets(IdType typeId) const noexcept
    {
        const auto& assetPack = _def->assets();
        std::unordered_map<std::filesystem::path, OptionalRef<const Any>> assets;
        assets.reserve(assetPack.assets_size());
        for(const auto& [path, any] : assetPack.assets())
        {
            if(typeId != 0 && protobuf::getTypeId(any) != typeId)
            {
                continue;
            }
            assets[path] = any;
        }
        return assets;
    }

    std::unordered_map<std::filesystem::path, OptionalRef<const ConstSceneDefinitionWrapper::Any>> ConstSceneDefinitionWrapper::getAssets(const std::filesystem::path& parentPath) const noexcept
    {
        const auto& assetPack = _def->assets();
        std::unordered_map<std::filesystem::path, OptionalRef<const Any>> assets;
        assets.reserve(assetPack.assets_size());
        for(const auto& [pathStr, any] : assetPack.assets())
        {
            std::filesystem::path const path{pathStr};
            if(path.parent_path() == parentPath)
            {
                assets[path] = any;
            }
            else if(auto childPath = getChildPath(path, parentPath))
            {
                assets[*childPath] = nullptr;
            }
        }
        return assets;
    }

    OptionalRef<const ConstSceneDefinitionWrapper::Any> ConstSceneDefinitionWrapper::getAsset(const std::filesystem::path& path) const noexcept
    {
        const auto& assetPack = _def->assets();
        auto const itr = assetPack.assets().find(path.generic_string());
        if(itr == assetPack.assets().end())
        {
            return std::nullopt;
        }
        return itr->second;
    }

    bool ConstSceneDefinitionWrapper::hasAsset(const std::filesystem::path& path) const noexcept
    {
        const auto& assetPack = _def->assets();
        auto const itr = assetPack.assets().find(path.generic_string());
        return itr != assetPack.assets().end();
    }

    std::optional<std::filesystem::path> ConstSceneDefinitionWrapper::getAssetPath(const Any& anyAsset) const noexcept
    {
        const auto& assetPack = _def->assets();
        const auto& assets = assetPack.assets();
        auto const itr = std::ranges::find_if(assets,
                                              [&anyAsset](const auto& pair)
        {
            return &pair.second == &anyAsset;
        });
        if(itr != assets.end())
        {
            return itr->first;
        }
        return std::nullopt;
    }

    void ISceneDefinitionEntityListener::onEntityCreated(EntityId entityId) noexcept
    {
    }

    void ISceneDefinitionEntityListener::onEntityDestroyed(EntityId entityId) noexcept
    {
    }

    void ISceneDefinitionEntityListener::onEntityReparented(EntityId entityId, EntityId parentId, EntityId oldParentId) noexcept
    {
    }

    void ISceneDefinitionComponentListener::onSceneComponentUpdated(const Any& comp) noexcept
    {
    }

    void ISceneDefinitionComponentListener::onSceneComponentRemoved(const Any& comp) noexcept
    {
    }

    void ISceneDefinitionEntityComponentListener::onEntityComponentUpdated(EntityId entityId, const Any& comp) noexcept
    {
    }

    void ISceneDefinitionEntityComponentListener::onEntityComponentRemoved(EntityId entityId, const Any& comp) noexcept
    {
    }

    void ISceneDefinitionCameraComponentListener::onCameraComponentUpdated(EntityId entityId, const Any& comp) noexcept
    {
    }

    void ISceneDefinitionCameraComponentListener::onCameraComponentRemoved(EntityId entityId, const Any& comp) noexcept
    {
    }

    void ISceneDefinitionAssetListener::onAssetAdded(const std::filesystem::path& path, const Any& asset) noexcept
    {
    }

    void ISceneDefinitionAssetListener::onAssetUpdated(const std::filesystem::path& path, const Any& asset) noexcept
    {
    }

    void ISceneDefinitionAssetListener::onAssetPathChanged(const std::filesystem::path& path, const std::filesystem::path& oldPath, const Any& asset) noexcept
    {
    }

    void ISceneDefinitionAssetListener::onAssetRemoved(const std::filesystem::path& path, const Any& asset) noexcept
    {
    }

    SceneDefinitionWrapper::SceneDefinitionWrapper(Definition& def) noexcept
        : ConstSceneDefinitionWrapper(def), _def{&def}
    {
    }

    void SceneDefinitionWrapper::setName(std::string_view name) noexcept
    {
        _def->set_name(std::string{name});
    }

    SceneDefinitionWrapper::Definition& SceneDefinitionWrapper::getDefinition() noexcept
    {
        return *_def;
    }

    bool SceneDefinitionWrapper::setSceneComponent(const Message& comp) noexcept
    {
        auto typeId = protobuf::getTypeId(comp);
        auto const result = _def->mutable_scene_components()->try_emplace(typeId);
        auto& compAny = result.first->second;
        auto changed = false;
        if(protobuf::isAny(comp))
        {
            compAny = static_cast<const Any&>(comp);
            changed = true;
        }
        else
        {
            changed = compAny.PackFrom(comp);
        }
        if(changed)
        {
            for(auto& listener : _sceneCompListeners)
            {
                listener.get().onSceneComponentUpdated(compAny);
            }
        }
        return changed;
    }

    bool SceneDefinitionWrapper::removeSceneComponent(IdType typeId) noexcept
    {
        auto& comps = *_def->mutable_scene_components();
        auto itr = comps.find(typeId);
        if(itr == comps.end())
        {
            return false;
        }
        // copy since it will be destroyed
        auto comp = itr->second;
        comps.erase(itr);
        for(auto& listener : _sceneCompListeners)
        {
            listener.get().onSceneComponentRemoved(comp);
        }
        return true;
    }

    std::vector<std::reference_wrapper<SceneDefinitionWrapper::Any>> SceneDefinitionWrapper::getSceneComponents() noexcept
    {
        return protobuf::mapToSortedVector(*_def->mutable_scene_components());
    }

    void SceneDefinitionWrapper::clearSceneComponents() noexcept
    {
        auto& comps = *_def->mutable_scene_components();
        // copy since it will be destroyed
        auto compsCopy = comps;
        comps.clear();

        for(auto& listener : _sceneCompListeners)
        {
            for(auto& [typeId, comp] : compsCopy)
            {
                listener.get().onSceneComponentRemoved(comp);
            }
        }
    }

    EntityId SceneDefinitionWrapper::createEntity() noexcept
    {
        auto& reg = *_def->mutable_registry();
        auto const entityId = reg.entities() + 1;
        reg.set_entities(entityId);
        for(auto& listener : _entityListeners)
        {
            listener.get().onEntityCreated(entityId);
        }
        return entityId;
    }

    void SceneDefinitionWrapper::clearEntities() noexcept
    {
        auto& reg = *_def->mutable_registry();
        auto const lastEntityId = reg.entities();
        reg.set_entities(0);
        reg.clear_components();
        for(auto& listener : _entityListeners)
        {
            for(EntityId entityId = 0; entityId <= lastEntityId; ++entityId)
            {
                listener.get().onEntityDestroyed(entityId);
            }
        }
    }

    bool SceneDefinitionWrapper::setAsset(const std::filesystem::path& path, const Message& asset) noexcept
    {
        auto const typeId = protobuf::getTypeId(asset);
        auto& assetPack = *_def->mutable_assets();
        auto const result = assetPack.mutable_assets()->try_emplace(path.generic_string());
        auto& any = result.first->second;
        auto changed = false;
        if(protobuf::isAny(asset))
        {
            any = static_cast<const Any&>(asset);
            changed = true;
        }
        else
        {
            changed = any.PackFrom(asset);
        }
        if(changed)
        {
            for(auto& listener : _assetListeners)
            {
                listener.get().onAssetUpdated(path, any);
            }
        }
        return changed;
    }

    std::optional<std::filesystem::path> SceneDefinitionWrapper::addAsset(const std::filesystem::path& pathPrefix, const Message& asset) noexcept
    {
        auto const typeId = protobuf::getTypeId(asset);
        auto& assetPack = *_def->mutable_assets();
        auto& assets = *assetPack.mutable_assets();
        std::string path{pathPrefix.generic_string()};
        auto itr = assets.find(path);
        auto i = 0;
        while(itr != assets.end())
        {
            path = StringUtils::format("{}_{}", pathPrefix.generic_string(), ++i);
            itr = assets.find(path);
        }
        OptionalRef<Any> anyRef;
        if(protobuf::isAny(asset))
        {
            auto r = assets.emplace(path, static_cast<const Any&>(asset));
            anyRef = r.first->second;
        }
        else
        {
            anyRef = assets.emplace(path, Any{}).first->second;
            if(!anyRef->PackFrom(asset))
            {
                return std::nullopt;
            }
        }
        if(anyRef)
        {
            for(auto& listener : _assetListeners)
            {
                listener.get().onAssetAdded(path, *anyRef);
            }
        }

        return path;
    }

    void SceneDefinitionWrapper::clearAssets() noexcept
    {
        _def->mutable_assets()->clear_assets();
    }

    void SceneDefinitionWrapper::applyPrefabs() noexcept
    {
        for(auto& [entity, prefab] : getTypeComponents<Prefab>())
        {
            auto scene = getAsset<Definition>(prefab.scene_path());
            if(!scene)
            {
                continue;
            }
            applyPrefab(*scene, entity);
        }
    }

    void SceneDefinitionWrapper::applyPrefab(const Definition& prefab, EntityId parentEntity) noexcept
    {
        auto& sceneComps = *_def->mutable_scene_components();
        for(const auto& [typeId, sceneComp] : prefab.scene_components())
        {
            auto const itr = sceneComps.find(typeId);
            if(itr == sceneComps.end())
            {
                sceneComps.emplace(typeId, sceneComp);
            }
        }
        auto& assets = *_def->mutable_assets()->mutable_assets();
        for(const auto& [path, asset] : prefab.assets().assets())
        {
            auto const itr = assets.find(path);
            if(itr == assets.end())
            {
                assets.emplace(path, asset);
            }
        }
        auto& comps = *_def->mutable_registry()->mutable_components();
        std::unordered_map<EntityId, EntityId> entityMap{
            {nullEntityId, parentEntity},
        };
        for(const auto& [typeId, prefabTypeComps] : prefab.registry().components())
        {
            auto itr = comps.find(typeId);
            if(itr == comps.end())
            {
                itr = comps.emplace(typeId, protobuf::RegistryComponents{}).first;
            }
            auto* typeComps = &itr->second;
            for(const auto& [prefabEntity, prefabComp] : prefabTypeComps.components())
            {
                auto entity = prefabEntity;
                auto const itr2 = entityMap.find(prefabEntity);
                if(itr2 != entityMap.end())
                {
                    entity = itr2->second;
                }
                else
                {
                    entity = createEntity();
                    entityMap.emplace(prefabEntity, entity);
                }
                typeComps->mutable_components()->emplace(entity, prefabComp);
            }
        }
    }

    bool SceneDefinitionWrapper::setEntityComponent(EntityId entity, const Message& comp) noexcept
    {
        return setComponent(entity, comp);
    }

    bool SceneDefinitionWrapper::removeEntityComponent(EntityId entity, IdType typeId) noexcept
    {
        return removeComponent(entity, typeId);
    }

    bool SceneDefinitionWrapper::setCameraComponent(EntityId entityId, const Message& def) noexcept
    {
        auto camDef = getComponent<Camera::Definition>(entityId);
        if(!camDef)
        {
            camDef = Camera::createDefinition();
        }
        CameraDefinitionWrapper camWrap{*camDef};
        if(!camWrap.setComponent(def))
        {
            return false;
        }
        if(auto compAny = camWrap.getComponent(protobuf::getTypeId(def)))
        {
            for(auto& listener : _cameraCompListeners)
            {
                listener.get().onCameraComponentUpdated(entityId, *compAny);
            }
        }
        return {};
    }

    bool SceneDefinitionWrapper::removeCameraComponent(EntityId entityId, IdType type) noexcept
    {
        auto camDef = getComponent<Camera::Definition>(entityId);
        if(!camDef)
        {
            return false;
        }
        CameraDefinitionWrapper cam{*camDef};
        auto compAnyRef = cam.getComponent(type);
        if(!compAnyRef)
        {
            return false;
        }
        // copy since it will be destroyed
        auto compAny = *compAnyRef;
        if(!cam.removeComponent(type))
        {
            return false;
        }
        for(auto& listener : _cameraCompListeners)
        {
            listener.get().onCameraComponentRemoved(entityId, compAny);
        }
        return true;
    }

    std::vector<std::reference_wrapper<SceneDefinitionWrapper::Any>> SceneDefinitionWrapper::getComponents(EntityId entity) noexcept
    {
        std::vector<std::pair<uint32_t, std::reference_wrapper<Any>>> comps;
        for(auto& [typeId, typeComps] : *_def->mutable_registry()->mutable_components())
        {
            auto& components = *typeComps.mutable_components();
            auto const itr = components.find(entity);
            if(itr != components.end())
            {
                comps.emplace_back(typeId, itr->second);
            }
        }
        return protobuf::pairsToSortedVector(comps);
    }

    OptionalRef<SceneDefinitionWrapper::RegistryComponents> SceneDefinitionWrapper::getTypeComponents(IdType typeId) noexcept
    {
        auto& comps = *_def->mutable_registry()->mutable_components();
        auto const itr = comps.find(typeId);
        if(itr == comps.end())
        {
            return std::nullopt;
        }
        return itr->second;
    }

    OptionalRef<SceneDefinitionWrapper::Any> SceneDefinitionWrapper::getComponent(EntityId entity, IdType typeId) noexcept
    {
        auto const typeComps = getTypeComponents(typeId);
        if(!typeComps)
        {
            return std::nullopt;
        }
        auto& components = *typeComps->mutable_components();
        auto const itr = components.find(entity);
        if(itr == components.end())
        {
            return std::nullopt;
        }
        return itr->second;
    }

    bool SceneDefinitionWrapper::destroyEntity(EntityId entity) noexcept
    {
        bool found = false;
        for(auto& [typeId, typeComps] : *_def->mutable_registry()->mutable_components())
        {
            auto& components = *typeComps.mutable_components();
            auto const itr = components.find(entity);
            if(itr != components.end())
            {
                // copy since it will be destroyed
                auto comp = itr->second;
                components.erase(itr);
                found = true;
                for(auto& listener : _entityCompListeners)
                {
                    listener.get().onEntityComponentRemoved(entity, comp);
                }
            }
        }
        if(found)
        {
            for(auto& listener : _entityListeners)
            {
                listener.get().onEntityDestroyed(entity);
            }
        }

        return found;
    }

    expected<EntityId, std::string> SceneDefinitionWrapper::reparentEntity(EntityId childEntity, EntityId parentEntity) noexcept
    {
        if(isDescendant(parentEntity, childEntity))
        {
            return unexpected{"an entity cannot become a child of one of its own descendants"};
        }
        auto trans = getOrAddComponent<Transform>(childEntity);
        bool changed = false;
        EntityId oldParentEntity = trans.parent();
        if(oldParentEntity != parentEntity)
        {
            trans.set_parent(parentEntity);
            setComponent(childEntity, trans);

            for(auto& listener : _entityListeners)
            {
                listener.get().onEntityReparented(childEntity, parentEntity, oldParentEntity);
            }
        }
        return oldParentEntity;
    }

    bool SceneDefinitionWrapper::removeComponent(EntityId entity, IdType typeId) noexcept
    {
        auto const typeComps = getTypeComponents(typeId);
        if(!typeComps)
        {
            return false;
        }
        auto& comps = *typeComps->mutable_components();
        auto itr = comps.find(entity);
        if(itr == comps.end())
        {
            return false;
        }
        // copy since it will be removed
        auto comp = itr->second;
        comps.erase(itr);
        for(auto& listener : _entityCompListeners)
        {
            listener.get().onEntityComponentRemoved(entity, comp);
        }
        return true;
    }

    EntityId SceneDefinitionWrapper::removeComponent(const Any& anyComp) noexcept
    {
        auto const typeId = protobuf::getTypeId(anyComp);
        auto const typeComps = getTypeComponents(typeId);
        if(!typeComps)
        {
            return nullEntityId;
        }
        auto& comps = *typeComps->mutable_components();
        auto const itr = std::ranges::find_if(comps,
                                              [&anyComp](const auto& pair)
        {
            return &pair.second == &anyComp;
        });
        if(itr == comps.end())
        {
            return nullEntityId;
        }
        // copy since it will be removed
        auto comp = itr->second;
        auto entity = itr->first;
        comps.erase(itr);
        for(auto& listener : _entityCompListeners)
        {
            listener.get().onEntityComponentRemoved(entity, comp);
        }
        return entity;
    }

    bool SceneDefinitionWrapper::setComponent(EntityId entity, const Message& comp) noexcept
    {
        auto typeId = protobuf::getTypeId(comp);
        auto& components = _def->mutable_registry()->mutable_components()->try_emplace(typeId).first->second;
        auto const result = components.mutable_components()->try_emplace(entity);
        auto changed = false;
        auto& compAny = result.first->second;
        if(protobuf::isAny(comp))
        {
            compAny = static_cast<const Any&>(comp);
            changed = true;
        }
        else
        {
            changed = compAny.PackFrom(comp);
        }
        if(changed)
        {
            for(auto& listener : _entityCompListeners)
            {
                listener.get().onEntityComponentUpdated(entity, compAny);
            }
        }
        return changed;
    }

    std::unordered_map<std::filesystem::path, OptionalRef<SceneDefinitionWrapper::Any>> SceneDefinitionWrapper::getAssets(IdType typeId) noexcept
    {
        auto& assetPack = *_def->mutable_assets();
        std::unordered_map<std::filesystem::path, OptionalRef<Any>> assets;
        assets.reserve(assetPack.assets_size());
        for(auto& [path, any] : *assetPack.mutable_assets())
        {
            if(typeId != 0 && protobuf::getTypeId(any) != typeId)
            {
                continue;
            }
            assets[path] = any;
        }
        return assets;
    }

    std::unordered_map<std::filesystem::path, OptionalRef<SceneDefinitionWrapper::Any>> SceneDefinitionWrapper::getAssets(const std::filesystem::path& parentPath) noexcept
    {
        auto ppath = parentPath;
        if(ppath == ".")
        {
            ppath = std::filesystem::path{};
        }
        auto& assetPack = *_def->mutable_assets();
        std::unordered_map<std::filesystem::path, OptionalRef<Any>> assets;
        assets.reserve(assetPack.assets_size());
        for(auto& [pathStr, any] : *assetPack.mutable_assets())
        {
            std::filesystem::path const path{pathStr};
            if(path.parent_path() == ppath)
            {
                assets[path] = any;
            }
            else if(auto childPath = getChildPath(path, ppath))
            {
                assets[*childPath] = nullptr;
            }
        }
        return assets;
    }

    OptionalRef<SceneDefinitionWrapper::Any> SceneDefinitionWrapper::getAsset(const std::filesystem::path& path)
    {
        auto& assets = *_def->mutable_assets()->mutable_assets();
        auto const itr = assets.find(path.generic_string());
        if(itr == assets.end())
        {
            return std::nullopt;
        }

        return itr->second;
    }

    bool SceneDefinitionWrapper::removeAsset(const std::filesystem::path& path) noexcept
    {
        auto& assets = *_def->mutable_assets()->mutable_assets();
        auto itr = assets.find(path.generic_string());
        auto removed = false;
        if(itr != assets.end())
        {
            // copy since it will be destroued
            auto asset = itr->second;
            assets.erase(itr);
            removed = true;
            for(auto& listener : _assetListeners)
            {
                listener.get().onAssetRemoved(path, asset);
            }
        }
        for(auto const& childPath : getFolderAssetPaths(path))
        {
            removed |= removeAsset(childPath);
        }
        return removed;
    }

    bool SceneDefinitionWrapper::removeAsset(const Any& anyAsset) noexcept
    {
        auto const anyStr = anyAsset.SerializeAsString();
        auto& assets = *_def->mutable_assets()->mutable_assets();
        auto const itr = std::ranges::find_if(assets,
                                              [&anyAsset](const auto& pair)
        {
            return &pair.second == &anyAsset;
        });
        if(itr == assets.end())
        {
            return false;
        }
        // copy since it will be destroyed
        std::filesystem::path path{itr->first};
        auto asset = itr->second;
        assets.erase(itr);
        for(auto& listener : _assetListeners)
        {
            listener.get().onAssetRemoved(path, asset);
        }
        return true;
    }

    bool SceneDefinitionWrapper::changeAssetPath(const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept
    {
        auto assetRef = getAsset(oldPath);
        if(assetRef)
        {
            return changeAssetFilePath(*assetRef, oldPath, newPath);
        }
        return changeAssetFolderPath(oldPath, newPath);
    }

    void SceneDefinitionWrapper::notifyAssetPathChanged(const std::filesystem::path& newPath, const std::filesystem::path& oldPath) noexcept
    {
        if(auto asset = getAsset(newPath))
        {
            for(auto& listener : _assetListeners)
            {
                listener.get().onAssetPathChanged(newPath, oldPath, *asset);
            }
        }
    }

    void SceneDefinitionWrapper::addEntityListener(IEntityListener& listener) noexcept
    {
        _entityListeners.emplace_back(listener);
    }

    void SceneDefinitionWrapper::addSceneComponentListener(ISceneComponentListener& listener) noexcept
    {
        _sceneCompListeners.emplace_back(listener);
    }

    void SceneDefinitionWrapper::addEntityComponentListener(IEntityComponentListener& listener) noexcept
    {
        _entityCompListeners.emplace_back(listener);
    }

    void SceneDefinitionWrapper::addCameraComponentListener(ICameraComponentListener& listener) noexcept
    {
        _cameraCompListeners.emplace_back(listener);
    }

    void SceneDefinitionWrapper::addAssetListener(IAssetListener& listener) noexcept
    {
        _assetListeners.emplace_back(listener);
    }

    bool SceneDefinitionWrapper::removeEntityListener(IEntityListener& listener) noexcept
    {
        return std::erase(_entityListeners, std::ref(listener)) > 0;
    }

    bool SceneDefinitionWrapper::removeSceneComponentListener(ISceneComponentListener& listener) noexcept
    {
        return std::erase(_sceneCompListeners, std::ref(listener)) > 0;
    }

    bool SceneDefinitionWrapper::removeEntityComponentListener(IEntityComponentListener& listener) noexcept
    {
        return std::erase(_entityCompListeners, std::ref(listener)) > 0;
    }

    bool SceneDefinitionWrapper::removeCameraComponentListener(ICameraComponentListener& listener) noexcept
    {
        return std::erase(_cameraCompListeners, std::ref(listener)) > 0;
    }

    bool SceneDefinitionWrapper::removeAssetListener(IAssetListener& listener) noexcept
    {
        return std::erase(_assetListeners, std::ref(listener)) > 0;
    }

    bool SceneDefinitionWrapper::changeAssetFilePath(const Any& asset, const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept
    {
        auto& assets = *_def->mutable_assets()->mutable_assets();
        auto newPathStr = newPath.generic_string();
        auto itr = assets.find(newPathStr);
        if(itr != assets.end())
        {
            return false;
        }
        itr = assets.emplace(newPathStr, asset).first;
        assets.erase(oldPath.generic_string());
        for(auto& listener : _assetListeners)
        {
            listener.get().onAssetPathChanged(newPath, oldPath, itr->second);
        }
        return true;
    }

    bool SceneDefinitionWrapper::changeAssetFolderPath(const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept
    {
        auto const oldFolder = oldPath.lexically_normal();
        auto const newFolder = newPath.lexically_normal();
        auto const childPaths = getFolderAssetPaths(oldFolder);
        if(childPaths.empty())
        {
            return false;
        }
        for(auto const& childPath : childPaths)
        {
            auto const childNewPath = (newFolder / childPath.lexically_relative(oldFolder)).lexically_normal();
            if(auto const asset = getAsset(childPath))
            {
                changeAssetFilePath(*asset, childPath, childNewPath);
            }
        }
        return true;
    }

    Scene SceneLoaderImpl::_emptyScene{};

    SceneLoaderImpl::SceneLoaderImpl() noexcept
        : _scene{_emptyScene}, _loader{_scene->getRegistry()}
    {
    }

    IAssetContext& SceneLoaderImpl::getAssets() noexcept
    {
        return getAssetPack();
    }

    AssetPack& SceneLoaderImpl::getAssetPack() noexcept
    {
        return *_assetPack;
    }

    const AssetPack& SceneLoaderImpl::getAssetPack() const noexcept
    {
        return *_assetPack;
    }

    void SceneLoaderImpl::setParent(Entity entity) noexcept
    {
        _parentEntity = entity;
    }

    void SceneLoaderImpl::setAssetPackConfig(AssetPackConfig assetConfig) noexcept
    {
        _assetConfig = std::move(assetConfig);
    }

    void SceneLoaderImpl::addComponentListener(ComponentListener func) noexcept
    {
        _compListeners.push_back(std::move(func));
    }

    void SceneLoaderImpl::clearComponentListeners() noexcept
    {
        _compListeners.clear();
    }

    SceneLoaderImpl::Result SceneLoaderImpl::callComponentListeners(const Any& compAny, Entity entity) noexcept
    {
        std::vector<std::string> errors;
        for(auto const& listener : _compListeners)
        {
            auto result = listener(compAny, entity);
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        return StringUtils::joinExpectedErrors(errors);
    }

    const Scene& SceneLoaderImpl::getScene() const noexcept
    {
        return *_scene;
    }

    Scene& SceneLoaderImpl::getScene() noexcept
    {
        return *_scene;
    }

    const SceneLoaderImpl::Definition& SceneLoaderImpl::getDefinition() const noexcept
    {
        return *_sceneDef;
    }

    Entity SceneLoaderImpl::getEntity(EntityId entityId) const noexcept
    {
        if(entityId == nullEntityId)
        {
            return _parentEntity;
        }
        return _loader.map(Entity{entityId});
    }

    void SceneLoaderImpl::setWorkCallQueue(OptionalRef<ICallQueue> queue) noexcept
    {
        _queue = queue;
    }

    LoadProgress& SceneLoaderImpl::getProgress() noexcept
    {
        return _progress;
    }

    Task<SceneLoaderImpl::EntityResult> SceneLoaderImpl::load(std::stop_token stop, const Scene::Definition& sceneDef, Scene& scene) noexcept
    {
        _loader = entt::continuous_loader{scene.getRegistry()};
        _sceneDef = sceneDef;
        _scene = scene;
        _typeId = 0;
        _count = 0;

        _assetPack = std::make_unique<AssetPack>(_sceneDef->assets(), _assetConfig);

        _loader.get<entt::entity>(*this);

        LoadProgress loadProgress{_progress, 0.F, 0.7F};
        LoadProgress postLoadProgress{_progress, 0.7F, 1.F};
        size_t step = 0;
        for(auto const& func : _loadFuncs)
        {
            loadProgress.report(step++, _loadFuncs.size(), "Loading components");
            auto result = func();
            if(!result)
            {
                // the pending closures point to the definition of this load
                _loadFuncs.clear();
                _postLoadFuncs.clear();
                co_return unexpected{result.error()};
            }
            co_await stopPoint();
            if(_queue)
            {
                co_await scheduleOn(_queue);
            }
        }

        _loader.orphans();
        std::vector<std::string> errors;

        ConstSceneDefinitionWrapper const sceneWrap{sceneDef};

        step = 0;
        for(auto const& func : _postLoadFuncs)
        {
            postLoadProgress.report(step++, _postLoadFuncs.size(), "Finalizing scene");
            auto result = func();
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
            co_await stopPoint();
            if(_queue)
            {
                co_await scheduleOn(_queue);
            }
        }
        _postLoadFuncs.clear();
        if(!errors.empty())
        {
            co_return unexpected{StringUtils::joinErrors(errors)};
        }

        auto roots = sceneWrap.getRootEntities();
        if(roots.empty())
        {
            co_return Entity{entt::null};
        }

        co_return getEntity(roots.back());
    }

    void SceneLoaderImpl::operator()(std::underlying_type_t<Entity>& count) noexcept
    {
        if(!_sceneDef)
        {
            addError("Definition not loaded");
            return;
        }
        const auto& reg = _sceneDef->registry();
        if(_typeId == 0)
        {
            count = reg.entities();
        }
        else
        {
            count = 0;
            const auto& typeComps = reg.components();
            auto const itr = typeComps.find(_typeId);
            if(itr != typeComps.end())
            {
                count = itr->second.components_size();
            }
        }
        _count = 0;
    }

    void SceneLoaderImpl::operator()(Entity& entity) noexcept
    {
        if(_typeId == 0)
        {
            entity = static_cast<Entity>(++_count);
        }
        else
        {
            auto const data = getComponentData();
            entity = Entity{data.entityId};
        }
    }

    void SceneLoaderImpl::addError(std::string_view error) noexcept
    {
        _errors.emplace_back(error);
    }

    SceneLoaderImpl::ComponentData SceneLoaderImpl::getComponentData() noexcept
    {
        static const ComponentData emptyResult{.entityId = entt::null, .any = nullptr};
        if(!_sceneDef)
        {
            addError("Definition not loaded");
            return emptyResult;
        }
        const auto& typeComps = _sceneDef->registry().components();
        auto const itr = typeComps.find(_typeId);
        if(itr == typeComps.end())
        {
            addError("Could not find component type");
            return emptyResult;
        }
        const auto& comps = itr->second.components();
        auto itr2 = comps.begin();
        for(size_t i = 0; i < _count && itr2 != comps.end(); ++i)
        {
            ++itr2;
        }
        if(itr2 == comps.end())
        {
            addError("Could not find component");
            return emptyResult;
        }
        return {.entityId = itr2->first, .any = &itr2->second};
    }

    void SceneLoaderImpl::addLoad(LoadFunction&& func)
    {
        _loadFuncs.push_back(std::move(func));
    }

    void SceneLoaderImpl::addPostLoad(LoadFunction&& func)
    {
        _postLoadFuncs.push_back(std::move(func));
        ++_count;
    }

    SceneLoaderImpl::Result SceneLoaderImpl::beforeLoadComponent(IdType typeId) noexcept
    {
        _errors.clear();
        _typeId = typeId;
        return {};
    }

    SceneLoaderImpl::Result SceneLoaderImpl::afterLoadComponent(IdType /*typeId*/) noexcept
    {
        if(!_errors.empty())
        {
            auto msg = StringUtils::joinErrors(_errors);
            _errors.clear();
            return unexpected{std::move(msg)};
        }
        return {};
    }

    entt::continuous_loader& SceneLoaderImpl::getLoader() noexcept
    {
        return _loader;
    }

    SceneArchive::SceneArchive(SceneLoaderImpl& impl) noexcept
        : _impl{impl}
    {
    }

    void SceneArchive::operator()(std::underlying_type_t<Entity>& count) noexcept
    {
        _impl(count);
    }

    void SceneArchive::operator()(Entity& entity) noexcept
    {
        _impl(entity);
    }

    Entity SceneArchive::getEntity(EntityId entityId) const noexcept
    {
        return _impl.getEntity(entityId);
    }

    Scene& SceneArchive::getScene() noexcept
    {
        return _impl.getScene();
    }

    void SceneArchive::addError(std::string_view error) noexcept
    {
        _impl.addError(error);
    }

    SceneArchive::ComponentData SceneArchive::getComponentData() noexcept
    {
        return _impl.getComponentData();
    }

    IComponentLoadContext& SceneArchive::getComponentLoadContext() noexcept
    {
        return _impl;
    }

    void SceneArchive::addPostLoad(LoadFunction&& func)
    {
        _impl.addPostLoad(std::move(func));
    }

    SceneArchive::Result SceneArchive::callComponentListeners(const Any& compAny, Entity entity) noexcept
    {
        return _impl.callComponentListeners(compAny, entity);
    }

    SceneLoader::SceneLoader() noexcept
        : _impl{std::make_unique<SceneLoaderImpl>()}, _archive{*_impl}
    {
        registerSceneComponent<FreelookController>();
        registerSceneComponent<FrameAnimationUpdater>();
        registerSceneComponent<RmluiSceneComponent>();
        registerSceneComponent<SkeletalAnimationSceneComponent>();
        registerSceneComponent<physics3d::PhysicsSystem>();

        registerComponent<Transform>();
        registerComponent<Renderable>();
        registerComponent<Camera>();
        registerComponent<Skinnable>();
        registerComponent<PointLight>();
        registerComponent<DirectionalLight>();
        registerComponent<SpotLight>();
        registerComponent<AmbientLight>();
        registerComponent<physics3d::PhysicsBody>();
        registerComponent<physics3d::CharacterController>();
        registerComponent<BoundingBox>();
        registerComponent<Prefab>();

        registerCameraComponent<ForwardRenderer>();
        registerCameraComponent<DeferredRenderer>();
        registerCameraComponent<RmluiRenderer>();
        registerCameraComponent<SkeletalAnimationRenderComponent>();
        registerCameraComponent<OcclusionCuller>();
        registerCameraComponent<FrustumCuller>();
        registerCameraComponent<CullingDebugRenderer>();
        registerCameraComponent<SkyboxRenderer>();
        registerCameraComponent<GridRenderer>();
        registerCameraComponent<LightingRenderComponent>();
#ifdef _DEBUG
        registerCameraComponent<physics3d::PhysicsDebugRenderer>();
#endif
        registerCameraComponent<ShadowRenderer>();
        registerCameraComponent<ShadowDebugRenderer>();
        registerCameraComponent<TextRenderer>();
    }

    SceneLoader::~SceneLoader() noexcept = default;

    const SceneLoader::Definition& SceneLoader::getDefinition() const noexcept
    {
        return _impl->getDefinition();
    }

    Entity SceneLoader::addEntity(EntityId entityId) noexcept
    {
        using Count = std::underlying_type_t<Entity>;
        struct Archive final
        {
            EntityId id;
            void operator()(Count& count) noexcept
            {
                count = 1;
            }
            void operator()(Entity& entity) noexcept
            {
                entity = Entity{id};
            }
        } archive{entityId};
        _impl->getLoader().get<entt::entity>(archive);
        return _impl->getEntity(entityId);
    }

    SceneLoader& SceneLoader::setWorkCallQueue(OptionalRef<ICallQueue> queue) noexcept
    {
        _impl->setWorkCallQueue(queue);
        return *this;
    }

    LoadProgress& SceneLoader::getProgress() noexcept
    {
        return _impl->getProgress();
    }

    Task<SceneLoader::EntityResult> SceneLoader::loadAsync(std::stop_token stop, const Definition& sceneDef, Scene& scene) noexcept
    {
        return _impl->load(std::move(stop), sceneDef, scene);
    }

    SceneLoader::EntityResult SceneLoader::load(const Definition& sceneDef, Scene& scene) noexcept
    {
        auto outcome = blockOn(loadAsync(std::stop_token{}, sceneDef, scene));
        if(!outcome)
        {
            return unexpected<std::string>{"task stopped"};
        }
        return std::move(*outcome);
    }

    SceneArchive& SceneLoader::getArchive() noexcept
    {
        return _archive;
    }

    IComponentLoadContext& SceneLoader::getComponentLoadContext() noexcept
    {
        return *_impl;
    }

    const IComponentLoadContext& SceneLoader::getComponentLoadContext() const noexcept
    {
        return *_impl;
    }

    AssetPack& SceneLoader::getAssetPack() noexcept
    {
        return _impl->getAssetPack();
    }

    const AssetPack& SceneLoader::getAssetPack() const noexcept
    {
        return _impl->getAssetPack();
    }

    SceneLoader& SceneLoader::setParent(Entity entity) noexcept
    {
        _impl->setParent(entity);
        return *this;
    }

    SceneLoader& SceneLoader::addComponentListener(ComponentListener func) noexcept
    {
        _impl->addComponentListener(std::move(func));
        return *this;
    }

    SceneLoader& SceneLoader::clearComponentListeners() noexcept
    {
        _impl->clearComponentListeners();
        return *this;
    }

    SceneLoader& SceneLoader::setAssetPackConfig(AssetPackConfig assetConfig) noexcept
    {
        _impl->setAssetPackConfig(std::move(assetConfig));
        return *this;
    }

    void SceneLoader::addLoad(LoadFunction&& func)
    {
        return _impl->addLoad(std::move(func));
    }

    SceneLoader::Result SceneLoader::beforeLoadComponent(IdType typeId) noexcept
    {
        return _impl->beforeLoadComponent(typeId);
    }

    SceneLoader::Result SceneLoader::afterLoadComponent(IdType typeId) noexcept
    {
        return _impl->afterLoadComponent(typeId);
    }

    entt::continuous_loader& SceneLoader::getLoader() noexcept
    {
        return _impl->getLoader();
    }

    SceneDefinitionCompiler::SceneDefinitionCompiler(Config config, OptionalRef<IProgramDefinitionLoader> progLoader) noexcept
        : _config{std::move(config)}, _progLoader{std::move(progLoader)}
    {
    }

    SceneDefinitionCompiler& SceneDefinitionCompiler::addStep(Step step) noexcept
    {
        _steps.push_back(std::move(step));
        return *this;
    }

    expected<void, std::string> SceneDefinitionCompiler::operator()(Definition& def)
    {
        SceneDefinitionWrapper scene{def};
        for(auto& [path, progSrc] : scene.getAssets<Program::Source>())
        {
            ProgramCompiler progCompiler{_config.progCompiler};
            auto result = progCompiler(progSrc);
            if(!result)
            {
                return unexpected{StringUtils::format("failed to compile program {}: {}", path.generic_string(), result.error())};
            }
            scene.setAsset(path, result.value());
        }
        auto& alloc = _config.alloc ? *_config.alloc : _defAlloc;
        for(auto& [path, texSrc] : scene.getAssets<Texture::Source>())
        {
            Texture::Definition def;
            auto result = TextureDefinitionWrapper{def}.loadSource(texSrc, alloc, _config.generateTextureMips);
            if(!result)
            {
                return unexpected{StringUtils::format("failed to load texture {}: {}", path.generic_string(), result.error())};
            }
            scene.setAsset(path, def);
        }

        bgfx::VertexLayout vertexLayout;
        if(_config.vertexLayout)
        {
            vertexLayout = *_config.vertexLayout;
        }
        else
        {
            auto layoutResult = StandardProgramLoader::loadDefaultVertexLayout();
            if(!layoutResult)
            {
                return unexpected{StringUtils::format("failed to load vertex layout: {}", layoutResult.error())};
            }
            vertexLayout = std::move(layoutResult).value();
        }

        for(auto& [path, meshSrc] : scene.getAssets<Mesh::Source>())
        {
            MeshConfig const config{.index32 = meshSrc.index32()};
            auto const def = MeshData{meshSrc}.createDefinition(vertexLayout, config);
            scene.setAsset(path, def);
        }

        for(auto& step : _steps)
        {
            auto result = step(scene);
            if(!result)
            {
                return result;
            }
        }

        return {};
    }

    SceneLoader::Definition SceneLoader::createDefinition(bool empty) noexcept
    {
        Definition def;
        SceneDefinitionWrapper scene{def};

        scene.setName("Scene");
        scene.setSceneComponent(SkeletalAnimationSceneComponent::createDefinition());

        auto const camEntity = scene.createEntity();

        auto cam = Camera::createDefinition();
        CameraDefinitionWrapper camWrapper{cam};
        camWrapper.setComponent(LightingRenderComponent::createDefinition());
        camWrapper.setComponent(ShadowRenderer::createDefinition());
        camWrapper.setComponent(DeferredRenderer::createDefinition());
        camWrapper.setComponent(SkeletalAnimationRenderComponent::createDefinition());
        scene.setComponent(camEntity, cam);

        auto camTrans = Transform::createDefinition();
        camTrans.set_name("Main Camera");
        *camTrans.mutable_position() = convert<protobuf::Vec3>(glm::vec3{0.F, 1.F, -5.F});
        scene.setComponent(camEntity, camTrans);

        if(empty)
        {
            return def;
        }

        auto const lightsEntity = scene.createEntity();
        auto lightsTrans = Transform::createDefinition();
        lightsTrans.set_name("Lighting");
        scene.setComponent(lightsEntity, lightsTrans);

        auto const ambLightEntity = scene.createEntity();
        auto ambLight = AmbientLight::createDefinition();
        ambLight.set_intensity(0.2F);
        scene.setComponent(ambLightEntity, ambLight);
        auto ambLightTrans = Transform::createDefinition();
        ambLightTrans.set_name("Ambient Light");
        ambLightTrans.set_parent(entt::to_integral(lightsEntity));
        scene.setComponent(ambLightEntity, ambLightTrans);

        auto const dirLightEntity = scene.createEntity();
        auto dirLight = DirectionalLight::createDefinition();
        dirLight.set_intensity(3.F);
        scene.setComponent(dirLightEntity, dirLight);
        auto dirLightTrans = Transform::createDefinition();
        dirLightTrans.set_name("Directional Light");
        dirLightTrans.set_parent(entt::to_integral(lightsEntity));
        *dirLightTrans.mutable_position() = convert<protobuf::Vec3>(glm::vec3{0.F, 3.F, 0.F});
        auto const rot = glm::quat{glm::radians(glm::vec3{50.F, -30.F, 0.F})};
        *dirLightTrans.mutable_rotation() = convert<protobuf::Quat>(rot);
        scene.setComponent(dirLightEntity, dirLightTrans);

        auto mesh = Mesh::createSource();
        mesh.set_name("Default Mesh");
        std::string meshPath = "default/mesh";
        scene.setAsset(meshPath, mesh);

        auto mat = Material::createDefinition();
        mat.set_name("Default");
        std::string matPath = "default/material";
        scene.setAsset(matPath, mat);

        auto const renderableEntity = scene.createEntity();
        auto renderable = Renderable::createDefinition();
        renderable.set_mesh_path(meshPath);
        renderable.set_material_path(matPath);
        scene.setComponent(renderableEntity, renderable);

        auto renderableTrans = Transform::createDefinition();
        renderableTrans.set_name("Sphere");
        scene.setComponent(renderableEntity, renderableTrans);

        return def;
    }
} // namespace darmok
