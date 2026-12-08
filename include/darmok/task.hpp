#pragma once

/*
 * Lazy, move-only coroutine Task<T> with Taskflow as the execution backend.
 *
 * Design follows "bottom-up coroutines in C++":
 *  - Task<T> owns its coroutine frame and is lazy (initial_suspend = suspend_always).
 *  - `co_await task` stores the awaiting coroutine as the continuation and
 *    transfers control to the child (symmetric transfer); the child's
 *    final_suspend transfers back to the continuation. No stack growth for
 *    chains of synchronous awaits.
 *  - Exceptions are captured in the promise and rethrown from await_resume.
 *
 * Instead of dispenso::Future, asynchronous work is provided by tf::Executor:
 *  - co_await scheduleOn(executor)            resume on an executor worker
 *  - co_await asyncOn(executor, fn)           run fn on a worker, get its result
 *  - co_await runOn(executor, taskflow)       run a tf::Taskflow to completion
 *  - spawn(executor, task) -> std::future<TaskOutcome<T>>  start a task on an executor
 *  - syncWait(task) -> TaskOutcome<T>         start a task and block until done
 *  - co_await scheduleOnMain(context)         resume on the app's main thread
 *
 * Cancellation is cooperative and uses std::stop_token:
 *  - task.withStopToken(token), syncWait(task, token), spawn(executor, task, token)
 *  - the token is inherited by every child task that is co_awaited,
 *    unless the child was given its own token
 *  - cancellation is not an exception: when a stopped task reaches a co_await it is
 *    never resumed (like unifex' unhandled_stopped): it, and every task awaiting it,
 *    completes as "stopped" and its frames are destroyed normally (RAII still runs).
 *    The tasks at the root see it: syncWait / spawn return TaskOutcome<T>, which is
 *    an error of type TaskStopped when the task was stopped.
 *  - code resumed from a co_await keeps running until its next co_await, use
 *    `co_await stopPoint()` to check for a stop request at a specific place
 *  - co_await getStopToken() returns the token, for manual checks in loops
 *  - exceptions are still propagated as exceptions
 *
 * Note: syncWait and std::future::get block the calling thread, don't call
 * them from an executor worker that the awaited work depends on.
 */

#include <atomic>
#include <chrono>
#include <coroutine>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <thread>
#include <stdexcept>
#include <stop_token>
#include <type_traits>
#include <utility>

#include <darmok/expected.hpp>

#include <taskflow/taskflow.hpp>

namespace darmok
{
    template<typename T = void>
    class Task;

    /// the error of a TaskOutcome when the task was stopped before it completed
    struct TaskStopped final
    {
    };

    template<typename T>
    using TaskOutcome = expected<T, TaskStopped>;

    /// Owns a std::stop_source and requests stop when destroyed (or reset),
    /// so tasks started with its token can't outlive their owner unnoticed.
    /// Move-only: a moved-from source no longer requests stop.
    class ScopedStopTokenSource final
    {
    public:
        ScopedStopTokenSource() = default;

        ScopedStopTokenSource(const ScopedStopTokenSource&) = delete;
        ScopedStopTokenSource& operator=(const ScopedStopTokenSource&) = delete;

        ScopedStopTokenSource(ScopedStopTokenSource&& other) noexcept
            : _source{ std::exchange(other._source, std::stop_source{ std::nostopstate }) }
        {
        }

        ScopedStopTokenSource& operator=(ScopedStopTokenSource&& other) noexcept
        {
            if (this != &other)
            {
                requestStop();
                _source = std::exchange(other._source, std::stop_source{ std::nostopstate });
            }
            return *this;
        }

        ~ScopedStopTokenSource()
        {
            requestStop();
        }

        [[nodiscard]] std::stop_token getToken() const noexcept
        {
            return _source.get_token();
        }

        operator std::stop_token() const noexcept
        {
            return getToken();
        }

