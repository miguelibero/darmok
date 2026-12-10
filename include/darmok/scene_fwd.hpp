#pragma once

#include <entt/entt.hpp>

namespace darmok
{
    using Entity = entt::entity;
    using EntityId = entt::entt_traits<darmok::Entity>::entity_type;
    using IdType = entt::id_type;
    using EntityRegistry = entt::registry;
    using EntitySparseSet = entt::sparse_set;
    using EntityStorage = entt::storage<Entity>;
    using SceneSnapshot = entt::snapshot;
    using SceneSnapshotLoader = entt::snapshot_loader;
    using SceneContinuousLoader = entt::continuous_loader;

    constexpr EntityId nullEntityId = 0;
} // namespace darmok

namespace std
{
    template <>
    struct hash<entt::type_info>
    {
        std::size_t operator()(const entt::type_info& typeInfo) const noexcept
        {
            return typeInfo.hash();
        }
    };
} // namespace std