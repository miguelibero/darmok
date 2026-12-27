#include <darmok-editor/components/skeleton.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/app.hpp>
#include <darmok/assimp.hpp>
#include <darmok/skeleton_assimp.hpp>
#include <darmok/stream.hpp>

#include <assimp/scene.h>
#include <assimp/mesh.h>
#include <format>

namespace darmok::editor
{
    expected<void, std::string> SkeletonEditorAppComponent::renderMainMenu(MainMenuSection section) noexcept
    {
        if (!_app)
        {
            return unexpected{ "not initialized" };
        }
        if (section == MainMenuSection::AddAsset)
        {
            if (ImGui::BeginMenu("Animation"))
            {
                DARMOK_TRY(_app->drawAssetComponentMenu("Armature", Armature::createDefinition()));
                DARMOK_TRY(_app->drawAssetComponentMenu("Animator", SkeletalAnimator::createDefinition()));
                ImGui::EndMenu();
            }
        }
        else if (section == MainMenuSection::AddEntityComponent)
        {
            if (ImGui::BeginMenu("Skeletal Animation"))
            {
                DARMOK_TRY(_app->drawEntityComponentMenu("Skinnable", Skinnable::createDefinition()));
                DARMOK_TRY(_app->drawEntityComponentMenu("Animator", SkeletalAnimator::createDefinition()));
                ImGui::EndMenu();
            }
        }
        else if (section == MainMenuSection::AddSceneComponent)
        {
            DARMOK_TRY(_app->drawSceneComponentMenu("Skeletal Animation", SkeletalAnimationSceneComponent::createDefinition()));
        }
        else if (section == MainMenuSection::AddCameraComponent)
        {
            DARMOK_TRY(_app->drawCameraComponentMenu("Skeletal Animation", SkeletalAnimationRenderComponent::createDefinition()));
        }
        return {};
    }

    expected<void, std::string> SkeletonEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;
        auto& inspector = app.getInspectorView();
        DARMOK_TRY(inspector.addEditor<ArmatureInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<SkinnableInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<SkeletalAnimatorInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<SkeletalAnimationSceneComponentInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<SkeletalAnimationRenderComponentInspectorEditor>());

        app.getProject().getAssetReferenceUpdater()
            .addFieldDelegate<protobuf::Skinnable, protobuf::Armature>(EditorSceneElementType::EntityComponent, "armature_path");

        app.getProject().getAssetUpdater()
            .addDelegate<Armature>()
            .addDelegate<SkeletalAnimator>();

        app.getProject().getEntityComponentUpdater()
            .addDelegate<Skinnable>()
            .addDelegate<SkeletalAnimator>();

        app.getProject().getSceneComponentUpdater().addDelegate<SkeletalAnimationSceneComponent>();
        app.getProject().getCameraComponentUpdater().addDelegate<SkeletalAnimationRenderComponent>();

