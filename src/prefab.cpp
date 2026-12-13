#include <darmok/asset_pack.hpp>
#include <darmok/expected.hpp>
#include <darmok/prefab.hpp>
#include <darmok/scene.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/string.hpp>
#include <darmok/transform.hpp>
#include <format>
#include <string>
#include <utility>

namespace darmok
{
    Prefab::Prefab(std::string scenePath) noexcept
        : _scenePath{std::move(scenePath)}
    {
    }

    expected<void, std::string> Prefab::load(const Definition& def, IComponentLoadContext& ctxt) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            auto& scene = ctxt.getScene();
            auto const entity = scene.getEntity(*this);

            // destroy children
            if(auto const trans = scene.getComponent<Transform>(entity))
            {
                for(auto const child : trans->getChildren())
                {
                    auto const childEntity = scene.getEntity(child.get());
                    scene.destroyEntity(childEntity);
                }
            }

            if(def.scene_path().empty())
            {
                return {};
            }
            auto sceneDefResult = ctxt.getAssets().getSceneDefinitionLoader().load(def.scene_path());
            if(!sceneDefResult)
            {
                return unexpected<std::string>(StringUtils::format("loading prefab scene definition: {}", sceneDefResult.error()));
            }

            auto const sceneDef = sceneDefResult.value();

            SceneLoader loader;
            loader.setAssetPackConfig(AssetPackConfig{
                .fallback = ctxt.getAssets(),
            });
            loader.setParent(entity);
            auto loadResult = loader.load(*sceneDef, scene);
            if(!loadResult)
            {
                return unexpected<std::string>(StringUtils::format("loading prefab scene: {}", loadResult.error()));
            }
            _scenePath = def.scene_path();

            return {};
        });
    }

    Prefab::Definition Prefab::createDefinition() noexcept
    {
        return {};
    }
} // namespace darmok