        bool requestStop() noexcept
        {
            return _source.request_stop();
        }

        [[nodiscard]] bool stopRequested() const noexcept
        {
            return _source.stop_requested();
        }

        /// requests stop on the current token and starts a fresh one
        void reset() noexcept
        {
            requestStop();
            _source = std::stop_source{};
        }

    private:
        std::stop_source _source;
    };

    struct GetStopToken final
    {
    };

    [[nodiscard]] inline GetStopToken getStopToken() noexcept
    {
        return {};
    }

    /// `co_await stopPoint()` ends the task here if a stop was requested
    [[nodiscard]] inline std::suspend_never stopPoint() noexcept
    {
        return {};
    }

    namespace TaskDetail
    {
        template<typename T>
        class TaskPromise;

        // Returned from final_suspend: resume whoever awaited us, if anyone.
        struct TaskFinalAwaiter final
        {
            bool await_ready() const noexcept
            {
                return false;
            }

            template<typename Promise>
            std::coroutine_handle<> await_suspend(std::coroutine_handle<Promise> handle) const noexcept
            {
                if (auto continuation = handle.promise().getContinuation())
                {
                    return continuation;
                }
                return std::noop_coroutine();
            }

            void await_resume() const noexcept
            {
            }
        };

        // Wraps any awaiter in a Task coroutine: if a stop was requested the awaiter is not
        // used and the task is stopped instead (the coroutine is never resumed).
        template<typename Awaiter, typename Promise>
        class StopAwaiter final
        {
        public:
            StopAwaiter(Promise& promise, Awaiter&& awaiter)
                : _promise{ promise }
                , _awaiter{ std::move(awaiter) }
            {
            }

            bool await_ready()
            {
                return !_promise.stopRequested() && _awaiter.await_ready();
            }

            template<typename H>
            std::coroutine_handle<> await_suspend(H handle)
            {
                if (_promise.stopRequested())
                {
                    return _promise.unhandledStopped();
                }
                using Result = decltype(_awaiter.await_suspend(handle));
                if constexpr (std::is_void_v<Result>)
                {
                    _awaiter.await_suspend(handle);
                    return std::noop_coroutine();
                }
                else if constexpr (std::is_same_v<Result, bool>)
                {
                    return _awaiter.await_suspend(handle) ? std::noop_coroutine() : std::coroutine_handle<>{ handle };
                }
                else
                {
                    return _awaiter.await_suspend(handle);
                }
            }

            decltype(auto) await_resume()
            {
                return _awaiter.await_resume();
            }

        private:
            Promise& _promise;
            Awaiter _awaiter;
        };

        class TaskPromiseBase
        {
        public:
            std::suspend_always initial_suspend() const noexcept
            {
                return {};
            }

            TaskFinalAwaiter final_suspend() const noexcept
            {
                return {};
            }

            void unhandled_exception() noexcept
            {
                _exception = std::current_exception();
            }

            void setStopToken(std::stop_token token) noexcept
            {
                _stopToken = std::move(token);
            }

            const std::stop_token& getStopToken() const noexcept
            {
                return _stopToken;
            }

            bool stopRequested() const noexcept
            {
                return _stopToken.stop_requested();
            }

            bool stopped() const noexcept
            {
                return _stopped;
            }

            // Completes this task as stopped without resuming it, and does the same to
            // the tasks awaiting it. Returns what has to be resumed next: the root that
            // is waiting for the outcome, or nothing.
            std::coroutine_handle<> unhandledStopped() noexcept
            {
                auto* promise = this;
                while (true)
                {
                    promise->_stopped = true;
                    if (!promise->_continuation)
                    {
                        return std::noop_coroutine();
                    }
                    if (!promise->_parent)
                    {
                        return promise->_continuation;
                    }
                    promise = promise->_parent;
                }
            }

