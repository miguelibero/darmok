#pragma once

/*
 * Lazy, move-only coroutine Task<T> with Taskflow as the execution backend.
 *
 * Design follows [bottom-up coroutines in C++](https://forcedrift.github.io/roshaniruku/posts/bottom-up-coroutines-in-cpp/):
 *  - Task<T> owns its coroutine frame and is lazy (initial_suspend = suspend_always).
 *  - `co_await task` stores the awaiting coroutine as the continuation and
 *    transfers control to the child (symmetric transfer); the child's
 *    final_suspend transfers back to the continuation. No stack growth for
 *    chains of synchronous awaits.
 *  - Exceptions are captured in the promise and rethrown from await_resume.
 *
 * Running tasks:
 *  - syncWait(task) -> TaskOutcome<T>         start a task and block until done
 *  - blockOn(task) -> TaskOutcome<T>          same, going back to the calling thread after each co_await
 *  - co_await whenAll(stop, tasks...)         run tasks concurrently, get a tuple of the results
 *  - co_await whenAny(stop, source, tasks...) run tasks concurrently, get the first result
 *  - whenAll / whenAny also take any container of tasks (std::move it in), whenAll then gives
 *    a std::vector of the results in the same order
 *
 * Call queues (ICallQueue, a single enqueueCall method) hide where work runs: the main
 * thread (ManualCallQueue, drained by the update loop), an executor (ExecutorCallQueue)...
 *  - co_await scheduleOn(queue)               continue from the queue, and stay there until the next co_await
 *  - co_await runOnQueue(queue, fn)           run fn from the queue and get its result
 *  - both take an OptionalRef<ICallQueue> too: without a queue they just run inline
 *
 * Home queue: a root task can be given a queue with `task.setHomeQueue(queue)`, from the
 * thread that queue runs on (FrameCoroutine gives its tasks the main queue). The tasks it awaits
 * (whenAll and whenAny children included) inherit it, and after a co_await that finishes on another
 * thread (a child task, whenAll/whenAny, runOnQueue, asyncOn) the
 * task is resumed from its home queue, so its code keeps running on the home thread. Only
 * scheduleOn(queue) and scheduleOn(executor) leave it on the thread they schedule to.
 * Tasks without a home (syncWait, spawn) continue on whichever thread finishes the wait.
 *
 * Cancellation is cooperative and uses std::stop_token. Every Task coroutine takes a
 * std::stop_token as its first parameter (member functions and lambdas included),
 * anything else does not compile. Pass the token on to the tasks you await.
 *  - cancellation is not an exception: when a stopped task reaches a co_await it is
 *    never resumed (like unifex' unhandled_stopped): it, and every task awaiting it,
 *    completes as "stopped" and its frames are destroyed normally (RAII still runs).
 *    The tasks at the root see it: syncWait / spawn return TaskOutcome<T>, which is
 *    an error of type TaskStopped when the task was stopped.
 *  - a task that is awaited uses the stop token of the task awaiting it, whatever token it was
 *    created with (whenAll children too). The whenAny children use the token of its source,
 *    that is also stopped when the task awaiting whenAny is
 *  - the stop request is also checked when a task is resumed after a queue hop, a child
 *    task, whenAll/whenAny or asyncOn: a stopped task does not
 *    continue past those. Awaiters from elsewhere (like FrameCoroutine::nextFrame) resume
 *    it as they please, use `co_await stopPoint()` to check for a stop request there
 *  - exceptions are still propagated as exceptions
 *
 * TaskCompletionSource<T> (TaskCompletionSource<> when there is no result) is the producer
 * side of a task, with the same shape as the C# type:
 *  - getTask(stop) is its Task. It finishes when the source is completed. Call it again to
 *    wait from another task; every waiter gets a copy of the result, so T is copyable
 *    (hold a move-only result in a std::shared_ptr).
 *  - setResult / setException / setStopped complete it. Completing it again throws
 *    std::logic_error. trySetResult / trySetException / trySetStopped return false instead.
 *  - setStopped finishes the waiting tasks as stopped. It is not an exception, and the
 *    coroutine body does not continue.
 *  - setResult and setException resume those tasks on their home queue.
 *  - copies share the source. A source destroyed before it completes leaves its tasks waiting.
 *
 * Note: syncWait, blockOn and std::future::get block the calling thread, don't call
 * them from an executor worker that the awaited work depends on.
 */

#include <atomic>
#include <chrono>
#include <coroutine>
#include <cstddef>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <stop_token>
#include <thread>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/optional_ref.hpp>

namespace darmok
{
    class ICallQueue
    {
      public:
        virtual ~ICallQueue() = default;
        virtual void enqueueCall(std::function<void()> call) = 0;
    };

    template <typename T = void>
    class Task;

    struct TaskStopped final
    {
    };

    template <typename T>
    using TaskOutcome = expected<T, TaskStopped>;

    class DARMOK_EXPORT ScopedStopSource final
    {
      public:
        ScopedStopSource() = default;

        ScopedStopSource(const ScopedStopSource&) = delete;
        ScopedStopSource& operator=(const ScopedStopSource&) = delete;

        ScopedStopSource(ScopedStopSource&& other) noexcept;
        ScopedStopSource& operator=(ScopedStopSource&& other) noexcept;
        ~ScopedStopSource();

        [[nodiscard]] std::stop_token getToken() const noexcept;
        operator std::stop_token() const noexcept;

