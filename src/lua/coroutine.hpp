#pragma once

#include "lua/lua.hpp"

#include <darmok/app.hpp>
#include <darmok/coroutine.hpp>
#include <darmok/easing.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/skeleton.hpp>
#include <darmok/task.hpp>

#include <chrono>
#include <filesystem>
#include <future>
#include <memory>
#include <stop_token>
#include <vector>

#include <bx/bx.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace darmok
{
    class BX_NO_VTABLE ILuaYieldInstruction
    {
      public:
        virtual ~ILuaYieldInstruction() = default;
        virtual void update(float deltaTime) {};
        [[nodiscard]] virtual bool finished() const = 0;
        // values given back to lua when the coroutine resumes, so yield() can return them
        virtual std::vector<sol::object> resumeValues(sol::state_view /*lua*/)
        {
            return {};
        }
    };

    // waits for an async task started with spawn, the lua coroutine gets (resource) or (nil, error)
    // dropping the instruction before it finishes cancels the task
    template <typename Result>
    class LuaTaskYield final : public ILuaYieldInstruction
    {
      public:
        LuaTaskYield(std::stop_source stop, std::future<TaskOutcome<Result>> future) noexcept
            : _stop{std::move(stop)}, _future{std::move(future)}
        {
        }

        ~LuaTaskYield() noexcept override
        {
            if(_future.valid())
            {
                _stop.request_stop();
            }
        }

        [[nodiscard]] bool finished() const noexcept override
        {
            return !_future.valid() || _future.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
        }

        std::vector<sol::object> resumeValues(sol::state_view lua) override
        {
            auto const error = [&lua](const std::string& msg) -> std::vector<sol::object>
            {
                return {sol::make_object(lua, sol::lua_nil), sol::make_object(lua, msg)};
            };
            if(!_future.valid())
            {
                return error("already consumed");
            }
            try
            {
                auto outcome = _future.get();
                if(!outcome)
                {
                    return error("task stopped");
                }
                auto& result = outcome.value();
                if(!result)
                {
                    return error(result.error());
                }
                return {sol::make_object(lua, result.value())};
            }
            catch(const std::exception& ex)
            {
                return error(ex.what());
            }
        }

      private:
        std::stop_source _stop;
        std::future<TaskOutcome<Result>> _future;
    };

    template <typename Loader>
    std::shared_ptr<ILuaYieldInstruction> makeLuaLoadYield(Loader& loader, std::filesystem::path path) noexcept
    {
        using Result = typename Loader::Result;
        std::stop_source stop;
        auto future = spawn(loader.loadAsync(stop.get_token(), std::move(path)));
        return std::make_shared<LuaTaskYield<Result>>(std::move(stop), std::move(future));
    }

    class LuaCombinedYieldInstruction final : public ILuaYieldInstruction
    {
      public:
        LuaCombinedYieldInstruction(const std::vector<std::shared_ptr<ILuaYieldInstruction>>& instructions) noexcept;
        void update(float deltaTime) override;
        [[nodiscard]] bool finished() const noexcept override;

      private:
        std::vector<std::shared_ptr<ILuaYieldInstruction>> _instructions;
    };

    class LuaWaitForSeconds final : public ILuaYieldInstruction
    {
      public:
        LuaWaitForSeconds(float secs) noexcept;
        void update(float deltaTime) noexcept override;
        [[nodiscard]] bool finished() const noexcept override;

        static void bind(sol::state_view& lua) noexcept;

      private:
        float _secs;
    };

    class Transform;

    class LuaMoveTowards final : public ILuaYieldInstruction
    {
      public:
        LuaMoveTowards(Transform& trans, const glm::vec3& position, float speed = 1.F) noexcept;
        void update(float deltaTime) noexcept override;
        [[nodiscard]] bool finished() const noexcept override;

        static void bind(sol::state_view& lua) noexcept;

      private:
        std::reference_wrapper<Transform> _trans;
        glm::vec3 _position;
        float _speed;
    };

    class LuaRotateTowards final : public ILuaYieldInstruction
    {
      public:
        LuaRotateTowards(Transform& trans, const glm::quat& rotation, float speed = 1.F) noexcept;
        void update(float deltaTime) noexcept override;
        [[nodiscard]] bool finished() const noexcept override;

        static void bind(sol::state_view& lua) noexcept;

      private:
        std::reference_wrapper<Transform> _trans;
        glm::quat _rotation;
        float _speed;
    };

    class LuaEasePosition final : public ILuaYieldInstruction
    {
      public:
        LuaEasePosition(Transform& trans, const glm::vec3& position, float duration = 1.F, EasingType easing = EasingDefinition::Linear) noexcept;
        void update(float deltaTime) noexcept override;
        [[nodiscard]] bool finished() const noexcept override;

        static void bind(sol::state_view& lua) noexcept;

      private:
        std::reference_wrapper<Transform> _trans;
        glm::vec3 _startPosition;
        glm::vec3 _endPosition;
        float _duration;
        float _normalizedTime{0.F};
        EasingType _easing;
    };

    class LuaEaseRotation final : public ILuaYieldInstruction
    {
      public:
        LuaEaseRotation(Transform& trans, const glm::quat& rotation, float duration = 1.F, EasingType easing = EasingDefinition::Linear) noexcept;
        LuaEaseRotation(Transform& trans, float angle, const glm::vec3& axis, float duration = 1.F, EasingType easing = EasingDefinition::Linear) noexcept;

        void update(float deltaTime) noexcept override;
        [[nodiscard]] bool finished() const noexcept override;

        static void bind(sol::state_view& lua) noexcept;

      private:
        std::reference_wrapper<Transform> _trans;
        glm::quat _startRotation;

        glm::quat _endRotation;
        float _angle;
        glm::vec3 _axis;

        float _duration;
        float _normalizedTime;
        EasingType _easing;
    };

    class LuaEaseScale final : public ILuaYieldInstruction
    {
      public:
        LuaEaseScale(Transform& trans, const glm::vec3& scale, float duration = 1.F, EasingType easing = EasingDefinition::Linear) noexcept;
        void update(float deltaTime) noexcept override;
        [[nodiscard]] bool finished() const noexcept override;

        static void bind(sol::state_view& lua) noexcept;

      private:
        std::reference_wrapper<Transform> _trans;
        glm::vec3 _startScale;
        glm::vec3 _endScale;
        float _duration;
        float _normalizedTime{0.F};
        EasingType _easing;
    };

    class SkeletalAnimator;

    class LuaPlayAnimation final : public ILuaYieldInstruction, ITypeSkeletalAnimatorListener<LuaPlayAnimation>
    {
      public:
        LuaPlayAnimation(SkeletalAnimator& animator, const std::string& name) noexcept;
        ~LuaPlayAnimation() noexcept override;
        [[nodiscard]] bool finished() const noexcept override;

        static void bind(sol::state_view& lua) noexcept;

      private:
        OptionalRef<SkeletalAnimator> _animator;
        std::string _name;
        bool _finished{false};
        void onAnimatorDestroyed(SkeletalAnimator& animator) noexcept override;
        void onAnimatorStateFinished(SkeletalAnimator& animator, std::string_view state) noexcept override;
    };

    // https://github.com/ThePhD/sol2/issues/1061
    struct LuaBundledCoroutine final
    {
        sol::coroutine coroutine;
        sol::thread thread;

        LuaBundledCoroutine(const sol::main_function& func) noexcept;
    };

    // shared between the runner, the running task and the LuaCoroutine handles
    // only accessed from the main thread
    struct LuaCoroutineState final
    {
        std::shared_ptr<LuaBundledCoroutine> bundle;
        FrameCoroutine* updater = nullptr;
        bool finished = false;
    };

    class LuaCoroutine final : public ILuaYieldInstruction
    {
      public:
        LuaCoroutine(std::shared_ptr<LuaCoroutineState> state) noexcept;
        [[nodiscard]] bool finished() const noexcept override;
        [[nodiscard]] const std::shared_ptr<LuaCoroutineState>& getState() const noexcept;

      private:
        std::shared_ptr<LuaCoroutineState> _state;
    };

    // every lua coroutine is a c++ Task driven by a FrameCoroutine,
    // what the lua coroutine yields decides what the task awaits
    class LuaCoroutineRunner final : public ITypeAppComponent<LuaCoroutineRunner>
    {
      public:
        expected<void, std::string> init(App& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> update(float deltaTime) noexcept override;

        LuaCoroutine startCoroutine(const sol::function& func) noexcept;
        bool stopCoroutine(const LuaCoroutine& coroutine) noexcept;

        static void bind(sol::state_view& lua) noexcept;

      private:
        using Result = FrameCoroutine::Result;

        OptionalRef<App> _app;
        std::vector<std::shared_ptr<LuaCoroutineState>> _running;

        static Task<Result> run(std::stop_token stop, FrameCoroutine& updater, std::shared_ptr<LuaCoroutineState> state) noexcept;
        void removeUpdater(LuaCoroutineState& state) noexcept;
        static std::shared_ptr<ILuaYieldInstruction> readYieldInstruction(const sol::object& obj) noexcept;
    };
} // namespace darmok