            // children inherit our stop token
            template<typename U>
            Task<U>&& await_transform(Task<U>&& task)
            {
                // a child that was given its own token keeps it
                if (task.valid() && !task.getHandle().promise().getStopToken().stop_possible())
                {
                    task.getHandle().promise().setStopToken(_stopToken);
                }
                return std::move(task);
            }

            auto await_transform(GetStopToken) noexcept
            {
                struct Awaiter final
                {
                    std::stop_token token;
                    bool await_ready() const noexcept { return true; }
                    void await_suspend(std::coroutine_handle<>) const noexcept {}
                    std::stop_token await_resume() noexcept { return std::move(token); }
                };
                return Awaiter{ _stopToken };
            }

            template<typename A>
            auto await_transform(A&& awaiter)
            {
                return StopAwaiter<std::remove_cvref_t<A>, TaskPromiseBase>{ *this, std::forward<A>(awaiter) };
            }

            // `parent` is the promise of the awaiting task, null if it is not a task
            void setContinuation(std::coroutine_handle<> continuation, TaskPromiseBase* parent) noexcept
            {
                _continuation = continuation;
                _parent = parent;
            }

            std::coroutine_handle<> getContinuation() const noexcept
            {
                return _continuation;
            }

            void rethrowIfFailed() const
            {
                if (_exception)
                {
                    std::rethrow_exception(_exception);
                }
            }

        private:
            std::coroutine_handle<> _continuation;
            TaskPromiseBase* _parent = nullptr;
            std::atomic<bool> _stopped = false;
            std::exception_ptr _exception;
            std::stop_token _stopToken;
        };

        template<typename T>
        class TaskPromise final : public TaskPromiseBase
        {
            static_assert(!std::is_reference_v<T>, "Task<T&> is not supported");
        public:
            Task<T> get_return_object() noexcept;

            template<typename U = T>
            void return_value(U&& value)
            {
                _value.emplace(std::forward<U>(value));
            }

            T takeValue()
            {
                rethrowIfFailed();
                return std::move(*_value);
            }

        private:
            std::optional<T> _value;
        };

        template<>
        class TaskPromise<void> final : public TaskPromiseBase
        {
        public:
            Task<void> get_return_object() noexcept;

            void return_void() noexcept
            {
            }

            void takeValue() const
            {
                rethrowIfFailed();
            }
        };

        template<typename T>
        class TaskAwaiter final
        {
        public:
            using Handle = std::coroutine_handle<TaskPromise<T>>;

            // the awaiter owns the child task, so its frame dies with the co_await expression
            explicit TaskAwaiter(Task<T>&& task) noexcept
                : _task{ std::move(task) }
            {
            }

            bool await_ready() const noexcept
            {
                return !_task.valid() || _task.done();
            }

            // only tasks can await tasks: a stopped child stops the tasks awaiting it
            template<typename P>
            std::coroutine_handle<> await_suspend(std::coroutine_handle<P> parent) noexcept
            {
                static_assert(std::is_base_of_v<TaskPromiseBase, P>, "a Task can only be awaited from another Task, use syncWait or spawn");
                auto& parentPromise = parent.promise();
                auto& childPromise = _task.getHandle().promise();
                if (parentPromise.stopRequested())
                {
                    return parentPromise.unhandledStopped();
                }
                childPromise.setContinuation(parent, &parentPromise);
                if (childPromise.stopRequested())
                {
                    return childPromise.unhandledStopped(); // never started
                }
                return _task.getHandle(); // symmetric transfer into the child
            }

            T await_resume()
            {
                if (!_task.valid())
                {
                    throw std::logic_error{ "awaiting an empty Task" };
                }
                return _task.getHandle().promise().takeValue();
            }

        private:
            Task<T> _task;
        };
    }

    template<typename T>
    class [[nodiscard]] Task final
    {
    public:
        using promise_type = TaskDetail::TaskPromise<T>;
        using value_type = T;
        using Handle = std::coroutine_handle<promise_type>;

