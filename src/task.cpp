#include <darmok/task.hpp>

#include <algorithm>
#include <atomic>
#include <coroutine>
#include <cstddef>
#include <darmok/optional_ref.hpp>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <stop_token>
#include <thread>
#include <utility>
#include <vector>

namespace darmok
{
    ScopedStopSource::ScopedStopSource(ScopedStopSource&& other) noexcept
        : _source{std::exchange(other._source, std::stop_source{std::nostopstate})}
    {
    }

    ScopedStopSource& ScopedStopSource::operator=(ScopedStopSource&& other) noexcept
    {
        if(this != &other)
        {
            requestStop();
            _source = std::exchange(other._source, std::stop_source{std::nostopstate});
        }
        return *this;
    }

    ScopedStopSource::~ScopedStopSource()
    {
        requestStop();
    }

    std::stop_token ScopedStopSource::getToken() const noexcept
    {
        return _source.get_token();
    }

    ScopedStopSource::operator std::stop_token() const noexcept
    {
        return getToken();
    }

    bool ScopedStopSource::requestStop() noexcept
    {
        return _source.request_stop();
    }

    bool ScopedStopSource::stopRequested() const noexcept
    {
        return _source.stop_requested();
    }

    void ScopedStopSource::reset() noexcept
    {
        requestStop();
        _source = std::stop_source{};
    }

    void ManualCallQueue::enqueueCall(std::function<void()> call)
    {
        std::scoped_lock const lock{_mutex};
        _calls.push_back(std::move(call));
    }

    size_t ManualCallQueue::drain() noexcept
    {
        std::vector<std::function<void()>> calls;
        {
            std::scoped_lock const lock{_mutex};
            calls.swap(_calls);
        }
        for(auto const& call : calls)
        {
            call();
        }
        return calls.size();
    }

    namespace TaskDetail
    {
        TaskPromiseBase::TaskPromiseBase(std::stop_token token) noexcept
            : _stopToken{std::move(token)}
        {
        }

        TaskPromiseBase::~TaskPromiseBase() noexcept
        {
            if(_alive)
            {
                _alive->store(false);
            }
        }

        std::shared_ptr<std::atomic<bool>> TaskPromiseBase::getAlive() const
        {
            if(!_alive)
            {
                _alive = std::make_shared<std::atomic<bool>>(true);
            }
            return _alive;
        }

        void TaskPromiseBase::unhandled_exception() noexcept
        {
            _exception = std::current_exception();
        }

        const std::stop_token& TaskPromiseBase::getStopToken() const noexcept
        {
            return _stopToken;
        }

        void TaskPromiseBase::setStopToken(std::stop_token token) noexcept
        {
            _stopToken = std::move(token);
        }

        bool TaskPromiseBase::stopRequested() const noexcept
        {
            return _stopToken.stop_requested();
        }

        bool TaskPromiseBase::stopped() const noexcept
        {
            return _stopped;
        }

        std::coroutine_handle<> TaskPromiseBase::unhandledStopped() noexcept
        {
            auto promise = std::ref(*this);
            while(true)
            {
                promise.get()._stopped = true;
                auto continuation = promise.get().getContinuation();
                if(!continuation)
                {
                    return std::noop_coroutine();
                }
                auto const parent = promise.get()._parent;
                if(!parent)
                {
                    return continuation;
                }
                promise = *parent;
            }
        }

        void TaskPromiseBase::setHome(ICallQueue& queue) noexcept
        {
            _home = queue;
            _homeThread = std::this_thread::get_id();
        }

        void TaskPromiseBase::inheritHome(const TaskPromiseBase& other) noexcept
        {
            _home = other._home;
            _homeThread = other._homeThread;
        }

        OptionalRef<TaskPromiseBase> TaskPromiseBase::getParent() const noexcept
        {
            return _parent;
        }

        std::coroutine_handle<> TaskPromiseBase::continueWith(std::coroutine_handle<> handle, bool goHome) noexcept
        {
            if(stopRequested())
            {
                return unhandledStopped();
            }
            if(goHome && _home && std::this_thread::get_id() != _homeThread)
            {
                _home->enqueueCall([this, handle, alive = getAlive()]
                                   {
                    // the task can be destroyed while waiting for its home queue
                    if (!alive->load())
                    {
                        return;
                    }
                    continueWith(handle, false).resume(); });
                return std::noop_coroutine();
            }
            return handle;
        }

        void TaskPromiseBase::setContinuation(std::coroutine_handle<> continuation, OptionalRef<TaskPromiseBase> parent) noexcept
        {
            _continuation = continuation;
            _parent = parent;
            if(parent)
            {
                inheritHome(*parent);
            }
        }

        std::coroutine_handle<> TaskPromiseBase::getContinuation() const noexcept
        {
            return _continuation;
        }

        void TaskPromiseBase::rethrowIfFailed() const
        {
            if(_exception)
            {
                std::rethrow_exception(_exception);
            }
        }

        void resumeOnHome(std::coroutine_handle<> handle, OptionalRef<TaskPromiseBase> promise, bool goHome) noexcept
        {
            if(promise)
            {
                promise->continueWith(handle, goHome).resume();
            }
            else
            {
                handle.resume();
            }
        }

        TaskCompletionCore::TaskCompletionCore() noexcept = default;

        TaskCompletionCore::~TaskCompletionCore() = default;

        TaskCompletionCore::ParkType TaskCompletionCore::park(ResumeTarget waiter)
        {
            std::scoped_lock const lock{_mutex};
            switch(_completionType)
            {
            case CompletionType::Empty:
                _waiters.push_back(std::move(waiter));
                return ParkType::Suspended;
            case CompletionType::Stopped:
                return ParkType::Stopped;
            case CompletionType::Result:
            case CompletionType::Exception:
                return ParkType::Ready;
            }
            std::unreachable();
        }

        std::optional<std::vector<ResumeTarget>> TaskCompletionCore::complete(CompletionType completionType, std::exception_ptr exception, void (*publish)(void*), void* context)
        {
            std::scoped_lock const lock{_mutex};
            if(_completionType != CompletionType::Empty)
            {
                return std::nullopt;
            }
            if(publish != nullptr)
            {
                publish(context);
            }
            _completionType = completionType;
            _exception = std::move(exception);
            std::vector<ResumeTarget> waiters;
            waiters.swap(_waiters);
            return waiters;
        }

        void TaskCompletionCore::wake(std::vector<ResumeTarget> waiters, CompletionType completionType) noexcept
        {
            if(completionType == CompletionType::Stopped)
            {
                // a parent and a child can both be waiting; unhandledStopped walks to the same root
                std::vector<std::coroutine_handle<>> resumes;
                resumes.reserve(waiters.size());
                for(auto const& waiter : waiters)
                {
                    if(!waiter.isAlive())
                    {
                        continue;
                    }
                    auto const next = waiter.promise ? waiter.promise->unhandledStopped() : waiter.handle;
                    if(std::find(resumes.begin(), resumes.end(), next) == resumes.end())
                    {
                        resumes.push_back(next);
                    }
                }
                for(auto const handle : resumes)
                {
                    handle.resume();
                }
                return;
            }

            for(auto const& waiter : waiters)
            {
                waiter.resume();
            }
        }
    } // namespace TaskDetail
} // namespace darmok