        return {};
    }

    expected<void, std::string> SkeletonEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }

    std::string ArmatureInspectorEditor::getTitle() const noexcept
    {
        return "Armature";
    }

    ArmatureInspectorEditor::RenderResult ArmatureInspectorEditor::renderType(Armature::Definition& armature) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("Name", "name", armature))
        {
            changed = true;
        }

        auto meshResult = _meshInput.draw(getApp());
        if (!meshResult)
        {
            return unexpected{ std::move(meshResult).error() };
        }
        if (meshResult.value() && _meshInput.mesh)
        {
            AssimpArmatureDefinitionConverter converter{ *_meshInput.mesh, armature };
            auto convertResult = converter();
            if (!convertResult)
            {
                return unexpected{ std::move(convertResult).error() };
            }
            changed = true;
        }

        if (armature.joints_size() > 0)
        {
            auto desc = StringUtils::format("{} joints", armature.joints_size());
            ImGui::Text("%s", desc.c_str());
        }

        return changed;
    }

    std::string SkinnableInspectorEditor::getTitle() const noexcept
    {
        return "Skinnable";
    }

    SkinnableInspectorEditor::RenderResult SkinnableInspectorEditor::renderType(Skinnable::Definition& skinnable) noexcept
    {
        auto changed = false;

        auto armatureDragType = getApp().getAssetDragType<Armature::Definition>().value_or("");

        auto result = ImguiUtils::drawProtobufAssetReferenceInput("Armature", "armature_path", skinnable, armatureDragType.c_str());
        if (result == ReferenceInputAction::Changed)
        {
            changed = true;
        }

        return changed;
    }

    namespace SkeletalAnimatorEditorUtils
    {
        using SkeletalAnimatorDef = SkeletalAnimator::Definition;

        template<typename T, typename F>
        bool drawItemList(const char* label, google::protobuf::RepeatedPtrField<T>& items, F&& drawItem) noexcept
        {
            auto changed = false;
            ImGui::PushID(label);
            int removeIdx = -1;
            for (int i = 0; i < items.size(); ++i)
            {
                ImGui::PushID(i);
                auto& item = *items.Mutable(i);
                std::string name;
                if constexpr (requires { item.name(); })
                {
                    name = item.name();
                }
                if (name.empty())
                {
                    name = StringUtils::format("{} {}", label, i);
                }
                auto open = ImGui::TreeNodeEx(name.c_str(), ImGuiTreeNodeFlags_DefaultOpen);
                ImGui::SameLine();
                if (ImGui::SmallButton("Remove"))
                {
                    removeIdx = i;
                }
                if (open)
                {
                    if (drawItem(item))
                    {
                        changed = true;
                    }
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            if (removeIdx >= 0)
            {
                items.DeleteSubrange(removeIdx, 1);
                changed = true;
            }
            if (ImGui::SmallButton("Add"))
            {
                items.Add();
                changed = true;
            }
            ImGui::PopID();
            return changed;
        }

        bool drawTween(const char* label, protobuf::SkeletalAnimatorTween& tween) noexcept
        {
            auto changed = false;
            ImGui::PushID(label);
            if (ImguiUtils::drawProtobufEnumInput("Easing", "easing", tween))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Duration", "duration", tween))
            {
                changed = true;
            }
            ImGui::PopID();
            return changed;
        }

        bool drawAnimation(protobuf::SkeletalAnimatorAnimation& anim) noexcept
        {
            auto changed = false;
            if (ImguiUtils::drawProtobufInput("Name", "name", anim))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Blend Position", "blend_position", anim))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Speed", "speed", anim))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Loop", "loop", anim))
            {
                changed = true;
            }
            return changed;
        }

        bool drawState(protobuf::SkeletalAnimatorState& state) noexcept
        {
            auto changed = false;
            if (ImguiUtils::drawProtobufInput("Name", "name", state))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufEnumInput("Blend", "blend", state))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Threshold", "threshold", state))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Speed", "speed", state))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Next State", "next_state", state))
            {
                changed = true;
            }
            if (drawTween("Tween", *state.mutable_tween()))
            {
                changed = true;
            }
            if (ImguiUtils::beginFrame("Animations"))
            {
                if (drawItemList("Animation", *state.mutable_animations(), drawAnimation))
                {
                    changed = true;
                }
            }
            ImguiUtils::endFrame();
            return changed;
        }

        bool drawTransition(protobuf::SkeletalAnimatorTransition& trans) noexcept
        {
            auto changed = false;
            if (ImguiUtils::drawProtobufInput("Source State", "src_state", trans))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Destination State", "dst_state", trans))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Offset", "offset", trans))
            {
                changed = true;
            }
            if (drawTween("Tween", *trans.mutable_tween()))
            {
                changed = true;
            }
            return changed;
        }

        expected<bool, std::string> drawSkeletalAnimator(EditorApp& app, SkeletalAnimatorDef& animator) noexcept
        {
            auto changed = false;
            std::filesystem::path path;
            FileDialogOptions dialogOptions;
            dialogOptions.filters = { "*.json" };
            if (app.drawFileInput("Load File", path, dialogOptions))
            {
                auto jsonResult = StreamUtils::parseJson(path);
                if (!jsonResult)
                {
                    return unexpected{ "error parsing json: " + jsonResult.error() };
                }
                SkeletalAnimatorDefinitionWrapper wrapper{ animator };
                auto result = wrapper.read(*jsonResult);
                if (!result)
                {
                    return unexpected{ result.error() };
                }
                changed = true;
            }
            auto armatureDragType = app.getAssetDragType<Armature::Definition>().value_or("");
            auto refResult = ImguiUtils::drawProtobufAssetReferenceInput("Skeleton", "skeleton_path", animator, armatureDragType.c_str());
            if (refResult == ReferenceInputAction::Changed)
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Animation Name Pattern", "animation_pattern", animator))
            {
                changed = true;
            }
            if (ImguiUtils::beginFrame("States"))
            {
                if (drawItemList("State", *animator.mutable_states(), drawState))
                {
                    changed = true;
                }
            }
            ImguiUtils::endFrame();
            if (ImguiUtils::beginFrame("Transitions"))
            {
                if (drawItemList("Transition", *animator.mutable_transitions(), drawTransition))
                {
                    changed = true;
                }
            }
            ImguiUtils::endFrame();
            return changed;
        }
    }

    std::string SkeletalAnimatorInspectorEditor::getTitle() const noexcept
    {
        return "Skeletal Animator";
    }

    SkeletalAnimatorInspectorEditor::RenderResult SkeletalAnimatorInspectorEditor::renderType(SkeletalAnimator::Definition& animator) noexcept
    {
        return SkeletalAnimatorEditorUtils::drawSkeletalAnimator(getApp(), animator);
    }

    std::string SkeletalAnimationSceneComponentInspectorEditor::getTitle() const noexcept
    {
        return "Skeletal Animation";
    }

    SkeletalAnimationSceneComponentInspectorEditor::RenderResult SkeletalAnimationSceneComponentInspectorEditor::renderType(SkeletalAnimationSceneComponent::Definition& def) noexcept
    {
        auto changed = false;
        return false;
    }


    std::string SkeletalAnimationRenderComponentInspectorEditor::getTitle() const noexcept
    {
        return "Skeletal Animation";
    }

    SkeletalAnimationRenderComponentInspectorEditor::RenderResult SkeletalAnimationRenderComponentInspectorEditor::renderType(SkeletalAnimationRenderComponent::Definition& def) noexcept
    {
        auto changed = false;
        return false;
    }
}