        Task() noexcept = default;

        Task(const Task&) = delete;
        Task& operator=(const Task&) = delete;

        Task(Task&& other) noexcept
            : _handle{ std::exchange(other._handle, {}) }
        {
        }

        Task& operator=(Task&& other) noexcept
        {
            if (this != &other)
            {
                reset();
                _handle = std::exchange(other._handle, {});
            }
            return *this;
        }

        ~Task()
        {
            reset();
        }

        [[nodiscard]] bool valid() const noexcept
        {
            return static_cast<bool>(_handle);
        }

        explicit operator bool() const noexcept
        {
            return valid();
        }

        [[nodiscard]] bool done() const noexcept
        {
            return _handle && _handle.done();
        }

        // was stopped before completing: it did not (and will not) produce a result
        [[nodiscard]] bool stopped() const noexcept
        {
            return _handle && _handle.promise().stopped();
        }

        [[nodiscard]] Handle getHandle() const noexcept
        {
            return _handle;
        }

        // stop token inherited by this task and all the tasks it awaits
        Task&& withStopToken(std::stop_token token) && noexcept
        {
            if (_handle)
            {
                _handle.promise().setStopToken(std::move(token));
            }
            return std::move(*this);
        }

        // only rvalue tasks can be awaited: awaiting transfers ownership
        auto operator co_await() && noexcept
        {
            return TaskDetail::TaskAwaiter<T>{ std::move(*this) };
        }

    private:
        friend class TaskDetail::TaskPromise<T>;

        explicit Task(Handle handle) noexcept
            : _handle{ handle }
        {
        }

        void reset() noexcept
        {
            if (_handle)
            {
                _handle.destroy();
                _handle = {};
            }
        }

        Handle _handle;
    };

    namespace TaskDetail
    {
        template<typename T>
        Task<T> TaskPromise<T>::get_return_object() noexcept
        {
            return Task<T>{ std::coroutine_handle<TaskPromise<T>>::from_promise(*this) };
        }

        inline Task<void> TaskPromise<void>::get_return_object() noexcept
        {
            return Task<void>{ std::coroutine_handle<TaskPromise<void>>::from_promise(*this) };
        }

        // Eager, self-destroying root coroutine used to start a Task from non-coroutine code.
        struct TaskRoot final
        {
            struct promise_type
            {
                TaskRoot get_return_object() const noexcept
                {
                    return {};
                }
                std::suspend_never initial_suspend() const noexcept
                {
                    return {};
                }
                std::suspend_never final_suspend() const noexcept
                {
                    return {};
                }
                void return_void() const noexcept
                {
                }
                void unhandled_exception() const noexcept
                {
                    std::terminate(); // everything is routed into the std::promise below
                }
            };
        };

        // awaits a Task from a non-task coroutine, giving the outcome instead of a value
        template<typename T>
        class RootAwaiter final
        {
        public:
            explicit RootAwaiter(Task<T>&& task) noexcept
                : _task{ std::move(task) }
            {
            }

            bool await_ready() const noexcept
            {
                return !_task.valid();
            }

            std::coroutine_handle<> await_suspend(std::coroutine_handle<> continuation) noexcept
            {
                auto& promise = _task.getHandle().promise();
                promise.setContinuation(continuation, nullptr);
                if (promise.stopRequested())
                {
                    return promise.unhandledStopped(); // never started, resumes the root
                }
                return _task.getHandle();
            }

            TaskOutcome<T> await_resume()
            {
                if (!_task.valid())
                {
                    throw std::logic_error{ "awaiting an empty Task" };
                }
                auto& promise = _task.getHandle().promise();
                if (promise.stopped())
                {
                    return unexpected<TaskStopped>{ TaskStopped{} };
                }
                if constexpr (std::is_void_v<T>)
                {
                    promise.takeValue();
                    return {};
                }
                else
                {
                    return promise.takeValue();
                }
            }

