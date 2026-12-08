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
 *  - co_await scheduleOn(queue)               resume from an ICallQueue (main thread, executor, ...)
 *  - co_await runOnQueue(queue, fn)          run fn from an ICallQueue, get its result
 *  - co_await whenAll(stop, tasks...)         run tasks concurrently, get a tuple of the results
 *  - co_await whenAny(stop, source, tasks...) run tasks concurrently, get the first result
 *  - whenAll / whenAny also take any container of tasks (std::move it in), whenAll then gives
 *    a std::vector of the results in the same order
 *
 * Cancellation is cooperative and uses std::stop_token. Every Task coroutine takes a
 * std::stop_token as its first parameter (member functions and lambdas included),
 * anything else does not compile. Pass the token on to the tasks you await.
 *  - cancellation is not an exception: when a stopped task reaches a co_await it is
 *    never resumed (like unifex' unhandled_stopped): it, and every task awaiting it,
 *    completes as "stopped" and its frames are destroyed normally (RAII still runs).
 *    The tasks at the root see it: syncWait / spawn return TaskOutcome<T>, which is
 *    an error of type TaskStopped when the task was stopped.
 *  - code resumed from a co_await keeps running until its next co_await, use
 *    `co_await stopPoint()` to check for a stop request at a specific place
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
#include <mutex>
#include <optional>
#include <ranges>
#include <vector>
#include <thread>
#include <tuple>
#include <variant>
#include <stdexcept>
#include <stop_token>
#include <type_traits>
#include <utility>

#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <taskflow/taskflow.hpp>

namespace darmok
{
    /// Somewhere calls can be queued to run later, on some thread. The callers don't know which:
    /// it can be the app's main thread (queue drained by the update loop), a tf::Executor, ...
    class ICallQueue
    {
    public:
        virtual ~ICallQueue() = default;
        /// may be called from any thread
        virtual void enqueueCall(std::function<void()> call) = 0;
    };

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
                auto& promise = handle.promise();
                if (auto continuation = promise.getContinuation())
                {
                    // the awaiting task continues on its home queue, unless it was stopped meanwhile
                    if (auto parent = promise.getParent())
                    {
                        return parent->continueWith(continuation, true);
                    }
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
            explicit TaskPromiseBase(std::stop_token token) noexcept
                : _stopToken{ std::move(token) }
            {
            }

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
                auto promise = std::ref(*this);
                while (true)
                {
                    promise.get()._stopped = true;
                    auto continuation = promise.get().getContinuation();
                    if (!continuation)
                    {
                        return std::noop_coroutine();
                    }
                    auto parent = promise.get()._parent;
                    if (!parent)
                    {
                        return continuation;
                    }
                    promise = *parent;
                }
            }

            /// The queue the task goes back to after each co_await (only if it was resumed
            /// from another thread), set on the root task from the thread that has to run it.
            /// Tasks awaited by it inherit it.
            void setHome(ICallQueue& queue) noexcept
            {
                _home = queue;
                _homeThread = std::this_thread::get_id();
            }

            void inheritHome(const TaskPromiseBase& other) noexcept
            {
                _home = other._home;
                _homeThread = other._homeThread;
            }

            OptionalRef<TaskPromiseBase> getParent() const noexcept
            {
                return _parent;
            }

            // What to resume, on the current thread, to continue the suspended coroutine `handle`
            // of this task: the task is stopped instead if a stop was requested (the code after a
            // co_await never runs for a stopped task), and with `goHome` it is continued
            // from the home queue when this is not the home thread (nothing to resume now then).
            std::coroutine_handle<> continueWith(std::coroutine_handle<> handle, bool goHome) noexcept
            {
                if (stopRequested())
                {
                    return unhandledStopped();
                }
                if (goHome && _home && std::this_thread::get_id() != _homeThread)
                {
                    _home->enqueueCall([this, handle]()
                    {
                        continueWith(handle, false).resume();
                    });
                    return std::noop_coroutine();
                }
                return handle;
            }

            // tasks are awaited as they are, see TaskAwaiter
            template<typename U>
            Task<U>&& await_transform(Task<U>&& task) noexcept
            {
                return std::move(task);
            }

            template<typename A>
            auto await_transform(A&& awaiter)
            {
                return StopAwaiter<std::remove_cvref_t<A>, TaskPromiseBase>{ *this, std::forward<A>(awaiter) };
            }

            // `parent` is the promise of the awaiting task, null if it is not a task
            void setContinuation(std::coroutine_handle<> continuation, OptionalRef<TaskPromiseBase> parent) noexcept
            {
                _continuation = continuation;
                _parent = parent;
                if (parent)
                {
                    inheritHome(*parent);
                }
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
            OptionalRef<TaskPromiseBase> _parent;
            OptionalRef<ICallQueue> _home;
            std::thread::id _homeThread;
            std::atomic<bool> _stopped = false;
            std::exception_ptr _exception;
            std::stop_token _stopToken;
        };

        template<typename T>
        class TaskPromise final : public TaskPromiseBase
        {
            static_assert(!std::is_reference_v<T>, "Task<T&> is not supported");
        public:
            // The coroutine parameters are passed to the promise constructor: this takes the
            // stop token that has to be the first parameter (after the object, for members).
            // There is no default constructor on purpose, a Task coroutine without
            // a std::stop_token first parameter does not compile.
            template<typename... A>
            explicit TaskPromise(std::stop_token stop, A&&...) noexcept
                : TaskPromiseBase{ std::move(stop) }
            {
            }

            template<typename Self, typename... A>
                requires (!std::is_same_v<std::remove_cvref_t<Self>, std::stop_token>)
            TaskPromise(Self&&, std::stop_token stop, A&&...) noexcept
                : TaskPromiseBase{ std::move(stop) }
            {
            }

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
            // The coroutine parameters are passed to the promise constructor: this takes the
            // stop token that has to be the first parameter (after the object, for members).
            // There is no default constructor on purpose, a Task coroutine without
            // a std::stop_token first parameter does not compile.
            template<typename... A>
            explicit TaskPromise(std::stop_token stop, A&&...) noexcept
                : TaskPromiseBase{ std::move(stop) }
            {
            }

            template<typename Self, typename... A>
                requires (!std::is_same_v<std::remove_cvref_t<Self>, std::stop_token>)
            TaskPromise(Self&&, std::stop_token stop, A&&...) noexcept
                : TaskPromiseBase{ std::move(stop) }
            {
            }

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
                childPromise.setContinuation(parent, parentPromise);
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

        /// Makes the task go back to the queue after each co_await, call it before starting the task
        /// from the thread the queue runs on (the main thread for the main queue).
        void setHomeQueue(ICallQueue& queue) noexcept
        {
            if (_handle)
            {
                _handle.promise().setHome(queue);
            }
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

        // the promise of the task a handle belongs to, null for other coroutines
        template<typename P>
        OptionalRef<TaskPromiseBase> promiseOf(std::coroutine_handle<P> handle) noexcept
        {
            if constexpr (std::is_base_of_v<TaskPromiseBase, P>)
            {
                return OptionalRef<TaskPromiseBase>{ handle.promise() };
            }
            else
            {
                return nullptr;
            }
        }

        // resumes the coroutine of a task, see TaskPromiseBase::continueWith
        inline void resumeOnHome(std::coroutine_handle<> handle, OptionalRef<TaskPromiseBase> promise, bool goHome = true) noexcept
        {
            if (promise)
            {
                promise->continueWith(handle, goHome).resume();
            }
            else
            {
                handle.resume();
            }
        }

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

    namespace TaskDetail
    {
        // void results are stored as std::monostate
        template<typename T>
        using Slot = std::conditional_t<std::is_void_v<T>, std::monostate, T>;

        template<typename T>
        Slot<T> takeSlot(TaskOutcome<T>&& outcome)
        {
            if constexpr (std::is_void_v<T>)
            {
                return std::monostate{};
            }
            else
            {
                return std::move(outcome).value();
            }
        }

        // Shared by whenAll and whenAny: starts the child tasks one after the other on the
        // awaiting thread (they run concurrently as soon as they suspend on something) and
        // resumes the awaiting task, on whichever thread finishes last, once ALL of them
        // are done, so none of them can outlive the state or the frames they refer to.
        template<typename Derived>
        class WhenState
        {
        public:
            explicit WhenState(size_t count) noexcept
                : _pending{ count + 1 } // + 1 for the starter, it may not resume before everything is started
            {
            }

            template<typename P>
            std::coroutine_handle<> suspend(std::coroutine_handle<P> parent)
            {
                static_assert(std::is_base_of_v<TaskPromiseBase, P>, "whenAll and whenAny can only be awaited from a Task");
                _parent = parent;
                _promise = parent.promise();
                static_cast<Derived*>(this)->start();
                if (_pending.fetch_sub(1, std::memory_order_acq_rel) == 1)
                {
                    return resumeTarget(); // everything completed while starting
                }
                return std::noop_coroutine();
            }

            void childDone() noexcept
            {
                if (_pending.fetch_sub(1, std::memory_order_acq_rel) == 1)
                {
                    resumeTarget().resume(); // this state may be gone afterwards
                }
            }

            void setException(std::exception_ptr exception) noexcept
            {
                if (!_hasException.exchange(true))
                {
                    _exception = std::move(exception);
                }
            }

            void rethrowIfFailed() const
            {
                if (_exception)
                {
                    std::rethrow_exception(_exception);
                }
            }

            void markStopped() noexcept
            {
                _anyStopped = true;
            }

            // the promise of the awaiting task
            OptionalRef<TaskPromiseBase> getPromise() const noexcept
            {
                return _promise;
            }

        protected:
            std::atomic<bool> _anyStopped = false;
            std::atomic<bool> _hasException = false;
            std::exception_ptr _exception;

        private:
            std::coroutine_handle<> resumeTarget() noexcept
            {
                if (!_promise)
                {
                    return _parent;
                }
                // stopped: the awaiting task is stopped instead of resumed, otherwise it continues from its home queue
                return static_cast<Derived*>(this)->parentStopped() ? _promise->unhandledStopped() : _promise->continueWith(_parent, true);
            }

            std::atomic<size_t> _pending;
            std::coroutine_handle<> _parent;
            OptionalRef<TaskPromiseBase> _promise;
        };

        template<typename State>
        class WhenAwaiter final
        {
        public:
            explicit WhenAwaiter(std::unique_ptr<State> state) noexcept
                : _state{ std::move(state) }
            {
            }

            bool await_ready() const noexcept
            {
                return false;
            }

            template<typename P>
            std::coroutine_handle<> await_suspend(std::coroutine_handle<P> parent)
            {
                return _state->suspend(parent);
            }

            decltype(auto) await_resume()
            {
                return _state->result();
            }

        private:
            std::unique_ptr<State> _state;
        };

        // runs a child task of a whenAll or whenAny, `complete` stores its value (in its slot)
        template<typename State, typename T, typename Complete>
        TaskRoot runWhenChild(State& state, Task<T> task, Complete complete)
        {
            // the child tasks go back to the home queue of the awaiting task too
            if (auto promise = state.getPromise(); promise && task.valid())
            {
                task.getHandle().promise().inheritHome(*promise);
            }
            try
            {
                auto outcome = co_await RootAwaiter<T>{ std::move(task) };
                if (outcome)
                {
                    complete(takeSlot<T>(std::move(outcome)));
                }
                else
                {
                    state.markStopped();
                }
            }
            catch (...)
            {
                state.setException(std::current_exception());
            }
            state.childDone();
        }

        template<typename>
        struct TaskValue;

        template<typename T>
        struct TaskValue<Task<T>>
        {
            using type = T;
        };

        // a range of tasks that all have the same result type, it has to be a forward range
        // because the tasks are counted before they are started
        template<typename R>
        concept TaskRange = std::ranges::forward_range<R>
            && requires { typename TaskValue<std::ranges::range_value_t<R>>::type; };

        template<typename R>
        using RangeTaskValue = TaskValue<std::ranges::range_value_t<R>>::type;

        // Holds the range that was passed to whenAll, the tasks are moved out of it as they are started.
        template<typename R>
        class WhenAllRangeState final : public WhenState<WhenAllRangeState<R>>
        {
        public:
            using Value = RangeTaskValue<R>;

            explicit WhenAllRangeState(R&& tasks)
                : WhenState<WhenAllRangeState>{ static_cast<size_t>(std::ranges::distance(tasks)) }
                , _tasks{ std::move(tasks) }
                , _results( static_cast<size_t>(std::ranges::distance(_tasks)) )
            {
            }

            void start()
            {
                size_t index = 0;
                for (auto& task : _tasks)
                {
                    runWhenChild(*this, std::move(task), [this, index = index++](auto&& value)
                    {
                        this->complete(index, std::move(value));
                    });
                }
            }

            template<typename V>
            void complete(size_t index, V&& value)
            {
                _results[index].emplace(std::forward<V>(value));
            }

            bool parentStopped() const noexcept
            {
                return this->_anyStopped;
            }

            std::vector<Slot<Value>> result()
            {
                this->rethrowIfFailed();
                std::vector<Slot<Value>> results;
                results.reserve(_results.size());
                for (auto& result : _results)
                {
                    results.push_back(std::move(*result));
                }
                return results;
            }

        private:
            R _tasks;
            std::vector<std::optional<Slot<Value>>> _results;
        };

        template<typename... Ts>
        class WhenAllState final : public WhenState<WhenAllState<Ts...>>
        {
        public:
            using Results = std::tuple<Slot<Ts>...>;

            explicit WhenAllState(Task<Ts>&&... tasks)
                : WhenState<WhenAllState>{ sizeof...(Ts) }
                , _tasks{ std::move(tasks)... }
            {
            }

            void start()
            {
                startAll(std::index_sequence_for<Ts...>{});
            }

            template<size_t I, typename V>
            void complete(V&& value)
            {
                std::get<I>(_results).emplace(std::forward<V>(value));
            }

            bool parentStopped() const noexcept
            {
                return this->_anyStopped;
            }

            Results result()
            {
                this->rethrowIfFailed();
                return takeResults(std::index_sequence_for<Ts...>{});
            }

        private:
            template<size_t... Is>
            void startAll(std::index_sequence<Is...>)
            {
                (runWhenChild(*this, std::move(std::get<Is>(_tasks)), [this](auto&& value)
                {
                    this->template complete<Is>(std::move(value));
                }), ...);
            }

            template<size_t... Is>
            Results takeResults(std::index_sequence<Is...>)
            {
                return Results{ std::move(*std::get<Is>(_results))... };
            }

            std::tuple<Task<Ts>...> _tasks;
            std::tuple<std::optional<Slot<Ts>>...> _results;
        };

        // Holds the range that was passed to whenAny, the tasks are moved out of it as they are started.
        template<typename R>
        class WhenAnyRangeState final : public WhenState<WhenAnyRangeState<R>>
        {
        public:
            using Result = Slot<RangeTaskValue<R>>;

            WhenAnyRangeState(std::stop_source& source, R&& tasks)
                : WhenState<WhenAnyRangeState>{ static_cast<size_t>(std::ranges::distance(tasks)) }
                , _source{ source }
                , _tasks{ std::move(tasks) }
            {
            }

            void start()
            {
                size_t index = 0;
                for (auto& task : _tasks)
                {
                    runWhenChild(*this, std::move(task), [this, index = index++](auto&& value)
                    {
                        this->complete(index, std::move(value));
                    });
                }
            }

            template<typename V>
            void complete(size_t, V&& value)
            {
                if (win())
                {
                    _result.emplace(std::forward<V>(value));
                }
            }

            void setException(std::exception_ptr exception) noexcept
            {
                if (win())
                {
                    WhenState<WhenAnyRangeState>::setException(std::move(exception));
                }
            }

            // nobody won (all stopped, or no tasks): the awaiting task is stopped
            bool parentStopped() const noexcept
            {
                return !_won;
            }

            Result result()
            {
                this->rethrowIfFailed();
                return std::move(*_result);
            }

        private:
            // the first task to complete wins and stops the others
            bool win() noexcept
            {
                if (_won.exchange(true))
                {
                    return false;
                }
                _source.request_stop();
                return true;
            }

            std::stop_source& _source;
            std::atomic<bool> _won = false;
            R _tasks;
            std::optional<Result> _result;
        };

        // the result of whenAny: the type itself if all tasks have the same, otherwise a variant
        template<typename... Ts>
        struct AnyResult
        {
            using type = std::variant<Slot<Ts>...>;
        };

        template<typename T, typename... Ts>
            requires (std::is_same_v<Slot<T>, Slot<Ts>> && ...)
        struct AnyResult<T, Ts...>
        {
            using type = Slot<T>;
        };

        template<typename... Ts>
        class WhenAnyState final : public WhenState<WhenAnyState<Ts...>>
        {
        public:
            using Result = AnyResult<Ts...>::type;

            WhenAnyState(std::stop_source& source, Task<Ts>&&... tasks)
                : WhenState<WhenAnyState>{ sizeof...(Ts) }
                , _source{ source }
                , _tasks{ std::move(tasks)... }
            {
            }

            void start()
            {
                startAll(std::index_sequence_for<Ts...>{});
            }

            template<size_t I, typename V>
            void complete(V&& value)
            {
                if (win())
                {
                    if constexpr (std::is_same_v<Result, std::variant<Slot<Ts>...>>)
                    {
                        _result.emplace(std::in_place_index<I>, std::forward<V>(value));
                    }
                    else
                    {
                        _result.emplace(std::forward<V>(value));
                    }
                }
            }

            void setException(std::exception_ptr exception) noexcept
            {
                if (win())
                {
                    WhenState<WhenAnyState>::setException(std::move(exception));
                }
            }

            // nobody won (all stopped): the awaiting task is stopped
            bool parentStopped() const noexcept
            {
                return !_won;
            }

            Result result()
            {
                this->rethrowIfFailed();
                return std::move(*_result);
            }

        private:
            // the first task to complete wins and stops the others
            bool win() noexcept
            {
                if (_won.exchange(true))
                {
                    return false;
                }
                _source.request_stop();
                return true;
            }

            template<size_t... Is>
            void startAll(std::index_sequence<Is...>)
            {
                (runWhenChild(*this, std::move(std::get<Is>(_tasks)), [this](auto&& value)
                {
                    this->template complete<Is>(std::move(value));
                }), ...);
            }

            std::stop_source& _source;
            std::atomic<bool> _won = false;
            std::tuple<Task<Ts>...> _tasks;
            std::optional<Result> _result;
        };
    }

    /// Runs the tasks concurrently and gives the tuple of their results (std::monostate
    /// for tasks without a result) once ALL of them are done. If one of them threw, the
    /// first exception is rethrown, and if one was stopped the awaiting task is stopped.
    /// The tasks need their own stop token (pass them the same `stop`).
    template<typename... Ts>
    Task<std::tuple<TaskDetail::Slot<Ts>...>> whenAll(std::stop_token, Task<Ts>... tasks)
    {
        using State = TaskDetail::WhenAllState<Ts...>;
        co_return co_await TaskDetail::WhenAwaiter<State>{ std::make_unique<State>(std::move(tasks)...) };
    }

    /// whenAll for any range of tasks (a container with iterators) only known at runtime, gives the
    /// results in the same order. The range is taken by value, move the container in.
    template<TaskDetail::TaskRange R>
    Task<std::vector<TaskDetail::Slot<TaskDetail::RangeTaskValue<R>>>> whenAll(std::stop_token, R tasks)
    {
        using State = TaskDetail::WhenAllRangeState<R>;
        co_return co_await TaskDetail::WhenAwaiter<State>{ std::make_unique<State>(std::move(tasks)) };
    }

    /// Runs the tasks concurrently and gives the result of the first one to complete,
    /// the type itself if they all have the same result type, otherwise a std::variant
    /// (tasks without a result give std::monostate). If it threw, its exception is rethrown.
    /// When it completes `source` is stopped, create the tasks with its token to cancel the
    /// other tasks, whenAny still waits for them to finish so they never outlive the caller.
    /// If every task is stopped the awaiting task is stopped.
    template<typename... Ts>
        requires (sizeof...(Ts) > 0)
    Task<typename TaskDetail::AnyResult<Ts...>::type> whenAny(std::stop_token, std::stop_source& source, Task<Ts>... tasks)
    {
        using State = TaskDetail::WhenAnyState<Ts...>;
        co_return co_await TaskDetail::WhenAwaiter<State>{ std::make_unique<State>(source, std::move(tasks)...) };
    }

    /// whenAny for any range of tasks (a container with iterators) with the same result type, gives the
    /// result of the first one to complete. The range is taken by value, move the container in.
    /// With no tasks the awaiting task is stopped, as when all of them are stopped.
    template<TaskDetail::TaskRange R>
    Task<TaskDetail::Slot<TaskDetail::RangeTaskValue<R>>> whenAny(std::stop_token, std::stop_source& source, R tasks)
    {
        using State = TaskDetail::WhenAnyRangeState<R>;
        co_return co_await TaskDetail::WhenAwaiter<State>{ std::make_unique<State>(source, std::move(tasks)) };
    }

    /// Start the task on the calling thread and block until it finishes.
    /// Returns its value (TaskStopped if it was stopped) or rethrows its exception.
    template<typename T>
    TaskOutcome<T> syncWait(Task<T>&& task)
    {
        std::promise<TaskOutcome<T>> promise;
        auto future = promise.get_future();
        TaskDetail::runRoot<T>(std::move(task), std::move(promise));
        return future.get();
    }

    /// Pumps `pump` on the calling thread while waiting, so work that has to
    /// resume on this thread (see ManualCallQueue) can make progress.
    template<typename T, typename Pump>
    TaskOutcome<T> syncWait(Task<T>&& task, Pump&& pump)
    {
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
    [[nodiscard]] std::future<TaskOutcome<T>> spawn(tf::Executor& executor, Task<T>&& task)
    {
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

        template<typename P = void>
        void await_suspend(std::coroutine_handle<P> handle)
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

        template<typename P = void>
        void await_suspend(std::coroutine_handle<P> handle)
        {
            auto promise = TaskDetail::promiseOf(handle);
            // `this` lives in the suspended coroutine frame until we resume it
            _executor.silent_async([this, handle, promise]()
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
                TaskDetail::resumeOnHome(handle, promise);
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

        template<typename P = void>
        void await_suspend(std::coroutine_handle<P> handle)
        {
            auto promise = TaskDetail::promiseOf(handle);
            auto& executor = _executor;
            // The taskflow may be destroyed as soon as the coroutine resumes, but taskflow only
            // lets go of it once the run's future is ready (that is after the on-finish callback).
            // So a job cooperatively waits for the future, then resumes the coroutine.
            auto future = std::make_shared<tf::Future<void>>(executor.run(_taskflow));
            executor.silent_async([&executor, future, handle, promise]()
            {
                executor.corun_until([&future]()
                {
                    return future->wait_for(std::chrono::seconds(0)) == std::future_status::ready;
                });
                TaskDetail::resumeOnHome(handle, promise);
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

    /// runs the calls on the workers of a tf::Executor
    class ExecutorCallQueue final : public ICallQueue
    {
    public:
        explicit ExecutorCallQueue(tf::Executor& executor) noexcept
            : _executor{ executor }
        {
        }

        void enqueueCall(std::function<void()> call) override
        {
            _executor.silent_async(std::move(call));
        }

    private:
        tf::Executor& _executor;
    };

    /// keeps the calls until `drain` is called, on the thread that has to run them
    /// (the main thread: the app update loop drains its main queue every frame)
    class ManualCallQueue final : public ICallQueue
    {
    public:
        void enqueueCall(std::function<void()> call) override
        {
            std::lock_guard lock{ _mutex };
            _calls.push_back(std::move(call));
        }

        /// runs the calls queued so far, returns how many
        size_t drain() noexcept
        {
            std::vector<std::function<void()>> calls;
            {
                std::lock_guard lock{ _mutex };
                calls.swap(_calls);
            }
            for (auto& call : calls)
            {
                call();
            }
            return calls.size();
        }

    private:
        std::mutex _mutex;
        std::vector<std::function<void()>> _calls;
    };

    /// co_await scheduleOn(queue) continues the coroutine from the queue (at the end of it:
    /// a way to yield). An empty queue continues inline.
    class [[nodiscard]] QueueAwaiter final
    {
    public:
        explicit QueueAwaiter(OptionalRef<ICallQueue> queue) noexcept
            : _queue{ queue }
        {
        }

        bool await_ready() const noexcept
        {
            return _queue.empty();
        }

        template<typename P = void>
        void await_suspend(std::coroutine_handle<P> handle)
        {
            auto promise = TaskDetail::promiseOf(handle);
            // continues from the queue, not at home: that is the point of scheduling on it
            _queue->enqueueCall([handle, promise]() { TaskDetail::resumeOnHome(handle, promise, false); });
        }

        void await_resume() const noexcept
        {
        }

    private:
        OptionalRef<ICallQueue> _queue;
    };

    [[nodiscard]] inline QueueAwaiter scheduleOn(OptionalRef<ICallQueue> queue) noexcept
    {
        return QueueAwaiter{ queue };
    }

    /// co_await runOnQueue(queue, fn) runs fn from the queue and continues the coroutine with
    /// fn's result (from the task's home queue), fn's exception is rethrown. runOnQueue takes an optional queue and runs
    /// fn inline without one (the overload for an OptionalRef).
    template<typename F>
    class [[nodiscard]] QueueCallAwaiter final
    {
    public:
        using Result = std::invoke_result_t<F&>;

        QueueCallAwaiter(OptionalRef<ICallQueue> queue, F&& func)
            : _queue{ queue }
            , _func{ std::move(func) }
        {
        }

        bool await_ready() const noexcept
        {
            return _queue.empty();
        }

        template<typename P = void>
        void await_suspend(std::coroutine_handle<P> handle)
        {
            auto promise = TaskDetail::promiseOf(handle);
            // `this` lives in the suspended coroutine frame until we resume it
            _queue->enqueueCall([this, handle, promise]()
            {
                run();
                TaskDetail::resumeOnHome(handle, promise);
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

        void run() noexcept
        {
            try
            {
                if constexpr (std::is_void_v<Result>)
                {
                    std::invoke(_func);
                }
                else
                {
                    _result.emplace(std::invoke(_func));
                }
            }
            catch (...)
            {
                _exception = std::current_exception();
            }
        }

        OptionalRef<ICallQueue> _queue;
        F _func;
        std::optional<Storage> _result;
        std::exception_ptr _exception;
    };

    template<typename F>
    [[nodiscard]] QueueCallAwaiter<std::decay_t<F>> runOnQueue(ICallQueue& queue, F&& func)
    {
        return QueueCallAwaiter<std::decay_t<F>>{ queue, std::decay_t<F>(std::forward<F>(func)) };
    }

    template<typename F>
    [[nodiscard]] QueueCallAwaiter<std::decay_t<F>> runOnQueue(OptionalRef<ICallQueue> queue, F&& func)
    {
        return QueueCallAwaiter<std::decay_t<F>>{ queue, std::decay_t<F>(std::forward<F>(func)) };
    }

    /// Starts the task on the calling thread and blocks until it finishes. The task goes
    /// back to the calling thread after each co_await (its home is a queue that is drained here),
    /// so what it runs on this thread, before and after waiting for others, stays on it.
    template<typename T>
    TaskOutcome<T> blockOn(Task<T>&& task)
    {
        ManualCallQueue home;
        task.setHomeQueue(home);
        return syncWait(std::move(task), [&home]() { home.drain(); });
    }
}
