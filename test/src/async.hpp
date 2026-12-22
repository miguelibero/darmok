#pragma once

#include <darmok/task.hpp>
#include <darmok/task_taskflow.hpp>

#include <atomic>
#include <cstddef>
#include <stop_token>
#include <thread>
#include <utility>
#include <vector>

namespace darmok::tests
{
    using Stop = std::stop_token;
    inline const Stop noStop{};

    // runs a task that must complete, throws if it was stopped
    template <typename T>
    T run(Task<T>&& task)
    {
        return syncWait(std::move(task)).value();
    }

    // a worker thread pool and a main call queue that the test thread drains while it waits
    struct WorkerAndMain final
    {
        explicit WorkerAndMain(size_t threads = 2) noexcept
            : executor{ threads }
            , worker{ executor }
        {
        }

        auto pump() noexcept
        {
            return [this]() { main.drain(); };
        }

        tf::Executor executor;
        ExecutorCallQueue worker;
        ManualCallQueue main;
    };

    // calls fn(thread, iteration) from many threads, returns how many calls returned false
    template <typename Fn>
    int runConcurrently(Fn&& fn, size_t threads = 8, size_t iterations = 200)
    {
        std::atomic<int> failures = 0;
        std::vector<std::thread> workers;
        for (size_t t = 0; t < threads; ++t)
        {
            workers.emplace_back([&, t]
            {
                for (size_t i = 0; i < iterations; ++i)
                {
                    if (!fn(t, i))
                    {
                        ++failures;
                    }
                }
            });
        }
        for (auto& worker : workers)
        {
            worker.join();
        }
        return failures;
    }
}
