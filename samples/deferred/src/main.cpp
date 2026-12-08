

#include <darmok/app.hpp>
#include <darmok/scene.hpp>
#include <darmok/mesh.hpp>
#include <darmok/transform.hpp>
#include <darmok/light.hpp>
#include <darmok/camera.hpp>
#include <darmok/program.hpp>
#include <darmok/freelook.hpp>
#include <darmok/render_deferred.hpp>
#include <darmok/render_forward.hpp>
#include <darmok/render_chain.hpp>
#include <darmok/texture.hpp>
#include <darmok/shadow.hpp>
#include <darmok/material.hpp>
#include <darmok/culling.hpp>
#include <darmok/shape.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/environment.hpp>
#include <darmok/coroutine.hpp>
#include <darmok/task.hpp>

namespace
{
	using namespace darmok;

	Task<expected<void, std::string>> rotate(std::stop_token, CoroutineUpdater& updater, Transform& trans, float speed)
	{
		while (true)
		{
			auto dt = co_await updater.nextFrame();
			auto r = trans.getRotation();
			r = glm::quat{ glm::radians(glm::vec3{ dt * speed, 0, 0 }) } *r;
			trans.setRotation(r);
		}
        co_return expected<void, std::string>{};
	}

	class DeferredSampleAppDelegate final : public IAppDelegate
	{
	public:
		DeferredSampleAppDelegate(App& app) noexcept
			: _app{ app }
			, _mouseVel{ 0 }
		{
		}

		expected<void, std::string> init() noexcept override
		{
			_app.setResetFlag(BGFX_RESET_MAXANISOTROPY);
			_app.setDebugFlag(BGFX_DEBUG_TEXT);
			_mouseVel = glm::vec2{ 0 };

			// the assets are loaded in the background, the scene is set up when they are ready
			_app.startCoroutine([this](std::stop_token stop, CoroutineUpdater&)
			{
				return load(stop);
			});
			return {};
		}

		struct Assets final
		{
			std::shared_ptr<Texture> envIrradiance;
			std::shared_ptr<Texture> envPrefiltered;
			std::shared_ptr<Texture> envSkybox;
			std::shared_ptr<Scene::Definition> sceneDef;
		};

		Task<expected<std::shared_ptr<Texture>, std::string>> loadTexture(std::stop_token stop, std::string path) noexcept
		{
			auto result = co_await _app.getAssets().getTextureLoader().loadAsync(stop, path);
			if (!result)
			{
				co_return unexpected<std::string>{ "loading texture " + path + ": " + result.error() };
			}
			co_return std::move(result).value();
		}

		Task<expected<void, std::string>> load(std::stop_token stop) noexcept
		{
			// everything is loaded at the same time
			auto& assetCtx = _app.getAssets();
			auto [irradiance, prefiltered, skybox, sceneDef] = co_await whenAll(stop,
				loadTexture(stop, "env_irradiance.bin"),
				loadTexture(stop, "env_prefiltered.bin"),
				loadTexture(stop, "skybox.bin"),
				assetCtx.getSceneDefinitionLoader().loadAsync(stop, "Sponza.dpj"));
			if (!irradiance)
			{
				co_return unexpected<std::string>{ std::move(irradiance).error() };
			}
			if (!prefiltered)
			{
				co_return unexpected<std::string>{ std::move(prefiltered).error() };
			}
			if (!skybox)
			{
				co_return unexpected<std::string>{ std::move(skybox).error() };
			}
			if (!sceneDef)
			{
				co_return unexpected<std::string>{ "loading sponza definition: " + sceneDef.error() };
			}
			Assets assets;
			assets.envIrradiance = std::move(irradiance).value();
			assets.envPrefiltered = std::move(prefiltered).value();
			assets.envSkybox = std::move(skybox).value();
			assets.sceneDef = std::move(sceneDef).value();

			auto sceneResult = setup(assets);
			if (!sceneResult)
			{
				co_return unexpected<std::string>{ std::move(sceneResult).error() };
			}
			auto scene = std::move(sceneResult).value();

			// the scene is loaded in several frames, so the app stays responsive
			SceneLoader loader;
			loader.setWorkCallQueue(_app.getMainCallQueue());
			auto loadResult = co_await loader.loadAsync(stop, *assets.sceneDef, *scene);
			if (!loadResult)
			{
				co_return unexpected<std::string>{ "loading sponza into scene: " + loadResult.error() };
			}
			co_return expected<void, std::string>{};
		}

