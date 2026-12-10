#pragma once

/*
 * Taskflow backend for the tasks of <darmok/task.hpp>: asynchronous work provided by tf::Executor.
 *  - co_await scheduleOn(executor)            resume on an executor worker
 *  - co_await asyncOn(executor, fn)           run fn on a worker, get its result
 *  - co_await runOn(executor, taskflow)       run a tf::Taskflow to completion
 *  - spawn(executor, task) -> std::future<TaskOutcome<T>>  start a task on an executor
 *  - ExecutorCallQueue                        an ICallQueue that runs the calls on the executor workers
 *
 * asyncOn and runOn go back to the home queue of the task (see task.hpp) when they finish,
 * scheduleOn leaves it on the worker.
 */

#include <darmok/task.hpp>

#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>

#include <taskflow/taskflow.hpp>

namespace darmok
{
    template <typename T>
    [[nodiscard]] std::future<TaskOutcome<T>> spawn(tf::Executor& executor, Task<T>&& task)
    {
        std::promise<TaskOutcome<T>> promise;
        auto future = promise.get_future();
        auto state = std::make_shared<std::pair<Task<T>, std::promise<TaskOutcome<T>>>>(std::move(task), std::move(promise));
        executor.silent_async([state]
                              { TaskDetail::runRoot<T>(std::move(state->first), std::move(state->second)); });
        return future;
    }

    class [[nodiscard]] ScheduleAwaiter final
    {
      public:
        explicit ScheduleAwaiter(tf::Executor& executor) noexcept
            : _executor{executor}
        {
        }

        [[nodiscard]] bool await_ready() const noexcept
        {
            return false;
        }

        template <typename P = void>
        void await_suspend(std::coroutine_handle<P> handle)
        {
            _executor.silent_async([handle]
                                   { handle.resume(); });
        }

        void await_resume() const noexcept
        {
        }

      private:
        tf::Executor& _executor;
    };

    [[nodiscard]] inline ScheduleAwaiter scheduleOn(tf::Executor& executor) noexcept
    {
        return ScheduleAwaiter{executor};
    }

    template <typename F>
    class [[nodiscard]] AsyncAwaiter final
    {
      public:
        using Result = std::invoke_result_t<F&>;

        AsyncAwaiter(tf::Executor& executor, F&& func)
            : _executor{executor}, _state{std::make_shared<State>(std::move(func))}
        {
        }

        [[nodiscard]] bool await_ready() const noexcept
        {
            return false;
        }

        template <typename P = void>
        void await_suspend(std::coroutine_handle<P> handle)
        {
            auto target = TaskDetail::ResumeTarget::of(handle);
            _executor.silent_async([state = _state, target]
                                   {
                if (!target.isAlive())
                {
                    return;
                }
                try
                {
                    if constexpr (std::is_void_v<Result>)
                    {
                        state->func();
                    }
                    else
                    {
                        state->result.emplace(state->func());
                    }
                }
                catch (...)
                {
                    state->exception = std::current_exception();
                }
                target.resume(); });
        }

        Result await_resume()
        {
            if(_state->exception)
            {
                std::rethrow_exception(_state->exception);
            }
            if constexpr(!std::is_void_v<Result>)
            {
                return std::move(*_state->result);
            }
        }

      private:
        struct Empty
        {
        };
        using Storage = std::conditional_t<std::is_void_v<Result>, Empty, Result>;

        struct State final
        {
            explicit State(F&& f) : func{std::move(f)}
            {
            }
            F func;
            std::optional<Storage> result;
            std::exception_ptr exception;
        };

        tf::Executor& _executor;
        std::shared_ptr<State> _state;
    };

    template <typename F>
    [[nodiscard]] AsyncAwaiter<std::decay_t<F>> asyncOn(tf::Executor& executor, F&& func)
    {
        return AsyncAwaiter<std::decay_t<F>>{executor, std::decay_t<F>(std::forward<F>(func))};
    }

    class [[nodiscard]] TaskflowAwaiter final
    {
      public:
        TaskflowAwaiter(tf::Executor& executor, tf::Taskflow& taskflow) noexcept
            : _executor{executor}, _taskflow{taskflow}
        {
        }

        [[nodiscard]] bool await_ready() const noexcept
        {
            return _taskflow.empty();
        }

        template <typename P = void>
        void await_suspend(std::coroutine_handle<P> handle)
        {
            auto promise = TaskDetail::promiseOf(handle);
            auto& executor = _executor;
            auto future = std::make_shared<tf::Future<void>>(executor.run(_taskflow));
            executor.silent_async([&executor, future, handle, promise]
                                  {
                executor.corun_until([&future]
                {
                    return future->wait_for(std::chrono::seconds(0)) == std::future_status::ready;
                });
                TaskDetail::resumeOnHome(handle, promise); });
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
        return TaskflowAwaiter{executor, taskflow};
    }

    class DARMOK_EXPORT ExecutorCallQueue final : public ICallQueue
    {
      public:
        explicit ExecutorCallQueue(tf::Executor& executor) noexcept;

        void enqueueCall(std::function<void()> call) override;

      private:
        tf::Executor& _executor;
    };
} // namespace darmok
