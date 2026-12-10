#include <coroutine>
#include <darmok/coroutine.hpp>
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/task.hpp>
#include <exception>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

namespace darmok
{
    FrameCoroutine::FrameCoroutine(Function func, OptionalRef<ICallQueue> home, std::stop_token parentStop) noexcept
        : _func{std::move(func)}, _home{std::move(home)}
    {
        if(parentStop.stop_possible())
        {
            _parentStop.emplace(std::move(parentStop), [this]
                                { _stop.requestStop(); });
        }
    }

    FrameCoroutine::~FrameCoroutine() noexcept
    {
        _waiters.clear();
        _task = {};
    }

    void FrameCoroutine::stop() noexcept
    {
        _stop.requestStop();
    }

    std::stop_token FrameCoroutine::getStopToken() const noexcept
    {
        return _stop.getToken();
    }

    FrameCoroutine::FrameAwaiter::FrameAwaiter(FrameCoroutine& updater, float seconds) noexcept
        : _updater{updater}, _seconds{seconds}
    {
    }

    bool FrameCoroutine::FrameAwaiter::await_ready() const noexcept
    {
        return false;
    }

    void FrameCoroutine::FrameAwaiter::await_suspend(std::coroutine_handle<> handle) noexcept
    {
        _updater.scheduleFrame(handle, _seconds);
    }

    float FrameCoroutine::FrameAwaiter::await_resume() const noexcept
    {
        return _updater._dt;
    }

    FrameCoroutine::FrameAwaiter FrameCoroutine::nextFrame() noexcept
    {
        return FrameAwaiter{*this};
    }

    FrameCoroutine::FrameAwaiter FrameCoroutine::waitForSeconds(float seconds) noexcept
    {
        return FrameAwaiter{*this, seconds};
    }

    void FrameCoroutine::scheduleFrame(std::coroutine_handle<> handle, float seconds) noexcept
    {
        _waiters.push_back(Waiter{.handle = handle, .remaining = seconds});
    }

    expected<void, std::string> FrameCoroutine::update(float dt) noexcept
    {
        _dt = dt;
        try
        {
            if(_stop.stopRequested())
            {
                _started = true;
                _waiters.clear();
                _task = {};
                return {};
            }
            if(!_started)
            {
                _started = true;
                auto const token = _stop.getToken();
                _task = _func(token, *this);
                if(_home)
                {
                    _task.setHomeQueue(*_home);
                }
                scheduleFrame(_task.getHandle(), 0.F);
            }
            if(!_task.valid() || _task.done())
            {
                return {};
            }
            // the waiters scheduled while resuming wait for the next frame
            std::vector<std::coroutine_handle<>> ready;
            std::erase_if(_waiters, [&ready, dt](Waiter& waiter)
                          {
				if (waiter.remaining > 0.F)
				{
					waiter.remaining -= dt;
				}
				if (waiter.remaining > 0.F)
				{
					return false;
				}
				ready.push_back(waiter.handle);
				return true; });
            for(auto const handle : ready)
            {
                handle.resume();
                // a stopped or finished task destroys the frames of the rest of the waiters
                if(_task.stopped() || _task.done())
                {
                    break;
                }
            }
            if(_task.stopped())
            {
                _waiters.clear();
                _task = {};
                return {};
            }
            if(_task.done())
            {
                return _task.getHandle().promise().takeValue();
            }
        }
        catch(const std::exception& ex)
        {
            return unexpected{std::string{ex.what()}};
        }
        catch(...)
        {
            return unexpected{std::string{"unknown exception in coroutine"}};
        }
        return {};
    }
} // namespace darmok
