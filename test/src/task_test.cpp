#include <catch2/catch_test_macros.hpp>
#include <darmok/task.hpp>

#include <atomic>
#include <stdexcept>
#include <thread>

using namespace darmok;

namespace
{
    // runs a task that must complete, throws if it was stopped
    template<typename T>
    T run(Task<T>&& task, std::stop_token token = {})
    {
        return syncWait(std::move(task), std::move(token)).value();
    }
}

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
    REQUIRE(run(std::move(task)) == 42);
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
    REQUIRE(run(threeDeep(10)) == 13);
    REQUIRE(run(deepChain(100000)) == 100000); // symmetric transfer: no stack overflow
    int value = 0;
    run(voidTask(value));
    REQUIRE(value == 7);
    REQUIRE_THROWS_AS(run(throwing()), std::runtime_error);
}

TEST_CASE("task with taskflow executor", "[task]")
{
    tf::Executor executor{ 2 };

    REQUIRE(run(onWorker(executor)) != std::this_thread::get_id());
    REQUIRE(run(asyncSum(executor)) == 42);
    REQUIRE_THROWS_AS(run(asyncThrow(executor)), std::runtime_error);

    std::atomic<int> counter = 0;
    REQUIRE(run(runFlow(executor, counter)) == 2);

    auto future = spawn(executor, threeDeep(1));
    REQUIRE(future.get().value() == 4);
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
    REQUIRE(!syncWait(cancellable(executor, source, iterations), source.get_token()));
    REQUIRE(iterations == 5);

    // already stopped: the task never runs
    int runs = 0;
    REQUIRE(!syncWait(countRuns(runs), source.get_token()));
    REQUIRE(runs == 0);
    auto future = spawn(executor, countRuns(runs), source.get_token());
    REQUIRE(!future.get());
    REQUIRE(runs == 0);

    // children inherit the token
    std::stop_source other;
    REQUIRE(!run(tokenParent(), other.get_token()));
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
        REQUIRE(run(tokenParent(), moved) == false);
    }
    REQUIRE(token.stop_requested()); // destruction does

    ScopedStopTokenSource source;
    auto first = source.getToken();
    source.reset();
    REQUIRE(first.stop_requested());
    REQUIRE(!source.stopRequested());
}

#include <darmok/loader.hpp>
#include <mutex>

namespace
{
    class IntLoader final : public ILoader<int>
    {
    public:
        Result operator()(std::filesystem::path path) noexcept override
        {
            return std::make_shared<int>(static_cast<int>(path.string().size()));
        }
    };

    Task<int> hopToMain(const AsyncContext& context, std::thread::id& workerId, std::thread::id& afterId)
    {
        co_await scheduleOnWorker(context);
        workerId = std::this_thread::get_id();
        co_await scheduleOnMain(context);
        afterId = std::this_thread::get_id();
        co_return 1;
    }
}

TEST_CASE("loader async", "[task]")
{
    IntLoader loader;
    auto result = run(loader.loadAsync({}, "abc"));
    REQUIRE(result.has_value());
    REQUIRE(*result.value() == 3);

    std::stop_source source;
    source.request_stop();
    REQUIRE(!syncWait(loader.loadAsync(source.get_token(), "abc")));
}

TEST_CASE("schedule on main thread", "[task]")
{
    tf::Executor executor{ 2 };
    std::mutex mutex;
    std::vector<std::function<void()>> queue;
    AsyncContext context;
    context.executor = &executor;
    context.mainThread = std::this_thread::get_id();
    context.postMain = [&](std::function<void()> func)
    {
        std::lock_guard lock{ mutex };
        queue.push_back(std::move(func));
    };

    std::thread::id workerId, afterId;
    auto pump = [&]()
    {
        std::vector<std::function<void()>> pending;
        {
            std::lock_guard lock{ mutex };
            pending.swap(queue);
        }
        for (auto& func : pending)
        {
            func();
        }
    };
    REQUIRE(syncWait(hopToMain(context, workerId, afterId), {}, pump) == 1);
    REQUIRE(workerId != std::this_thread::get_id());
    REQUIRE(afterId == std::this_thread::get_id());
}