        private:
            Task<T> _task;
        };

        template<typename T>
        TaskRoot runRoot(Task<T> task, std::promise<TaskOutcome<T>> promise)
        {
            try
            {
                promise.set_value(co_await RootAwaiter<T>{ std::move(task) });
            }
            catch (...)
            {
                promise.set_exception(std::current_exception());
            }
        }
    }

    /// Start the task on the calling thread and block until it finishes.
    /// Returns its value (TaskStopped if it was stopped) or rethrows its exception.
    template<typename T>
    TaskOutcome<T> syncWait(Task<T>&& task, std::stop_token token = {})
    {
        if (token.stop_possible())
        {
            std::move(task).withStopToken(std::move(token));
        }
        std::promise<TaskOutcome<T>> promise;
        auto future = promise.get_future();
        TaskDetail::runRoot<T>(std::move(task), std::move(promise));
        return future.get();
    }

    /// Pumps `pump` on the calling thread while waiting, so work that has to
    /// resume on this thread (see scheduleOnMain) can make progress.
    template<typename T, typename Pump>
    TaskOutcome<T> syncWait(Task<T>&& task, std::stop_token token, Pump&& pump)
    {
        if (token.stop_possible())
        {
            std::move(task).withStopToken(std::move(token));
        }
        std::promise<TaskOutcome<T>> promise;
        auto future = promise.get_future();
        TaskDetail::runRoot<T>(std::move(task), std::move(promise));
        while (future.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        {
            pump();
            future.wait_for(std::chrono::milliseconds(1));
        }
        return future.get();
    }

    /// Start the task on one of the executor's workers.
    template<typename T>
    [[nodiscard]] std::future<TaskOutcome<T>> spawn(tf::Executor& executor, Task<T>&& task, std::stop_token token = {})
    {
        if (token.stop_possible())
        {
            std::move(task).withStopToken(std::move(token));
        }
        std::promise<TaskOutcome<T>> promise;
        auto future = promise.get_future();
        // shared_ptr: taskflow callables are stored type-erased and may need to be copyable
        auto state = std::make_shared<std::pair<Task<T>, std::promise<TaskOutcome<T>>>>(std::move(task), std::move(promise));
        executor.silent_async([state]()
        {
            TaskDetail::runRoot<T>(std::move(state->first), std::move(state->second));
        });
        return future;
    }

    /// co_await scheduleOn(executor) continues the coroutine on an executor worker.
    class [[nodiscard]] ScheduleAwaiter final
    {
    public:
        explicit ScheduleAwaiter(tf::Executor& executor) noexcept
            : _executor{ executor }
        {
        }

        bool await_ready() const noexcept
        {
            return false;
        }

        void await_suspend(std::coroutine_handle<> handle)
        {
            _executor.silent_async([handle]() { handle.resume(); });
        }

        void await_resume() const noexcept
        {
        }

    private:
        tf::Executor& _executor;
    };

    [[nodiscard]] inline ScheduleAwaiter scheduleOn(tf::Executor& executor) noexcept
    {
        return ScheduleAwaiter{ executor };
    }

    /// co_await asyncOn(executor, fn) runs fn on an executor worker and
    /// resumes the coroutine there with fn's result (or exception).
    template<typename F>
    class [[nodiscard]] AsyncAwaiter final
    {
    public:
        using Result = std::invoke_result_t<F&>;

        AsyncAwaiter(tf::Executor& executor, F&& func)
            : _executor{ executor }
            , _func{ std::move(func) }
        {
        }

        bool await_ready() const noexcept
        {
            return false;
        }

        void await_suspend(std::coroutine_handle<> handle)
        {
            // `this` lives in the suspended coroutine frame until we resume it
            _executor.silent_async([this, handle]()
            {
                try
                {
                    if constexpr (std::is_void_v<Result>)
                    {
                        _func();
                    }
                    else
                    {
                        _result.emplace(_func());
                    }
                }
                catch (...)
                {
                    _exception = std::current_exception();
                }
                handle.resume();
            });
        }

        Result await_resume()
        {
            if (_exception)
            {
                std::rethrow_exception(_exception);
            }
            if constexpr (!std::is_void_v<Result>)
            {
                return std::move(*_result);
            }
        }

    private:
        struct Empty {};
        using Storage = std::conditional_t<std::is_void_v<Result>, Empty, Result>;

        tf::Executor& _executor;
        F _func;
        std::optional<Storage> _result;
        std::exception_ptr _exception;
    };

    template<typename F>
    [[nodiscard]] AsyncAwaiter<std::decay_t<F>> asyncOn(tf::Executor& executor, F&& func)
    {
        return AsyncAwaiter<std::decay_t<F>>{ executor, std::decay_t<F>(std::forward<F>(func)) };
    }

    /// co_await runOn(executor, taskflow) runs the taskflow and resumes the
    /// coroutine (on an executor worker) once it has completed.
    /// The taskflow must outlive the await.
    class [[nodiscard]] TaskflowAwaiter final
    {
    public:
        TaskflowAwaiter(tf::Executor& executor, tf::Taskflow& taskflow) noexcept
            : _executor{ executor }
            , _taskflow{ taskflow }
        {
        }

        bool await_ready() const noexcept
        {
            return _taskflow.empty();
        }

        void await_suspend(std::coroutine_handle<> handle)
        {
            auto& executor = _executor;
            // resume through a fresh async job so the coroutine does not run
            // inside taskflow's topology teardown (it may re-run the taskflow)
            executor.run(_taskflow, [&executor, handle]()
            {
                executor.silent_async([handle]() { handle.resume(); });
            });
        }

        void await_resume() const noexcept
        {
        }

    private:
        tf::Executor& _executor;
        tf::Taskflow& _taskflow;
    };

    [[nodiscard]] inline TaskflowAwaiter runOn(tf::Executor& executor, tf::Taskflow& taskflow) noexcept
    {
        return TaskflowAwaiter{ executor, taskflow };
    }

    /// Where asynchronous work runs: the executor for background work and a
    /// way to get back to the main thread (queue drained by the app update loop).
    /// An empty context makes the awaiters below continue inline.
    struct AsyncContext final
    {
        tf::Executor* executor = nullptr;
        std::thread::id mainThread;
        std::function<void(std::function<void()>)> postMain;

        [[nodiscard]] bool isMainThread() const noexcept
        {
            return std::this_thread::get_id() == mainThread;
        }
    };

    class [[nodiscard]] MainThreadAwaiter final
    {
    public:
        explicit MainThreadAwaiter(const AsyncContext& context) noexcept
            : _context{ context }
        {
        }

        bool await_ready() const noexcept
        {
            return !_context.postMain || _context.isMainThread();
        }

        void await_suspend(std::coroutine_handle<> handle)
        {
            _context.postMain([handle]() { handle.resume(); });
        }

        void await_resume() const noexcept
        {
        }

    private:
        const AsyncContext& _context;
    };

    /// continues on the main thread (inline if already there or without context)
    [[nodiscard]] inline MainThreadAwaiter scheduleOnMain(const AsyncContext& context) noexcept
    {
        return MainThreadAwaiter{ context };
    }

    /// continues on an executor worker (inline without an executor)
    [[nodiscard]] inline auto scheduleOnWorker(const AsyncContext& context) noexcept
    {
        struct Awaiter final
        {
            tf::Executor* executor;
            bool await_ready() const noexcept { return executor == nullptr; }
            void await_suspend(std::coroutine_handle<> handle) const
            {
                executor->silent_async([handle]() { handle.resume(); });
            }
            void await_resume() const noexcept {}
        };
        return Awaiter{ context.executor };
    }
}
