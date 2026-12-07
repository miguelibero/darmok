#pragma once

#include <darmok/app.hpp>
#include <darmok/task.hpp>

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
		using Function = std::function<Task<>(CoroutineUpdater&)>;

		CoroutineUpdater(Function func) noexcept
			: _func{ std::move(func) }
		{
		}

		class FrameAwaiter final
		{
		public:
			FrameAwaiter(CoroutineUpdater& updater) noexcept
				: _updater{ updater }
			{
			}
			bool await_ready() const noexcept
			{
				return false;
			}
			void await_suspend(std::coroutine_handle<> handle) noexcept
			{
				_updater._waiting = handle;
			}
			float await_resume() const noexcept
			{
				return _updater._dt;
			}
		private:
			CoroutineUpdater& _updater;
		};

		// cancels the coroutine, it stops at its next co_await
		void requestStop() noexcept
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

		expected<void, std::string> update(float dt) noexcept override
		{
			_dt = dt;
			try
			{
				if (!_task)
				{
					_task = _func(*this).withStopToken(_stop.getToken());
					_waiting = _task.getHandle();
				}
				if (_task.done())
				{
					return {};
				}
				std::exchange(_waiting, {}).resume();
				if (_task.done())
				{
					_task.getHandle().promise().takeValue(); // rethrows coroutine errors
				}
			}
			catch (const TaskCancelled&)
			{
				return {};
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
		Task<> _task;
		std::coroutine_handle<> _waiting;
		ScopedStopTokenSource _stop; // stops the coroutine when the updater is destroyed
		float _dt = 0.f;
	};
}
