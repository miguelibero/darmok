#include <darmok/coroutine.hpp>

namespace darmok
{
	CoroutineUpdater::CoroutineUpdater(Function func, OptionalRef<ICallQueue> home, std::stop_token parentStop) noexcept
		: _func{ std::move(func) }
		, _home{ home }
	{
		if (parentStop.stop_possible())
		{
			_parentStop.emplace(std::move(parentStop), [this]() { _stop.requestStop(); });
		}
	}

	CoroutineUpdater::~CoroutineUpdater() noexcept
	{
		_waiters.clear();
		_task = {};
	}

	void CoroutineUpdater::stop() noexcept
	{
		_stop.requestStop();
	}

	std::stop_token CoroutineUpdater::getStopToken() const noexcept
	{
		return _stop.getToken();
	}

	CoroutineUpdater::FrameAwaiter::FrameAwaiter(CoroutineUpdater& updater, float seconds) noexcept
		: _updater{ updater }
		, _seconds{ seconds }
	{
	}

	bool CoroutineUpdater::FrameAwaiter::await_ready() const noexcept
	{
		return false;
	}

	void CoroutineUpdater::FrameAwaiter::await_suspend(std::coroutine_handle<> handle) noexcept
	{
		_updater.scheduleFrame(handle, _seconds);
	}

	float CoroutineUpdater::FrameAwaiter::await_resume() const noexcept
	{
		return _updater._dt;
	}

	CoroutineUpdater::FrameAwaiter CoroutineUpdater::nextFrame() noexcept
	{
		return FrameAwaiter{ *this };
	}

	CoroutineUpdater::FrameAwaiter CoroutineUpdater::waitForSeconds(float seconds) noexcept
	{
		return FrameAwaiter{ *this, seconds };
	}

	void CoroutineUpdater::scheduleFrame(std::coroutine_handle<> handle, float seconds) noexcept
	{
		_waiters.push_back(Waiter{ handle, seconds });
	}

	expected<void, std::string> CoroutineUpdater::update(float dt) noexcept
	{
		_dt = dt;
		try
		{
			if (_stop.stopRequested())
			{
				_started = true;
				_waiters.clear();
				_task = {};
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
				scheduleFrame(_task.getHandle(), 0.f);
			}
			if (!_task.valid() || _task.done())
			{
				return {};
			}
			// the waiters scheduled while resuming wait for the next frame
			std::vector<std::coroutine_handle<>> ready;
			std::erase_if(_waiters, [&ready, dt](Waiter& waiter)
			{
				if (waiter.remaining > 0.f)
				{
					waiter.remaining -= dt;
				}
				if (waiter.remaining > 0.f)
				{
					return false;
				}
				ready.push_back(waiter.handle);
				return true;
			});
			for (auto handle : ready)
			{
				handle.resume();
				// a stopped or finished task destroys the frames of the rest of the waiters
				if (_task.stopped() || _task.done())
				{
					break;
				}
			}
			if (_task.stopped())
			{
				_waiters.clear();
				_task = {};
				return {};
			}
			if (_task.done())
			{
				return _task.getHandle().promise().takeValue();
			}
		}
		catch (const std::exception& ex)
		{
			return unexpected{ std::string{ ex.what() } };
		}
		return {};
	}
}