		expected<std::shared_ptr<Scene>, std::string> setup(const Assets& assets) noexcept
		{
            OptionalRef<SceneAppComponent> sceneComp;
            DARMOK_TRY_VALUE_PREFIX(sceneComp, _app.addComponent<SceneAppComponent>(), "adding scene component");
            auto scene = sceneComp->getScene();

            auto matConfig = MaterialRenderConfig::createDefault(true);

            matConfig.defaultTextures[Material::TextureDefinition::EnvironmentIrradiance] = assets.envIrradiance;
            matConfig.defaultTextures[Material::TextureDefinition::EnvironmentPrefiltered] = assets.envPrefiltered;

            DARMOK_TRY_PREFIX(_app.addComponent<MaterialAppComponent>(std::move(matConfig)), "adding material component");

            auto camEntity = scene->createEntity();

            auto& cam = scene->addComponent<Camera>(camEntity);
            cam.setPerspective(glm::radians(60.f), 0.3, 40);

            scene->addComponent<Transform>(camEntity)
                .setPosition(glm::vec3{0, 1, 0})
                .lookAt(glm::vec3{-7, 2, 0});

            auto shadowDef = ShadowRenderer::createDefinition();
            shadowDef.set_map_size(4096);

            // cam.tryAddComponent<ForwardRenderer>();
            auto renderer = cam.tryAddComponent<DeferredRenderer>();
		    // auto occlusionDef = OcclusionCuller::createDefinition();
		    // occlusionDef.set_occluder_scale(0.2f);
            // cam.tryAddComponent<OcclusionCuller>(occlusionDef);
            cam.tryAddComponent<FrustumCuller>();
            cam.tryAddComponent<LightingRenderComponent>();
            cam.tryAddComponent<ShadowRenderer>(shadowDef);

            auto vertexLayout = renderer->getVertexLayout();


            OptionalRef<FreelookController> freelookRef;

            DARMOK_TRY_VALUE_PREFIX(freelookRef, scene->addSceneComponent<FreelookController>(cam), "adding debug freelook component");
            DARMOK_TRY_PREFIX(freelookRef->setEnabled(true), "enable freelook");

            DARMOK_TRY_PREFIX(cam.addComponent<SkyboxRenderer>(assets.envSkybox), "adding skybox component");

            std::shared_ptr<Program> prog;
            DARMOK_TRY_VALUE_PREFIX(prog, StandardProgramLoader::load(Program::Standard::Tonemap), "loading tonemap program");
            DARMOK_TRY_PREFIX(scene->getRenderChain().addStep<ScreenSpaceRenderPass>(prog, "Tonemap"), "adding tonemap step");

            auto lightEntity = scene->createEntity();
            scene->addComponent<AmbientLight>(lightEntity, 0.2);

            auto dirLightEntity = scene->createEntity();
            auto& dirLightTrans = scene->addComponent<Transform>(dirLightEntity, glm::vec3{-7.5, 3.5, 0});
            dirLightTrans.lookAt(glm::vec3{-7.5, 0, 0.2});
            auto& dirLight = scene->addComponent<DirectionalLight>(dirLightEntity, 0.5);
            dirLight.setShadowType(LightDefinition::SoftShadow);
            _app.startCoroutine([&dirLightTrans](std::stop_token stop, CoroutineUpdater& updater)
            {
                return rotate(stop, updater, dirLightTrans, 20.f);
            });

            auto arrowMesh = std::make_shared<Mesh>(MeshData{Line{glm::vec3{0}, glm::vec3{0, 0, 1}}, Mesh::Definition::Arrow}.createMesh(vertexLayout).value());
            auto debugMat = std::make_shared<Material>(Colors::magenta(), Material::Definition::Unlit);
            scene->addComponent<Renderable>(dirLightEntity, arrowMesh, debugMat);

            auto sphereMesh = std::make_shared<Mesh>(MeshData{Sphere{0.05}}.createMesh(vertexLayout).value());

			for (auto& lightConfig : _pointLights)
			{
				auto entity = scene->createEntity();
				auto& light = scene->addComponent<PointLight>(entity, lightConfig.intensity, lightConfig.color, lightConfig.radius);
				light.setShadowType(LightDefinition::HardShadow);
				scene->addComponent<Transform>(entity, lightConfig.position);
                scene->addComponent<Renderable>(entity, sphereMesh, debugMat);
			}

			return scene;
		}

	protected:

		expected<void, std::string> render() const noexcept override
		{
			bgfx::dbgTextPrintf(1, 1, 0x01f, "mouse velocity %f %f", _mouseVel.x, _mouseVel.y);
			return {};
		}

		expected<void, std::string> update(float deltaTime) noexcept override
		{
			auto& mouse = _app.getInput().getMouse();
			auto vel = mouse.getVelocity() * 0.0004F;
			_mouseVel = glm::max(_mouseVel, glm::abs(vel));
			return {};
		}

	private:
		App& _app;
		glm::vec2 _mouseVel;
        bgfx::VertexLayout _vertexLayout;

		struct PointLightConfig final
		{
			glm::vec3 position;
			float intensity = 1.F;
			float radius = 100.F;
			Color3 color = Colors::white3();
		};

		static const std::vector<PointLightConfig> _pointLights;
	};

	const std::vector<DeferredSampleAppDelegate::PointLightConfig> DeferredSampleAppDelegate::_pointLights = {
        {{-6.0f, 1.0f, 0.0f}, 10.f, 100.f, Colors::red3()},
        {{-3.0f, 1.0f, 0.0f}, 10.f, 100.f, Colors::green3()},
        {{0.0f, 1.0f, 5.0f}, 10.f, 100.f, Colors::blue3()},
	};
}

DARMOK_RUN_APP(DeferredSampleAppDelegate);
