#pragma once

#include <darmok/app.hpp>
#include <darmok/task.hpp>

#include <chrono>
#include <coroutine>
#include <functional>
#include <optional>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

namespace darmok
{
    class DARMOK_EXPORT FrameCoroutine final : public IAppUpdater
    {
      public:
        using Result = expected<void, std::string>;
        using Function = std::function<Task<Result>(std::stop_token, FrameCoroutine&)>;

        FrameCoroutine(Function func, OptionalRef<ICallQueue> home = nullptr, std::stop_token parentStop = {}) noexcept;
        ~FrameCoroutine() noexcept override;

        FrameCoroutine(const FrameCoroutine&) = delete;
        FrameCoroutine& operator=(const FrameCoroutine&) = delete;

        // the parent stop callback captures this
        FrameCoroutine(FrameCoroutine&&) = delete;
        FrameCoroutine& operator=(FrameCoroutine&&) = delete;

        // awaits a number of seconds, resumes with the frame delta time
        // only valid inside the task run by this updater
        class FrameAwaiter final
        {
          public:
            FrameAwaiter(FrameCoroutine& updater, float seconds = 0.F) noexcept;
            [[nodiscard]] bool await_ready() const noexcept;
            void await_suspend(std::coroutine_handle<> handle) noexcept;
            [[nodiscard]] float await_resume() const noexcept;

          private:
            FrameCoroutine& _updater;
            float _seconds;
        };

        void stop() noexcept;

        [[nodiscard]] std::stop_token getStopToken() const noexcept;

        [[nodiscard]] FrameAwaiter nextFrame() noexcept;
        [[nodiscard]] FrameAwaiter waitForSeconds(float seconds) noexcept;

        template <typename Rep, typename Period>
        [[nodiscard]] FrameAwaiter waitFor(std::chrono::duration<Rep, Period> duration) noexcept
        {
            return waitForSeconds(std::chrono::duration_cast<std::chrono::duration<float>>(duration).count());
        }

        expected<void, std::string> update(float dt) noexcept override;

      private:
        struct Waiter final
        {
            std::coroutine_handle<> handle;
            float remaining{};
        };

        Function _func;
        OptionalRef<ICallQueue> _home;
        Task<Result> _task;
        bool _started = false;
        std::vector<Waiter> _waiters;
        ScopedStopSource _stop;
        std::optional<std::stop_callback<std::function<void()>>> _parentStop;
        float _dt = 0.F;

        void scheduleFrame(std::coroutine_handle<> handle, float seconds) noexcept;
    };
} // namespace darmok
