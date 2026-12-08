

#include <darmok/app.hpp>
#include <darmok/scene.hpp>
#include <darmok/asset.hpp>
#include <darmok/input.hpp>
#include <darmok/mesh.hpp>
#include <darmok/anim.hpp>
#include <darmok/transform.hpp>
#include <darmok/texture.hpp>
#include <darmok/texture_atlas.hpp>
#include <darmok/camera.hpp>
#include <darmok/window.hpp>
#include <darmok/program.hpp>
#include <darmok/material.hpp>
#include <darmok/render_scene.hpp>
#include <darmok/render_forward.hpp>
#include <darmok/scene_filter.hpp>
#include <darmok/shape.hpp>
#include <darmok/coroutine.hpp>
#include <darmok/task.hpp>

namespace
{
	using namespace darmok;

	struct Culling2D final
	{
		bool v; // entt does not accept empty structs
	};

	struct Culling3D final
	{
		bool v; // entt does not accept empty structs
	};

	Task<expected<void, std::string>> screenBounce(std::stop_token, CoroutineUpdater& updater, Window& win, Transform& trans, glm::vec2 size, float speed)
	{
		glm::vec2 dir{ speed };
		while (true)
		{
			auto dt = co_await updater.nextFrame();
			auto margin = size * 0.5F * glm::vec2{ trans.getScale() };
			auto max = glm::vec2{ win.getPixelSize() } - margin;
			auto min = margin;
			auto pos = trans.getPosition() + (glm::vec3{ dir, 0 } * dt);
			if (pos.x > max.x)
			{
				pos.x = max.x;
				dir.x *= -1;
			}
			if (pos.y > max.y)
			{
				pos.y = max.y;
				dir.y *= -1;
			}
			if (pos.x < min.x)
			{
				pos.x = min.x;
				dir.x *= -1;
			}
			if (pos.y < min.y)
			{
				pos.y = min.y;
				dir.y *= -1;
			}
			trans.setPosition(pos);
		}
	}

	Task<expected<void, std::string>> rotate(std::stop_token, CoroutineUpdater& updater, Transform& trans, float speed)
	{
		while (true)
		{
			auto dt = co_await updater.nextFrame();
			auto r = trans.getRotation() * glm::quat(glm::radians(glm::vec3(0, dt * speed, 0)));
			trans.setRotation(r);
		}
	}

	class SceneSampleAppDelegate final : public IAppDelegate
	{
	public:
		SceneSampleAppDelegate(App& app) noexcept
			: _app{ app }
		{
		}

		expected<void, std::string> init() noexcept override
		{
			auto& scene = *_app.tryAddComponent<SceneAppComponent>()->getScene();
			scene.tryAddSceneComponent<FrameAnimationUpdater>();

			auto cam3d = scene.createEntity();
			scene.addComponent<Transform>(cam3d)
				.setPosition(glm::vec3{ 0.f, 2.f, -2.f })
				.lookAt(glm::vec3{ 0, 0, 0 });
			scene.addComponent<Camera>(cam3d)
				.setPerspective(glm::radians(60.f), 0.3f, 1000.f)
				.setCullingFilter<Culling3D>()
				.tryAddComponent<ForwardRenderer>(false);

			auto cam2d = scene.createEntity();
			auto renderer = scene.addComponent<Camera>(cam2d)
				.setOrtho(glm::vec2{ 0.f })
				.setCullingFilter<Culling2D>()
				.tryAddComponent<ForwardRenderer>(false);

            _vertexLayout = renderer->getVertexLayout();

			_debugMaterial = std::make_shared<Material>(Colors::red(), Material::Definition::Unlit);
			_debugMaterial->primitiveType = Material::Definition::Line;

			_app.startCoroutine([this, &scene](std::stop_token stop, CoroutineUpdater&)
			{
				return loadAssets(stop, scene);
			});
			return {};
		}

		// the textures are loaded in the background, the scene fills up when they are ready
		Task<expected<void, std::string>> loadAssets(std::stop_token stop, Scene& scene)
		{
			auto bounceResult = co_await createBouncingSprite(stop, scene);
			if (!bounceResult)
			{
				co_return bounceResult;
			}
			auto cubeResult = co_await createRotatingCube(stop, scene);
			if (!cubeResult)
			{
				co_return cubeResult;
			}
			createSpriteAnimation(scene);
			co_return expected<void, std::string>{};
		}

