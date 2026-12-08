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

namespace darmok
{
	class DARMOK_EXPORT CoroutineUpdater final : public IAppUpdater
	{
	public:
		using Result = expected<void, std::string>;
		using Function = std::function<Task<Result>(std::stop_token, CoroutineUpdater&)>;

		CoroutineUpdater(Function func, OptionalRef<ICallQueue> home = nullptr, std::stop_token parentStop = {}) noexcept;
		~CoroutineUpdater() noexcept;

		class FrameAwaiter final
		{
		public:
			FrameAwaiter(CoroutineUpdater& updater, float seconds = 0.f) noexcept;
			bool await_ready() const noexcept;
			void await_suspend(std::coroutine_handle<> handle) noexcept;
			float await_resume() const noexcept;
		private:
			CoroutineUpdater& _updater;
			float _seconds;
		};

		void stop() noexcept;

		[[nodiscard]] std::stop_token getStopToken() const noexcept;

		[[nodiscard]] FrameAwaiter nextFrame() noexcept;

		template<typename Rep, typename Period>
		[[nodiscard]] FrameAwaiter waitFor(std::chrono::duration<Rep, Period> duration) noexcept
		{
			auto seconds = std::chrono::duration_cast<std::chrono::duration<float>>(duration).count();
			return FrameAwaiter{ *this, seconds };
		}

		expected<void, std::string> update(float dt) noexcept override;

	private:
		Function _func;
		OptionalRef<ICallQueue> _home;
		Task<Result> _task;
		bool _started = false;
		std::coroutine_handle<> _waiting;
		ScopedStopSource _stop;
		std::optional<std::stop_callback<std::function<void()>>> _parentStop;
		float _dt = 0.f;
		float _remaining = 0.f; 
	};


}