namespace
{
    Task<int> yielding(tf::Executor& executor)
    {
        co_await scheduleOn(executor);
        co_return 1;
    }

    Task<int> parentOfOwnToken(tf::Executor& executor, std::stop_token own)
    {
        // the child keeps its own (stopped) token instead of inheriting ours
        co_return co_await std::move(yielding(executor)).withStopToken(own);
    }
}

TEST_CASE("child keeps its own stop token", "[task]")
{
    tf::Executor executor{ 1 };
    std::stop_source stopped;
    stopped.request_stop();
    REQUIRE(!syncWait(parentOfOwnToken(executor, stopped.get_token())));
}

#include <darmok/coroutine.hpp>

namespace
{
    Task<expected<void, std::string>> waitThenFlag(CoroutineUpdater& updater, bool& done)
    {
        co_await updater.waitFor(std::chrono::milliseconds(250));
        done = true;
        co_return expected<void, std::string>{};
    }

    Task<expected<void, std::string>> failAfterFrame(CoroutineUpdater& updater)
    {
        co_await updater.nextFrame();
        co_return unexpected<std::string>{ "failed" };
    }
}

TEST_CASE("coroutine updater waitFor", "[task]")
{
    bool done = false;
    CoroutineUpdater updater{ [&done](std::stop_token, CoroutineUpdater& u) { return waitThenFlag(u, done); } };
    REQUIRE(updater.update(0.f)); // starts the coroutine
    REQUIRE(updater.update(0.1f));
    REQUIRE(updater.update(0.1f));
    REQUIRE(!done);
    REQUIRE(updater.update(0.1f)); // 0.3s >= 0.25s
    REQUIRE(done);
}

TEST_CASE("coroutine updater reports error results", "[task]")
{
    CoroutineUpdater updater{ [](std::stop_token, CoroutineUpdater& u) { return failAfterFrame(u); } };
    REQUIRE(updater.update(0.f));
    auto result = updater.update(0.1f);
    REQUIRE(!result);
    REQUIRE(result.error() == "failed");
    REQUIRE(updater.update(0.1f)); // finished, reported once
}

namespace
{
    Task<expected<void, std::string>> countFrames(CoroutineUpdater& updater, int& frames)
    {
        while (true)
        {
            co_await updater.nextFrame();
            ++frames;
        }
    }
}

TEST_CASE("coroutine updater stop", "[task]")
{
    int frames = 0;
    CoroutineUpdater updater{ [&frames](std::stop_token, CoroutineUpdater& u) { return countFrames(u, frames); } };
    REQUIRE(updater.update(0.1f)); // starts
    REQUIRE(updater.update(0.1f));
    REQUIRE(updater.update(0.1f));
    REQUIRE(frames == 2);
    updater.stop();
    REQUIRE(updater.update(0.1f)); // cancelled, not an error
    REQUIRE(frames == 2);
    REQUIRE(updater.update(0.1f));
    REQUIRE(frames == 2);
}

namespace
{
    struct DestroyFlag final
    {
        bool& flag;
        ~DestroyFlag() { flag = true; }
    };

    Task<int> stopsInside(tf::Executor& executor, std::stop_source& source, bool& destroyed, bool& resumed)
    {
        DestroyFlag guard{ destroyed };
        source.request_stop();
        co_await scheduleOn(executor); // stop requested: never resumed
        resumed = true;
        co_return 1;
    }

    Task<int> awaitsStopping(tf::Executor& executor, std::stop_source& source, bool& destroyed, bool& resumed, bool& parentResumed)
    {
        auto value = co_await stopsInside(executor, source, destroyed, resumed);
        parentResumed = true; // the parent is stopped with the child
        co_return value;
    }
}

TEST_CASE("stopped tasks are not resumed and unwind normally", "[task]")
{
    tf::Executor executor{ 1 };
    std::stop_source source;
    bool destroyed = false, resumed = false, parentResumed = false;
    auto outcome = syncWait(awaitsStopping(executor, source, destroyed, resumed, parentResumed), source.get_token());
    REQUIRE(!outcome);
    REQUIRE(destroyed);
    REQUIRE(!resumed);
    REQUIRE(!parentResumed);
}