		Task<expected<void, std::string>> createBouncingSprite(std::stop_token stop, Scene& scene) noexcept
		{
			auto texResult = co_await _app.getAssets().getTextureLoader().loadAsync(stop, "engine.png");
			if (!texResult)
			{
				co_return unexpected<std::string>{ std::move(texResult).error() };
			}
			auto tex = std::move(texResult).value();
			auto sprite = scene.createEntity();
			auto& trans = scene.addComponent<Transform>(sprite);
			float scale = 0.5f;
			auto& win = _app.getWindow();
			auto fbScale = win.getFramebufferScale();

			MeshData meshData{ Rectangle{tex->getSize()}};
			meshData.scalePositions(glm::vec3{ 0.5f } * glm::vec3{ fbScale, 1.f });

			auto meshResult = meshData.createMesh(_vertexLayout);
			auto mesh = std::make_shared<Mesh>(std::move(meshResult).value());
			auto mat = std::make_shared<Material>(tex, Material::Definition::Unlit);
			mat->opacityType = Material::Definition::Transparent;
			scene.addComponent<Renderable>(sprite, std::move(mesh), mat);

			auto spriteBorder = scene.createEntity();
			auto size = scale * glm::vec2{ tex->getSize() } *fbScale;
			meshData = MeshData{ Rectangle::standard(), Mesh::Definition::FillOutline };
			meshData.scalePositions(glm::vec3{ size, 0.f });
            meshResult = meshData.createMesh(_vertexLayout);
			auto debugMesh = std::make_shared<Mesh>(std::move(meshResult).value());

			scene.addComponent<Renderable>(spriteBorder, std::move(debugMesh), _debugMaterial);
			scene.addComponent<Transform>(spriteBorder).setParent(trans);
			scene.addComponent<Culling2D>(spriteBorder);

			scene.addComponent<Culling2D>(sprite);
			_app.startCoroutine([&win, &trans, size](std::stop_token stop, CoroutineUpdater& updater)
			{
				return screenBounce(stop, updater, win, trans, size, 100.f);
			});
			co_return expected<void, std::string>{};
		}

		void createSpriteAnimation(Scene& scene) noexcept
		{
			auto texAtlasDef = _app.getAssets().getTextureAtlasLoader().loadDefinition("warrior-0.xml").value();
			auto texDef = _app.getAssets().getTextureLoader().loadDefinition(texAtlasDef->texture_path()).value();
			texDef->set_flags(texDef->flags() | BGFX_SAMPLER_MAG_POINT);
			auto texAtlas = _app.getAssets().getTextureAtlasLoader().loadResource(texAtlasDef).value();
			static const std::string animNamePrefix = "Attack/";
			auto animBounds = texAtlas->getBounds(animNamePrefix);
			auto anim = scene.createEntity();
			auto& win = _app.getWindow();

			TextureAtlasMeshConfig config;
			config.offset = -glm::vec3{ animBounds.size.x, animBounds.size.y, 0.f } / 2.f;
			config.scale = glm::vec3{ 2.f } *glm::vec3{ win.getFramebufferScale(), 1.f };
            auto frames = texAtlas->createAnimation(_vertexLayout, animNamePrefix, 0.1f, config);
			
			auto material = std::make_shared<Material>(texAtlas->texture, Material::Definition::Unlit);
			material->opacityType = Material::Definition::Transparent;
			auto& renderable = scene.addComponent<Renderable>(anim, material);
			scene.addComponent<FrameAnimation>(anim, frames, renderable);
			
			scene.addComponent<Culling2D>(anim);
			auto& winSize = win.getPixelSize();
			scene.addComponent<Transform>(anim, glm::vec3{ winSize, 0.f } / 2.f);
		}

		Task<expected<void, std::string>> createRotatingCube(std::stop_token stop, Scene& scene) noexcept
		{
			auto texResult = co_await _app.getAssets().getTextureLoader().loadAsync(stop, "brick.png");
			if (!texResult)
			{
				co_return unexpected<std::string>{ std::move(texResult).error() };
			}
			auto texture = std::move(texResult).value();
			auto material = std::make_shared<Material>(texture, Material::Definition::Unlit);
			material->baseColor = Colors::red();

			auto meshData = MeshData{ Cube{} };
			meshData.subdivideDensity(0.25F);
            auto cubeMesh = std::make_shared<Mesh>(meshData.createMesh(_vertexLayout).value());

			auto cube = scene.createEntity();
			scene.addComponent<Culling3D>(cube);
			scene.addComponent<Renderable>(cube, std::move(cubeMesh), material);
			auto& trans = scene.addComponent<Transform>(cube);
			_app.startCoroutine([&trans](std::stop_token stop, CoroutineUpdater& updater)
			{
				return rotate(stop, updater, trans, 100.f);
			});
			co_return expected<void, std::string>{};
		}
	private:
		App& _app;
		std::shared_ptr<Material> _debugMaterial;
        bgfx::VertexLayout _vertexLayout;
	};
}

DARMOK_RUN_APP(SceneSampleAppDelegate);
