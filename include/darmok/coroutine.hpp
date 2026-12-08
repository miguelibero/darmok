#pragma once

#include <darmok/app.hpp>
#include <darmok/task.hpp>

#include <chrono>
#include <coroutine>
#include <functional>
#include <stop_token>
#include <string>
#include <utility>

namespace darmok
{
	// Drives a coroutine from the app update loop: the coroutine
	// suspends on `co_await updater.nextFrame()` and is resumed with
	// the delta time every time the app updates.
	class CoroutineUpdater final : public IAppUpdater
	{
	public:
		using Result = expected<void, std::string>;
		using Function = std::function<Task<Result>(std::stop_token, CoroutineUpdater&)>;

		// the coroutine goes back to the home queue after each co_await, it should be
		// the main queue: the one drained by the thread that updates the app
		CoroutineUpdater(Function func, OptionalRef<ICallQueue> home = nullptr) noexcept
			: _func{ std::move(func) }
			, _home{ home }
		{
		}

		class FrameAwaiter final
		{
		public:
			FrameAwaiter(CoroutineUpdater& updater, float seconds = 0.f) noexcept
				: _updater{ updater }
				, _seconds{ seconds }
			{
			}
			bool await_ready() const noexcept
			{
				return false;
			}
			void await_suspend(std::coroutine_handle<> handle) noexcept
			{
				_updater._waiting = handle;
				_updater._remaining = _seconds;
			}
			float await_resume() const noexcept
			{
				return _updater._dt;
			}
		private:
			CoroutineUpdater& _updater;
			float _seconds;
		};

		// cancels the coroutine: on the next update it is destroyed without being resumed
		// (without error)
		void stop() noexcept
		{
			_stop.requestStop();
		}

		[[nodiscard]] std::stop_token getStopToken() const noexcept
		{
			return _stop.getToken();
		}

		// resumes with the delta time of the next update
		[[nodiscard]] FrameAwaiter nextFrame() noexcept
		{
			return FrameAwaiter{ *this };
		}

		// waits until the given time has passed, measured by the update delta times
		template<typename Rep, typename Period>
		[[nodiscard]] FrameAwaiter waitFor(std::chrono::duration<Rep, Period> duration) noexcept
		{
			auto seconds = std::chrono::duration_cast<std::chrono::duration<float>>(duration).count();
			return FrameAwaiter{ *this, seconds };
		}

		expected<void, std::string> update(float dt) noexcept override
		{
			_dt = dt;
			try
			{
				if (_stop.stopRequested())
				{
					_started = true;
					_task = {}; // cancelled: destroys the suspended coroutine without resuming it
					return {};
				}
				if (!_started)
				{
					_started = true;
					auto token = _stop.getToken();
					_task = _func(token, *this);
					if (_home)
					{
						_task.setHomeQueue(*_home);
					}
					_waiting = _task.getHandle();
				}
				if (!_task.valid() || _task.done())
				{
					return {}; // empty or finished
				}
				if (_waiting && _remaining > 0.f)
				{
					_remaining -= dt;
					if (_remaining > 0.f)
					{
						return {}; // still waiting
					}
				}
				// the coroutine may be suspended on something else than nextFrame
				// (e.g. a loader), then it resumes itself and we just check if it is done
				if (auto waiting = std::exchange(_waiting, {}))
				{
					waiting.resume();
				}
				if (_task.stopped())
				{
					_task = {}; // cancelled from inside
					return {};
				}
				if (_task.done())
				{
					// error result or rethrows coroutine exceptions
					return _task.getHandle().promise().takeValue();
				}
			}
			catch (const std::exception& ex)
			{
				return unexpected{ std::string{ ex.what() } };
			}
			return {};
		}

		~CoroutineUpdater() noexcept
		{
			_task = {}; // destroys the suspended coroutine frames
		}

	private:
		Function _func;
		OptionalRef<ICallQueue> _home;
		Task<Result> _task;
		bool _started = false;
		std::coroutine_handle<> _waiting;
		ScopedStopTokenSource _stop; // stops the coroutine when the updater is destroyed
		float _dt = 0.f;
		float _remaining = 0.f; // time left for waitFor
	};


}
