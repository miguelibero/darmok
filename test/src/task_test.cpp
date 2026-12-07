#include <catch2/catch_test_macros.hpp>
#include <darmok/task.hpp>

#include <atomic>
#include <stdexcept>
#include <thread>

using namespace darmok;

namespace
{
    Task<int> countRuns(int& runs)
    {
        ++runs;
        co_return 42;
    }

    Task<int> answer(int v)
    {
        co_return v + 1;
    }

    Task<int> threeDeep(int v)
    {
        auto a = co_await answer(v);
        auto b = co_await answer(a);
        co_return co_await answer(b);
    }

    Task<int> throwing()
    {
        throw std::runtime_error{ "boom" };
        co_return 0;
    }

    Task<> voidTask(int& value)
    {
        value = 7;
        co_return;
    }

    Task<std::thread::id> onWorker(tf::Executor& executor)
    {
        co_await scheduleOn(executor);
        co_return std::this_thread::get_id();
    }

    Task<int> asyncSum(tf::Executor& executor)
    {
        auto a = co_await asyncOn(executor, [] { return 20; });
        auto b = co_await asyncOn(executor, [] { return 22; });
        co_return a + b;
    }

    Task<int> asyncThrow(tf::Executor& executor)
    {
        co_return co_await asyncOn(executor, []() -> int { throw std::runtime_error{ "async" }; });
    }

    Task<int> runFlow(tf::Executor& executor, std::atomic<int>& counter)
    {
        tf::Taskflow flow;
        flow.emplace([&] { ++counter; }, [&] { ++counter; });
        co_await runOn(executor, flow);
        co_return counter.load();
    }

    Task<int> deepChain(int depth)
    {
        if (depth == 0)
        {
            co_return 0;
        }
        co_return 1 + co_await deepChain(depth - 1);
    }
}

TEST_CASE("task is lazy", "[task]")
{
    int runs = 0;
    auto task = countRuns(runs);
    REQUIRE(runs == 0);
    REQUIRE(syncWait(std::move(task)) == 42);
    REQUIRE(runs == 1);
}

TEST_CASE("task is move only", "[task]")
{
    int runs = 0;
    auto a = countRuns(runs);
    auto b = std::move(a);
    REQUIRE(!a);
    REQUIRE(b);
}

TEST_CASE("task nesting, void and exceptions", "[task]")
{
    REQUIRE(syncWait(threeDeep(10)) == 13);
    REQUIRE(syncWait(deepChain(100000)) == 100000); // symmetric transfer: no stack overflow
    int value = 0;
    syncWait(voidTask(value));
    REQUIRE(value == 7);
    REQUIRE_THROWS_AS(syncWait(throwing()), std::runtime_error);
}

TEST_CASE("task with taskflow executor", "[task]")
{
    tf::Executor executor{ 2 };

    REQUIRE(syncWait(onWorker(executor)) != std::this_thread::get_id());
    REQUIRE(syncWait(asyncSum(executor)) == 42);
    REQUIRE_THROWS_AS(syncWait(asyncThrow(executor)), std::runtime_error);

    std::atomic<int> counter = 0;
    REQUIRE(syncWait(runFlow(executor, counter)) == 2);

    auto future = spawn(executor, threeDeep(1));
    REQUIRE(future.get() == 4);
    auto failing = spawn(executor, throwing());
    REQUIRE_THROWS_AS(failing.get(), std::runtime_error);
}

namespace
{
    Task<int> cancellable(tf::Executor& executor, std::stop_source& source, int& iterations)
    {
        while (true)
        {
            co_await scheduleOn(executor);
            if (++iterations == 5)
            {
                source.request_stop();
            }
        }
        co_return iterations;
    }

    Task<bool> tokenChild()
    {
        auto token = co_await getStopToken();
        co_return token.stop_requested();
    }

    Task<bool> tokenParent()
    {
        co_return co_await tokenChild();
    }
}

TEST_CASE("task cancellation", "[task]")
{
    tf::Executor executor{ 2 };

    std::stop_source source;
    int iterations = 0;
    REQUIRE_THROWS_AS(syncWait(cancellable(executor, source, iterations), source.get_token()), TaskCancelled);
    REQUIRE(iterations == 5);

    // already stopped: the task never runs
    int runs = 0;
    REQUIRE_THROWS_AS(syncWait(countRuns(runs), source.get_token()), TaskCancelled);
    REQUIRE(runs == 0);
    auto future = spawn(executor, countRuns(runs), source.get_token());
    REQUIRE_THROWS_AS(future.get(), TaskCancelled);
    REQUIRE(runs == 0);

    // children inherit the token
    std::stop_source other;
    REQUIRE(!syncWait(tokenParent(), other.get_token()));
}

TEST_CASE("scoped stop token source", "[task]")
{
    std::stop_token token;
    {
        ScopedStopTokenSource source;
        token = source.getToken();
        REQUIRE(!token.stop_requested());

        ScopedStopTokenSource moved = std::move(source);
        REQUIRE(!token.stop_requested()); // moving does not stop
        REQUIRE(syncWait(tokenParent(), moved) == false);
    }
    REQUIRE(token.stop_requested()); // destruction does

    ScopedStopTokenSource source;
    auto first = source.getToken();
    source.reset();
    REQUIRE(first.stop_requested());
    REQUIRE(!source.stopRequested());
}
