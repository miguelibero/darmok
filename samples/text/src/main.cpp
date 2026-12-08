
#include <darmok/app.hpp>
#include <darmok/scene.hpp>
#include <darmok/asset.hpp>
#include <darmok/window.hpp>
#include <darmok/texture.hpp>
#include <darmok/texture_atlas.hpp>
#include <darmok/text.hpp>
#include <darmok/camera.hpp>
#include <darmok/transform.hpp>
#include <darmok/render_forward.hpp>
#include <darmok/imgui.hpp>
#include <darmok/string.hpp>
#include <imgui.h>
#include <imgui_stdlib.h>
#include <utf8cpp/utf8.h>

namespace
{
	using namespace darmok;

	class SceneTextAppDelegate : public IAppDelegate, public IImguiRenderer
	{
	public:
		SceneTextAppDelegate(App& app) noexcept
			: _app{ app }
		{
		}

		expected<void, std::string> init() noexcept override
		{
			auto& imgui = *_app.tryAddComponent<ImguiAppComponent>(*this);

			auto& scene = *_app.tryAddComponent<SceneAppComponent>()->getScene();

			auto arial = _app.getAssets().getFontLoader().load("arialuni.ttf").value();
			auto noto = _app.getAssets().getFontLoader().load("../../assets/noto.ttf").value();
			auto comic = _app.getAssets().getFontLoader().load("comic.xml").value();

			auto camEntity = scene.createEntity();
			auto& camTrans = scene.addComponent<Transform>(camEntity);
			auto& cam = scene.addComponent<Camera>(camEntity);
			/*
				camTrans.setPosition({ 0.f, -1.f, -1.f })
				    .lookAt({ 0.f, 0.f, 0.f });
				cam.setViewportPerspective(glm::radians(60.f), 0.3f, 1000.f);
			*/

			cam.setOrtho();

			cam.tryAddComponent<ForwardRenderer>();
			cam.tryAddComponent<TextRenderer>();

			auto baseEntity = scene.createEntity();
			auto& baseTrans = scene.addComponent<Transform>(baseEntity)
				.setScale(glm::vec3{ 1000.f });

			auto text1Entity = scene.createEntity();
			_text1 = scene.addComponent<Text>(text1Entity, arial, _textStr);
			scene.addComponent<Transform>(text1Entity, glm::vec3{ 0.f, 0.2f, 0.f })
				.setParent(baseTrans);

			auto text2Entity = scene.createEntity();
			_text2 = scene.addComponent<Text>(text2Entity, comic, _textStr);
			scene.addComponent<Transform>(text2Entity, glm::vec3{ 0.f, 0.f, 0.f })
				.setParent(baseTrans);

			auto text3Entity = scene.createEntity();
			_text3 = scene.addComponent<Text>(text3Entity, noto, _textStr);
			_text3->setContentSize(glm::vec2{ 200.f, noto->getLineSize() });
			scene.addComponent<Transform>(text3Entity, glm::vec3{ 0.f, -0.2f, 0.f })
				.setParent(baseTrans);

			auto borderColor = Colors::denormalize(_borderColor);
			for (auto& text : { _text1, _text2, _text3 })
			{
				text->setBorderColor(borderColor);
				text->setBorderWidth(_borderWidth);
			}
			auto color = Colors::denormalize(_color);
			_text1->setColor(color);
			_text2->setColor(color);
			_text3->setColor(color);

			return {};
		}

		expected<void, std::string> imguiRender() noexcept
		{
			if (ImGui::InputText("Text", &_textStr))
			{
				_text1->setContent(_textStr);
				_text2->setContent(_textStr);
				_text3->setContent(_textStr);
			}
			bool layoutChanged = false;
			layoutChanged |= ImGui::Combo("Axis", &_axis, "Horizontal\0Vertical\0");
			layoutChanged |= ImGui::Combo("Direction", &_direction, "Positive\0Negative\0");
			layoutChanged |= ImGui::Combo("Line Direction", &_lineDirection, "Positive\0Negative\0");
			layoutChanged |= ImGui::Combo("Orientation", &_orientation, "Left\0Right\0Top\0Bottom\0Center\0");
			layoutChanged |= ImGui::SliderInt2("Content Size", &_contentSize[0], 0, 600);
			if (layoutChanged)
			{
				for (auto& text : { _text1, _text2, _text3 })
				{
					auto def = text->getDefinition();
					def.set_axis(static_cast<Text::Definition::LayoutAxis>(_axis));
					def.set_direction(static_cast<Text::Definition::LayoutDirection>(_direction));
					def.set_line_direction(static_cast<Text::Definition::LayoutDirection>(_lineDirection));
					def.set_orientation(static_cast<Text::Definition::Orientation>(_orientation));
					*def.mutable_content_size() = convert<protobuf::Uvec2>(glm::uvec2{ _contentSize[0], _contentSize[1] });
					text->setDefinition(def);
				}
			}
			if (ImGui::SliderFloat("Border Width", &_borderWidth, 0.F, 8.F))
			{
				for (auto& text : { _text1, _text2, _text3 })
				{
					text->setBorderWidth(_borderWidth);
				}
			}
			if (ImGui::ColorEdit4("Border Color", &_borderColor[0]))
			{
				auto c = Colors::denormalize(_borderColor);
				for (auto& text : { _text1, _text2, _text3 })
				{
					text->setBorderColor(c);
				}
			}
			if (ImGui::ColorPicker4("Color", &_color[0]))
			{
				auto c = Colors::denormalize(_color);
				_text1->setColor(c);
				_text2->setColor(c);
				_text3->setColor(c);
			}
			return {};
		}
	private:
		App& _app;
		OptionalRef<Text> _text1;
		OptionalRef<Text> _text2;
		OptionalRef<Text> _text3;
		std::string _textStr = "darmok engine rules!";
		glm::vec4 _color{ 1.f };
		glm::vec4 _borderColor{ 1.f, 0.f, 0.f, 1.f };
		float _borderWidth = 2.F;
		int _axis = 0;
		int _direction = 0;
		int _lineDirection = 1;
		int _orientation = 0;
		int _contentSize[2] = { 0, 0 };
	};
}

DARMOK_RUN_APP(SceneTextAppDelegate);