        bool requestStop() noexcept;
        [[nodiscard]] bool stopRequested() const noexcept;
        void reset() noexcept;

      private:
        std::stop_source _source;
    };

    [[nodiscard]] inline std::suspend_never stopPoint() noexcept
    {
        return {};
    }

    namespace TaskDetail
    {
        template <typename T>
        class TaskPromise;

        struct TaskFinalAwaiter final
        {
            [[nodiscard]] bool await_ready() const noexcept
            {
                return false;
            }

            template <typename Promise>
            [[nodiscard]] [[nodiscard]] [[nodiscard]] std::coroutine_handle<> await_suspend(std::coroutine_handle<Promise> handle) const noexcept
            {
                auto const& promise = handle.promise();
                if(auto continuation = promise.getContinuation())
                {
                    if(auto const parent = promise.getParent())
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

        template <typename Awaiter, typename Promise>
        class StopAwaiter final
        {
          public:
            StopAwaiter(Promise& promise, Awaiter&& awaiter)
                : _promise{promise}, _awaiter{std::move(awaiter)}
            {
            }

            bool await_ready()
            {
                return !_promise.stopRequested() && _awaiter.await_ready();
            }

            template <typename H>
            std::coroutine_handle<> await_suspend(H handle)
            {
                if(_promise.stopRequested())
                {
                    return _promise.unhandledStopped();
                }
                using Result = decltype(_awaiter.await_suspend(handle));
                if constexpr(std::is_void_v<Result>)
                {
                    _awaiter.await_suspend(handle);
                    return std::noop_coroutine();
                }
                else if constexpr(std::is_same_v<Result, bool>)
                {
                    return _awaiter.await_suspend(handle) ? std::noop_coroutine() : std::coroutine_handle<>{handle};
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

        class DARMOK_EXPORT TaskPromiseBase
        {
          public:
            TaskPromiseBase() = default;
            explicit TaskPromiseBase(std::stop_token token) noexcept;
            ~TaskPromiseBase() noexcept;

            // becomes false when the coroutine frame is destroyed, deferred resumes
            // (queues, executors) check it so they do not touch a destroyed frame
            std::shared_ptr<std::atomic<bool>> getAlive() const;

            std::suspend_always initial_suspend() const noexcept
            {
                return {};
            }

            TaskFinalAwaiter final_suspend() const noexcept
            {
                return {};
            }

            void unhandled_exception() noexcept;

            const std::stop_token& getStopToken() const noexcept;
            bool stopRequested() const noexcept;
            bool stopped() const noexcept;

            std::coroutine_handle<> unhandledStopped() noexcept;

            void setHome(ICallQueue& queue) noexcept;
            void inheritHome(const TaskPromiseBase& other) noexcept;
            // the tasks that are awaited (also by whenAll and whenAny) use the token of the
            // task that awaits them, whatever token they were created with
            void setStopToken(std::stop_token token) noexcept;
            OptionalRef<TaskPromiseBase> getParent() const noexcept;

            std::coroutine_handle<> continueWith(std::coroutine_handle<> handle, bool goHome) noexcept;

            template <typename U>
            Task<U>&& await_transform(Task<U>&& task) noexcept
            {
                return std::move(task);
            }

            template <typename A>
            auto await_transform(A&& awaiter)
            {
                return StopAwaiter<std::remove_cvref_t<A>, TaskPromiseBase>{*this, std::forward<A>(awaiter)};
            }

            void setContinuation(std::coroutine_handle<> continuation, OptionalRef<TaskPromiseBase> parent) noexcept;
            std::coroutine_handle<> getContinuation() const noexcept;

            void rethrowIfFailed() const;

          private:
            std::coroutine_handle<> _continuation;
            OptionalRef<TaskPromiseBase> _parent;
            OptionalRef<ICallQueue> _home;
            std::thread::id _homeThread;
            std::atomic<bool> _stopped = false;
            std::exception_ptr _exception;
            std::stop_token _stopToken;
            mutable std::shared_ptr<std::atomic<bool>> _alive;
        };

        template <typename T>
        class TaskPromise final : public TaskPromiseBase
        {
            static_assert(!std::is_reference_v<T>, "Task<T&> is not supported");

          public:
            template <typename... A>
            explicit TaskPromise(std::stop_token stop, A&&... /*unused*/) noexcept
                : TaskPromiseBase{std::move(stop)}
            {
            }

            template <typename Self, typename... A>
                requires(!std::is_same_v<std::remove_cvref_t<Self>, std::stop_token>)
            TaskPromise(Self&& /*unused*/, std::stop_token stop, A&&... /*unused*/) noexcept
                : TaskPromiseBase{std::move(stop)}
            {
            }

            TaskPromise() = default;

            Task<T> get_return_object() noexcept;

            template <typename U = T>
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

        template <>
        class TaskPromise<void> final : public TaskPromiseBase
        {
          public:
            template <typename... A>
            explicit TaskPromise(std::stop_token stop, A&&... /*unused*/) noexcept
                : TaskPromiseBase{std::move(stop)}
            {
            }

            template <typename Self, typename... A>
                requires(!std::is_same_v<std::remove_cvref_t<Self>, std::stop_token>)
            TaskPromise(Self&& /*unused*/, std::stop_token stop, A&&... /*unused*/) noexcept
                : TaskPromiseBase{std::move(stop)}
            {
            }

            TaskPromise() = default;

            Task<void> get_return_object() noexcept;

            void return_void() noexcept
            {
            }

            void takeValue() const
            {
                rethrowIfFailed();
            }
        };

        template <typename T>
        class TaskAwaiter final
        {
          public:
            using Handle = std::coroutine_handle<TaskPromise<T>>;

            explicit TaskAwaiter(Task<T>&& task) noexcept
                : _task{std::move(task)}
            {
            }

            [[nodiscard]] bool await_ready() const noexcept
            {
                return !_task.valid() || _task.done();
            }

            template <typename P>
            std::coroutine_handle<> await_suspend(std::coroutine_handle<P> parent) noexcept
            {
                static_assert(std::is_base_of_v<TaskPromiseBase, P>, "a Task can only be awaited from another Task, use syncWait or spawn");
                auto& parentPromise = parent.promise();
                auto& childPromise = _task.getHandle().promise();
                if(parentPromise.stopRequested())
                {
                    return parentPromise.unhandledStopped();
                }
                childPromise.setContinuation(parent, parentPromise);
                childPromise.setStopToken(parentPromise.getStopToken());
                if(childPromise.stopRequested())
                {
                    return childPromise.unhandledStopped();
                }
                return _task.getHandle();
            }

            T await_resume()
            {
                if(!_task.valid())
                {
                    throw std::logic_error{"awaiting an empty Task"};
                }
                return _task.getHandle().promise().takeValue();
            }

          private:
            Task<T> _task;
        };
    } // namespace TaskDetail

    template <typename T>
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
            : _handle{std::exchange(other._handle, {})}
        {
        }

        Task& operator=(Task&& other) noexcept
        {
            if(this != &other)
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

        [[nodiscard]] bool stopped() const noexcept
        {
            return _handle && _handle.promise().stopped();
        }

        [[nodiscard]] Handle getHandle() const noexcept
        {
            return _handle;
        }

        void setHomeQueue(ICallQueue& queue) noexcept
        {
            if(_handle)
            {
                _handle.promise().setHome(queue);
            }
        }

        auto operator co_await() && noexcept
        {
            return TaskDetail::TaskAwaiter<T>{std::move(*this)};
        }

      private:
        friend class TaskDetail::TaskPromise<T>;

        explicit Task(Handle handle) noexcept
            : _handle{handle}
        {
        }

        void reset() noexcept
        {
            if(_handle)
            {
                _handle.destroy();
                _handle = {};
            }
        }

        Handle _handle;
    };

    namespace TaskDetail
    {
        template <typename T>
        Task<T> TaskPromise<T>::get_return_object() noexcept
        {
            return Task<T>{std::coroutine_handle<TaskPromise<T>>::from_promise(*this)};
        }

        inline Task<void> TaskPromise<void>::get_return_object() noexcept
        {
            return Task<void>{std::coroutine_handle<TaskPromise<void>>::from_promise(*this)};
        }

        struct TaskRoot final
        {
            struct promise_type
            {
                [[nodiscard]] TaskRoot get_return_object() const noexcept
                {
                    return {};
                }
                [[nodiscard]] std::suspend_never initial_suspend() const noexcept
                {
                    return {};
                }
                [[nodiscard]] std::suspend_never final_suspend() const noexcept
                {
                    return {};
                }
                void return_void() const noexcept
                {
                }
                void unhandled_exception() const noexcept
                {
                    std::terminate();
                }
            };
        };

        template <typename P>
        OptionalRef<TaskPromiseBase> promiseOf(std::coroutine_handle<P> handle) noexcept
        {
            if constexpr(std::is_base_of_v<TaskPromiseBase, P>)
            {
                return OptionalRef<TaskPromiseBase>{handle.promise()};
            }
            else
            {
                return nullptr;
            }
        }

        DARMOK_EXPORT void resumeOnHome(std::coroutine_handle<> handle, OptionalRef<TaskPromiseBase> promise, bool goHome = true) noexcept;

        struct ResumeTarget final
        {
            std::coroutine_handle<> handle;
            OptionalRef<TaskPromiseBase> promise;
            std::shared_ptr<std::atomic<bool>> alive;

            template <typename P>
            static ResumeTarget of(std::coroutine_handle<P> handle)
            {
                auto const promise = promiseOf(handle);
                return ResumeTarget{handle, promise, promise ? promise->getAlive() : nullptr};
            }

            [[nodiscard]] bool isAlive() const noexcept
            {
                return !alive || alive->load();
            }

            void resume(bool goHome = true) const noexcept
            {
                if(isAlive())
                {
                    resumeOnHome(handle, promise, goHome);
                }
            }
        };

        // shared completion state for TaskCompletionSource. The result itself lives in TaskCompletionState<T>.
        class DARMOK_EXPORT TaskCompletionCore
        {
          public:
            enum class CompletionType
            {
                Empty,
                Result,
                Exception,
                Stopped,
            };

            enum class ParkType
            {
                Suspended,
                Ready,
                Stopped,
            };

            TaskCompletionCore() noexcept;
            ~TaskCompletionCore();

            TaskCompletionCore(const TaskCompletionCore&) = delete;
            TaskCompletionCore& operator=(const TaskCompletionCore&) = delete;

            [[nodiscard]] ParkType park(ResumeTarget waiter);
            // nullopt when the source was already completed. publish runs under the lock, before waiters are taken.
            [[nodiscard]] std::optional<std::vector<ResumeTarget>> complete(CompletionType completionType, std::exception_ptr exception, void (*publish)(void*), void* context);
            void wake(std::vector<ResumeTarget> waiters, CompletionType completionType) noexcept;

            template <typename F>
            decltype(auto) withLock(F&& func) const
            {
                std::scoped_lock const lock{_mutex};
                return std::forward<F>(func)();
            }

            // read while withLock is held
            [[nodiscard]] CompletionType completionType() const noexcept
            {
                return _completionType;
            }

            [[nodiscard]] std::exception_ptr exception() const noexcept
            {
                return _exception;
            }

          private:
            mutable std::mutex _mutex;
            CompletionType _completionType = CompletionType::Empty;
            std::exception_ptr _exception;
            std::vector<ResumeTarget> _waiters;
        };

        template <typename T>
        struct TaskCompletionState final : TaskCompletionCore
        {
            using Storage = std::conditional_t<std::is_void_v<T>, std::monostate, T>;
            std::optional<Storage> value;
        };

        template <typename T>
        class RootAwaiter final
        {
          public:
            explicit RootAwaiter(Task<T>&& task) noexcept
                : _task{std::move(task)}
            {
            }

            [[nodiscard]] bool await_ready() const noexcept
            {
                return !_task.valid();
            }

            std::coroutine_handle<> await_suspend(std::coroutine_handle<> continuation) noexcept
            {
                auto& promise = _task.getHandle().promise();
                promise.setContinuation(continuation, nullptr);
                if(promise.stopRequested())
                {
                    return promise.unhandledStopped();
                }
                return _task.getHandle();
            }

            TaskOutcome<T> await_resume()
            {
                if(!_task.valid())
                {
                    throw std::logic_error{"awaiting an empty Task"};
                }
                auto& promise = _task.getHandle().promise();
                if(promise.stopped())
                {
                    return unexpected<TaskStopped>{TaskStopped{}};
                }
                if constexpr(std::is_void_v<T>)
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

        template <typename T>
        TaskRoot runRoot(Task<T> task, std::promise<TaskOutcome<T>> promise)
        {
            try
            {
                promise.set_value(co_await RootAwaiter<T>{std::move(task)});
            }
            catch(...)
            {
                promise.set_exception(std::current_exception());
            }
        }
    } // namespace TaskDetail

    namespace TaskDetail
    {
        template <typename T>
        using Slot = std::conditional_t<std::is_void_v<T>, std::monostate, T>;

        template <typename T>
        Slot<T> takeSlot(TaskOutcome<T>&& outcome)
        {
            if constexpr(std::is_void_v<T>)
            {
                return std::monostate{};
            }
            else
            {
                return std::move(outcome).value();
            }
        }

        template <typename Derived>
        class WhenState
        {
          public:
            explicit WhenState(size_t count) noexcept
                : _pending{count + 1}
            {
            }

            template <typename P>
            std::coroutine_handle<> suspend(std::coroutine_handle<P> parent)
            {
                static_assert(std::is_base_of_v<TaskPromiseBase, P>, "whenAll and whenAny can only be awaited from a Task");
                _parent = parent;
                _promise = parent.promise();
                static_cast<Derived*>(this)->start();
                if(_pending.fetch_sub(1, std::memory_order_acq_rel) == 1)
                {
                    return resumeTarget();
                }
                return std::noop_coroutine();
            }

            void childDone() noexcept
            {
                if(_pending.fetch_sub(1, std::memory_order_acq_rel) == 1)
                {
                    resumeTarget().resume();
                }
            }

            void setException(const std::exception_ptr& exception) noexcept
            {
                if(!_hasException.exchange(true))
                {
                    _exception = std::move(exception);
                }
            }

            void rethrowIfFailed() const
            {
                if(_exception)
                {
                    std::rethrow_exception(_exception);
                }
            }

            void markStopped() noexcept
            {
                _anyStopped = true;
            }

            OptionalRef<TaskPromiseBase> getPromise() const noexcept
            {
                return _promise;
            }

            std::stop_token childStopToken() const noexcept
            {
                return _promise->getStopToken();
            }

            void linkSource(std::stop_source& source)
            {
                _sourceLink.emplace(_promise->getStopToken(), [&source]
                {
                    source.request_stop();
                });
            }

          protected:
            std::atomic<bool> _anyStopped = false;
            std::atomic<bool> _hasException = false;
            std::exception_ptr _exception;

          private:
            std::coroutine_handle<> resumeTarget() noexcept
            {
                if(!_promise)
                {
                    return _parent;
                }
                return static_cast<Derived*>(this)->parentStopped() ? _promise->unhandledStopped() : _promise->continueWith(_parent, true);
            }

            std::atomic<size_t> _pending;
            std::coroutine_handle<> _parent;
            OptionalRef<TaskPromiseBase> _promise;
            std::optional<std::stop_callback<std::function<void()>>> _sourceLink;
        };

        template <typename State>
        class WhenAwaiter final
        {
          public:
            explicit WhenAwaiter(std::unique_ptr<State> state) noexcept
                : _state{std::move(state)}
            {
            }

            [[nodiscard]] bool await_ready() const noexcept
            {
                return false;
            }

            template <typename P>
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

        template <typename State, typename T, typename Complete>
        TaskRoot runWhenChild(State& state, Task<T> task, Complete complete)
        {
            if(auto const promise = state.getPromise(); promise && task.valid())
            {
                auto& childPromise = task.getHandle().promise();
                childPromise.inheritHome(*promise);
                childPromise.setStopToken(state.childStopToken());
            }
            try
            {
                auto outcome = co_await RootAwaiter<T>{std::move(task)};
                if(outcome)
                {
                    complete(takeSlot<T>(std::move(outcome)));
                }
                else
                {
                    state.markStopped();
                }
            }
            catch(...)
            {
                state.setException(std::current_exception());
            }
            state.childDone();
        }

        template <typename>
        struct TaskValue;

        template <typename T>
        struct TaskValue<Task<T>>
        {
            using type = T;
        };

        template <typename R>
        concept TaskRange = std::ranges::forward_range<R> && requires { typename TaskValue<std::ranges::range_value_t<R>>::type; };

        template <typename R>
        using RangeTaskValue = TaskValue<std::ranges::range_value_t<R>>::type;

        template <typename R>
        class WhenAllRangeState final : public WhenState<WhenAllRangeState<R>>
        {
          public:
            using Value = RangeTaskValue<R>;

            explicit WhenAllRangeState(R&& tasks)
                : WhenState<WhenAllRangeState>{static_cast<size_t>(std::ranges::distance(tasks))}, _tasks{std::move(tasks)}, _results(static_cast<size_t>(std::ranges::distance(_tasks)))
            {
            }

            void start()
            {
                size_t index = 0;
                for(auto& task : _tasks)
                {
                    runWhenChild(*this, std::move(task), [this, i = index++](auto&& value)
                    {
                        this->complete(i, std::move(value));
                    });
                }
            }

            template <typename V>
            void complete(size_t index, V&& value)
            {
                _results[index].emplace(std::forward<V>(value));
            }

            [[nodiscard]] bool parentStopped() const noexcept
            {
                return this->_anyStopped && !this->_hasException;
            }

            std::vector<Slot<Value>> result()
            {
                this->rethrowIfFailed();
                std::vector<Slot<Value>> results;
                results.reserve(_results.size());
                for(auto& result : _results)
                {
                    results.push_back(std::move(*result));
                }
                return results;
            }

          private:
            R _tasks;
            std::vector<std::optional<Slot<Value>>> _results;
        };

        template <typename... Ts>
        class WhenAllState final : public WhenState<WhenAllState<Ts...>>
        {
          public:
            using Results = std::tuple<Slot<Ts>...>;

            explicit WhenAllState(Task<Ts>&&... tasks)
                : WhenState<WhenAllState>{sizeof...(Ts)}, _tasks{std::move(tasks)...}
            {
            }

            void start()
            {
                startAll(std::index_sequence_for<Ts...>{});
            }

            template <size_t I, typename V>
            void complete(V&& value)
            {
                std::get<I>(_results).emplace(std::forward<V>(value));
            }

            [[nodiscard]] bool parentStopped() const noexcept
            {
                return this->_anyStopped && !this->_hasException;
            }

            Results result()
            {
                this->rethrowIfFailed();
                return takeResults(std::index_sequence_for<Ts...>{});
            }

          private:
            template <size_t... Is>
            void startAll(std::index_sequence<Is...> /*unused*/)
            {
                (runWhenChild(*this, std::move(std::get<Is>(_tasks)), [this](auto&& value)
                {
                    this->template complete<Is>(std::move(value));
                }),
                 ...);
            }

            template <size_t... Is>
            Results takeResults(std::index_sequence<Is...> /*unused*/)
            {
                return Results{std::move(*std::get<Is>(_results))...};
            }

            std::tuple<Task<Ts>...> _tasks;
            std::tuple<std::optional<Slot<Ts>>...> _results;
        };

        template <typename R>
        class WhenAnyRangeState final : public WhenState<WhenAnyRangeState<R>>
        {
          public:
            using Result = Slot<RangeTaskValue<R>>;

            WhenAnyRangeState(std::stop_source& source, R&& tasks)
                : WhenState<WhenAnyRangeState>{static_cast<size_t>(std::ranges::distance(tasks))}, _source{source}, _tasks{std::move(tasks)}
            {
            }

            std::stop_token childStopToken() const noexcept
            {
                return _source.get_token();
            }

            void start()
            {
                this->linkSource(_source);
                size_t index = 0;
                for(auto& task : _tasks)
                {
                    runWhenChild(*this, std::move(task), [this, i = index++](auto&& value)
                    {
                        this->complete(i, std::move(value));
                    });
                }
            }

            template <typename V>
            void complete(size_t /*unused*/, V&& value)
            {
                if(win())
                {
                    _result.emplace(std::forward<V>(value));
                }
            }

            void setException(std::exception_ptr exception) noexcept
            {
                if(win())
                {
                    WhenState<WhenAnyRangeState>::setException(std::move(exception));
                }
            }

            bool parentStopped() const noexcept
            {
                return !_won;
            }

            Result result()
            {
                this->rethrowIfFailed();
                if(!_result)
                {
                    throw std::logic_error{"whenAny without a result"};
                }
                return std::move(*_result);
            }

          private:
            bool win() noexcept
            {
                if(_won.exchange(true))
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

        template <typename... Ts>
        struct AnyResult
        {
            using type = std::variant<Slot<Ts>...>;
        };

        template <typename T, typename... Ts>
            requires(std::is_same_v<Slot<T>, Slot<Ts>> && ...)
        struct AnyResult<T, Ts...>
        {
            using type = Slot<T>;
        };

        template <typename... Ts>
        class WhenAnyState final : public WhenState<WhenAnyState<Ts...>>
        {
          public:
            using Result = AnyResult<Ts...>::type;

            WhenAnyState(std::stop_source& source, Task<Ts>&&... tasks)
                : WhenState<WhenAnyState>{sizeof...(Ts)}, _source{source}, _tasks{std::move(tasks)...}
            {
            }

            void start()
            {
                this->linkSource(_source);
                startAll(std::index_sequence_for<Ts...>{});
            }

            std::stop_token childStopToken() const noexcept
            {
                return _source.get_token();
            }

            template <size_t I, typename V>
            void complete(V&& value)
            {
                if(win())
                {
                    if constexpr(std::is_same_v<Result, std::variant<Slot<Ts>...>>)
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
                if(win())
                {
                    WhenState<WhenAnyState>::setException(std::move(exception));
                }
            }

            bool parentStopped() const noexcept
            {
                return !_won;
            }

            Result result()
            {
                this->rethrowIfFailed();
                if(!_result)
                {
                    throw std::logic_error{"whenAny without a result"};
                }
                return std::move(*_result);
            }

          private:
            bool win() noexcept
            {
                if(_won.exchange(true))
                {
                    return false;
                }
                _source.request_stop();
                return true;
            }

            template <size_t... Is>
            void startAll(std::index_sequence<Is...> /*unused*/)
            {
                (runWhenChild(*this, std::move(std::get<Is>(_tasks)), [this](auto&& value)
                {
                    this->template complete<Is>(std::move(value));
                }),
                 ...);
            }

            std::stop_source& _source;
            std::atomic<bool> _won = false;
            std::tuple<Task<Ts>...> _tasks;
            std::optional<Result> _result;
        };
    } // namespace TaskDetail

    template <typename... Ts>
    Task<std::tuple<TaskDetail::Slot<Ts>...>> whenAll(std::stop_token /*unused*/, Task<Ts>... tasks)
    {
        using State = TaskDetail::WhenAllState<Ts...>;
        co_return co_await TaskDetail::WhenAwaiter<State>{std::make_unique<State>(std::move(tasks)...)};
    }

    template <TaskDetail::TaskRange R>
    Task<std::vector<TaskDetail::Slot<TaskDetail::RangeTaskValue<R>>>> whenAll(std::stop_token /*unused*/, R tasks)
    {
        using State = TaskDetail::WhenAllRangeState<R>;
        co_return co_await TaskDetail::WhenAwaiter<State>{std::make_unique<State>(std::move(tasks))};
    }

    template <typename... Ts>
        requires(sizeof...(Ts) > 0)
    Task<typename TaskDetail::AnyResult<Ts...>::type> whenAny(std::stop_token /*unused*/, std::stop_source& source, Task<Ts>... tasks)
    {
        using State = TaskDetail::WhenAnyState<Ts...>;
        co_return co_await TaskDetail::WhenAwaiter<State>{std::make_unique<State>(source, std::move(tasks)...)};
    }

    template <TaskDetail::TaskRange R>
    Task<TaskDetail::Slot<TaskDetail::RangeTaskValue<R>>> whenAny(std::stop_token /*unused*/, std::stop_source& source, R tasks)
    {
        using State = TaskDetail::WhenAnyRangeState<R>;
        co_return co_await TaskDetail::WhenAwaiter<State>{std::make_unique<State>(source, std::move(tasks))};
    }

    template <typename T>
    TaskOutcome<T> syncWait(Task<T>&& task)
    {
        std::promise<TaskOutcome<T>> promise;
        auto future = promise.get_future();
        TaskDetail::runRoot<T>(std::move(task), std::move(promise));
        return future.get();
    }

    template <typename T>
    [[nodiscard]] std::future<TaskOutcome<T>> spawn(Task<T>&& task)
    {
        std::promise<TaskOutcome<T>> promise;
        auto future = promise.get_future();
        TaskDetail::runRoot<T>(std::move(task), std::move(promise));
        return future;
    }

    template <typename T, typename Pump>
    TaskOutcome<T> syncWait(Task<T>&& task, Pump&& pump)
    {
        std::promise<TaskOutcome<T>> promise;
        auto future = promise.get_future();
        TaskDetail::runRoot<T>(std::move(task), std::move(promise));
        while(future.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        {
            pump();
            future.wait_for(std::chrono::milliseconds(1));
        }
        return future.get();
    }

    class DARMOK_EXPORT ManualCallQueue final : public ICallQueue
    {
      public:
        void enqueueCall(std::function<void()> call) override;

        size_t drain() noexcept;

      private:
        std::mutex _mutex;
        std::vector<std::function<void()>> _calls;
    };

    class [[nodiscard]] QueueAwaiter final
    {
      public:
        explicit QueueAwaiter(OptionalRef<ICallQueue> queue) noexcept
            : _queue{std::move(queue)}
        {
        }

        [[nodiscard]] bool await_ready() const noexcept
        {
            return _queue.empty();
        }

        template <typename P = void>
        void await_suspend(std::coroutine_handle<P> handle)
        {
            auto const target = TaskDetail::ResumeTarget::of(handle);
            _queue->enqueueCall([target]
            {
                target.resume(false);
            });
        }

        void await_resume() const noexcept
        {
        }

      private:
        OptionalRef<ICallQueue> _queue;
    };

    [[nodiscard]] inline QueueAwaiter scheduleOn(OptionalRef<ICallQueue> queue) noexcept
    {
        return QueueAwaiter{queue};
    }

    template <typename F>
    class [[nodiscard]] QueueCallAwaiter final
    {
      public:
        using Result = std::invoke_result_t<F&>;

        QueueCallAwaiter(OptionalRef<ICallQueue> queue, F&& func)
            : _queue{std::move(queue)}, _func{std::move(func)}
        {
        }

        [[nodiscard]] bool await_ready() const noexcept
        {
            return _queue.empty();
        }

        template <typename P = void>
        void await_suspend(std::coroutine_handle<P> handle)
        {
            auto const target = TaskDetail::ResumeTarget::of(handle);
            _queue->enqueueCall([this, target]
            {
                if(!target.isAlive())
                {
                    return;
                }
                run();
                target.resume();
            });
        }

        Result await_resume()
        {
            if(_queue.empty())
            {
                run();
            }

            if(_exception)
            {
                std::rethrow_exception(_exception);
            }
            if constexpr(!std::is_void_v<Result>)
            {
                if(_result)
                {
                    return std::move(*_result);
                }
                return {};
            }
        }

      private:
        struct Empty
        {
        };
        using Storage = std::conditional_t<std::is_void_v<Result>, Empty, Result>;

        void run() noexcept
        {
            try
            {
                if constexpr(std::is_void_v<Result>)
                {
                    std::invoke(_func);
                }
                else
                {
                    _result.emplace(std::invoke(_func));
                }
            }
            catch(...)
            {
                _exception = std::current_exception();
            }
        }

        OptionalRef<ICallQueue> _queue;
        F _func;
        std::optional<Storage> _result;
        std::exception_ptr _exception;
    };

    template <typename F>
    [[nodiscard]] QueueCallAwaiter<std::decay_t<F>> runOnQueue(ICallQueue& queue, F&& func)
    {
        return QueueCallAwaiter<std::decay_t<F>>{queue, std::decay_t<F>(std::forward<F>(func))};
    }

    template <typename F>
    [[nodiscard]] QueueCallAwaiter<std::decay_t<F>> runOnQueue(OptionalRef<ICallQueue> queue, F&& func)
    {
        return QueueCallAwaiter<std::decay_t<F>>{queue, std::decay_t<F>(std::forward<F>(func))};
    }

    template <typename T>
    TaskOutcome<T> blockOn(Task<T>&& task)
    {
        ManualCallQueue home;
        task.setHomeQueue(home);
        return syncWait(std::move(task), [&home]
        {
            home.drain();
        });
    }

    // C# TaskCompletionSource. Copies share one source; a moved-from source is empty.
    template <typename T = void>
    class TaskCompletionSource final
    {
        static_assert(std::is_void_v<T> || std::is_copy_constructible_v<T>, "TaskCompletionSource<T> copies the result to every waiter; wrap a move-only T in std::shared_ptr");

      public:
        TaskCompletionSource()
            : _state{std::make_shared<TaskDetail::TaskCompletionState<T>>()}
        {
        }

        [[nodiscard]] Task<T> getTask(std::stop_token stop) const;

        void setResult()
            requires(std::is_void_v<T>)
        {
            rejectIfCompleted(trySetResult());
        }

        template <typename U = T>
            requires(!std::is_void_v<T> && std::is_constructible_v<T, U>)
        void setResult(U&& result)
        {
            rejectIfCompleted(trySetResult(std::forward<U>(result)));
        }

        [[nodiscard]] bool trySetResult()
            requires(std::is_void_v<T>)
        {
            return finish(TaskDetail::TaskCompletionCore::CompletionType::Result, nullptr, nullptr, nullptr);
        }

        template <typename U = T>
            requires(!std::is_void_v<T> && std::is_constructible_v<T, U>)
        [[nodiscard]] bool trySetResult(U&& result)
        {
            ensure();
            struct Pending final
            {
                TaskDetail::TaskCompletionState<T>* state;
                T result;
            };
            Pending pending{_state.get(), T{std::forward<U>(result)}};
            auto const publish = [](void* pointer)
            {
                auto& pending = *static_cast<Pending*>(pointer);
                pending.state->value.emplace(std::move(pending.result));
            };
            return finish(TaskDetail::TaskCompletionCore::CompletionType::Result, nullptr, publish, &pending);
        }

        void setException(std::exception_ptr exception)
        {
            rejectIfCompleted(trySetException(std::move(exception)));
        }

        [[nodiscard]] bool trySetException(std::exception_ptr exception)
        {
            if(!exception)
            {
                throw std::logic_error{"TaskCompletionSource exception is empty"};
            }
            return finish(TaskDetail::TaskCompletionCore::CompletionType::Exception, std::move(exception), nullptr, nullptr);
        }

        void setStopped()
        {
            rejectIfCompleted(trySetStopped());
        }

        [[nodiscard]] bool trySetStopped()
        {
            return finish(TaskDetail::TaskCompletionCore::CompletionType::Stopped, nullptr, nullptr, nullptr);
        }

      private:
        class Awaiter final
        {
          public:
            explicit Awaiter(std::shared_ptr<TaskDetail::TaskCompletionState<T>> state) noexcept
                : _state{std::move(state)}
            {
            }

            [[nodiscard]] bool await_ready() const noexcept
            {
                return false;
            }

            template <typename P>
            std::coroutine_handle<> await_suspend(std::coroutine_handle<P> handle)
            {
                static_assert(std::is_base_of_v<TaskDetail::TaskPromiseBase, P>, "a TaskCompletionSource task can only be awaited from another Task, use syncWait or spawn");
                using ParkType = TaskDetail::TaskCompletionCore::ParkType;
                switch(_state->park(TaskDetail::ResumeTarget::of(handle)))
                {
                case ParkType::Suspended:
                    return std::noop_coroutine();
                case ParkType::Stopped:
                    return handle.promise().unhandledStopped();
                case ParkType::Ready:
                    return handle;
                }
                return std::noop_coroutine();
            }

            using Resume = std::conditional_t<std::is_void_v<T>, void, T>;

            Resume await_resume()
            {
                std::exception_ptr exception;
                std::optional<std::conditional_t<std::is_void_v<T>, std::monostate, T>> value;
                _state->withLock([&]()
                {
                    exception = _state->exception();
                    if constexpr(!std::is_void_v<T>)
                    {
                        value = _state->value;
                    }
                });
                if(exception)
                {
                    std::rethrow_exception(exception);
                }
                if constexpr(!std::is_void_v<T>)
                {
                    if(!value)
                    {
                        throw std::logic_error{"TaskCompletionSource has no result"};
                    }
                    return std::move(*value);
                }
            }

          private:
            std::shared_ptr<TaskDetail::TaskCompletionState<T>> _state;
        };

        void ensure() const
        {
            if(!_state)
            {
                throw std::logic_error{"TaskCompletionSource is empty"};
            }
        }

        static void rejectIfCompleted(bool accepted)
        {
            if(!accepted)
            {
                throw std::logic_error{"TaskCompletionSource is already completed"};
            }
        }

        [[nodiscard]] bool finish(TaskDetail::TaskCompletionCore::CompletionType completionType, std::exception_ptr exception, void (*publish)(void*), void* context)
        {
            ensure();
            auto waiters = _state->complete(completionType, std::move(exception), publish, context);
            if(!waiters)
            {
                return false;
            }
            _state->wake(std::move(*waiters), completionType);
            return true;
        }

        [[nodiscard]] static Task<T> wait(std::stop_token stop, std::shared_ptr<TaskDetail::TaskCompletionState<T>> state);

        std::shared_ptr<TaskDetail::TaskCompletionState<T>> _state;
    };

    template <typename T>
    Task<T> TaskCompletionSource<T>::getTask(std::stop_token stop) const
    {
        ensure();
        return wait(std::move(stop), _state);
    }

    template <typename T>
    Task<T> TaskCompletionSource<T>::wait(std::stop_token, std::shared_ptr<TaskDetail::TaskCompletionState<T>> state)
    {
        if constexpr(std::is_void_v<T>)
        {
            co_await Awaiter{std::move(state)};
            co_return;
        }
        else
        {
            co_return co_await Awaiter{std::move(state)};
        }
    }

    template <typename Arg>
    class AsyncObserver final
    {
      public:
        [[nodiscard]] bool isPending(const Arg& arg) const
        {
            std::scoped_lock const lock{_mutex};
            return _waiters.contains(arg);
        }

        class WaitAwaiter final
        {
          public:
            WaitAwaiter(AsyncObserver& observer, Arg arg)
                : _observer{observer}, _arg{std::move(arg)}
            {
            }

            [[nodiscard]] bool await_ready() const
            {
                return !_observer.isPending(_arg);
            }

            template <typename P>
            bool await_suspend(std::coroutine_handle<P> handle)
            {
                std::scoped_lock const lock{_observer._mutex};
                auto const itr = _observer._waiters.find(_arg);
                if(itr == _observer._waiters.end())
                {
                    return false;
                }
                itr->second.push_back(TaskDetail::ResumeTarget::of(handle));
                return true;
            }

            void await_resume() const noexcept
            {
            }

          private:
            AsyncObserver& _observer;
            Arg _arg;
        };

        [[nodiscard]] WaitAwaiter wait(const Arg& arg)
        {
            return WaitAwaiter{*this, arg};
        }

        class Scope final
        {
          public:
            Scope(AsyncObserver& loads, Arg arg)
                : _loads{loads}, _arg{std::move(arg)}
            {
                std::scoped_lock const lock{_loads._mutex};
                _owner = _loads._waiters.emplace(_arg, Waiters{}).second;
            }

            Scope(const Scope&) = delete;
            Scope& operator=(const Scope&) = delete;

            ~Scope()
            {
                if(!_owner)
                {
                    return;
                }
                Waiters waiters;
                {
                    std::scoped_lock const lock{_loads._mutex};
                    auto const itr = _loads._waiters.find(_arg);
                    if(itr == _loads._waiters.end())
                    {
                        return;
                    }
                    waiters = std::move(itr->second);
                    _loads._waiters.erase(itr);
                }
                for(auto const& target : waiters)
                {
                    target.resume();
                }
            }

          private:
            AsyncObserver& _loads;
            Arg _arg;
            bool _owner = false;
        };

        [[nodiscard]] Scope start(const Arg& arg)
        {
            return Scope{*this, arg};
        }

      private:
        using Waiters = std::vector<TaskDetail::ResumeTarget>;
        mutable std::mutex _mutex;
        std::unordered_map<Arg, Waiters> _waiters;
    };
} // namespace darmok
