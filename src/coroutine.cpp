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
		_updater._waiting = handle;
		_updater._remaining = _seconds;
	}

	float CoroutineUpdater::FrameAwaiter::await_resume() const noexcept
	{
		return _updater._dt;
	}

	CoroutineUpdater::~CoroutineUpdater() noexcept
	{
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

	CoroutineUpdater::FrameAwaiter CoroutineUpdater::nextFrame() noexcept
	{
		return FrameAwaiter{ *this };
	}

	expected<void, std::string> CoroutineUpdater::update(float dt) noexcept
	{
		_dt = dt;
		try
		{
			if (_stop.stopRequested())
			{
				_started = true;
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
				_waiting = _task.getHandle();
			}
			if (!_task.valid() || _task.done())
			{
				return {};
			}
			if (_waiting && _remaining > 0.f)
			{
				_remaining -= dt;
				if (_remaining > 0.f)
				{
					return {};
				}
			}
			if (auto waiting = std::exchange(_waiting, {}))
			{
				waiting.resume();
			}
			if (_task.stopped())
			{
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
