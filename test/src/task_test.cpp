#include <catch2/catch_test_macros.hpp>
#include <darmok/task.hpp>
#include <darmok/task_taskflow.hpp>
#include <darmok/coroutine.hpp>
#include <darmok/loader.hpp>

#include "async.hpp"

#include <atomic>
#include <deque>
#include <list>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace darmok::tests
{
    namespace
    {
        Task<int> countRuns(Stop, int& runs)
        {
            ++runs;
            co_return 42;
        }

        Task<int> answer(Stop, int v)
        {
            co_return v + 1;
        }

        Task<int> threeDeep(Stop stop, int v)
        {
            auto a = co_await answer(stop, v);
            auto b = co_await answer(stop, a);
            co_return co_await answer(stop, b);
        }

        Task<int> throwing(Stop)
        {
            throw std::runtime_error{ "boom" };
            co_return 0;
        }

        Task<> voidTask(Stop, int& value)
        {
            value = 7;
            co_return;
        }

        Task<std::thread::id> onWorker(Stop, tf::Executor& executor)
        {
            co_await scheduleOn(executor);
            co_return std::this_thread::get_id();
        }

        Task<int> asyncSum(Stop, tf::Executor& executor)
        {
            auto a = co_await asyncOn(executor, [] { return 20; });
            auto b = co_await asyncOn(executor, [] { return 22; });
            co_return a + b;
        }

        Task<int> asyncThrow(Stop, tf::Executor& executor)
        {
            co_return co_await asyncOn(executor, []() -> int { throw std::runtime_error{ "async" }; });
        }

        Task<int> runFlow(Stop, tf::Executor& executor, std::atomic<int>& counter)
        {
            tf::Taskflow flow;
            flow.emplace([&] { ++counter; }, [&] { ++counter; });
            co_await runOn(executor, flow);
            co_return counter.load();
        }

        Task<int> deepChain(Stop stop, int depth)
        {
            if (depth == 0)
            {
                co_return 0;
            }
            co_return 1 + co_await deepChain(stop, depth - 1);
        }

        // coroutines that are members of a class and lambdas get the object first
        struct Member final
        {
            int base = 40;

            Task<int> add(Stop, int v)
            {
                co_return base + v;
            }
        };
    }

    TEST_CASE("task is lazy", "[task]")
    {
        int runs = 0;
        auto task = countRuns(noStop, runs);
        REQUIRE(runs == 0);
        REQUIRE(run(std::move(task)) == 42);
        REQUIRE(runs == 1);
    }

    TEST_CASE("task is move only", "[task]")
    {
        int runs = 0;
        auto a = countRuns(noStop, runs);
        auto b = std::move(a);
        REQUIRE(!a);
        REQUIRE(b);
    }

    TEST_CASE("task nesting, void, members, lambdas and exceptions", "[task]")
    {
        REQUIRE(run(threeDeep(noStop, 10)) == 13);
        REQUIRE(run(deepChain(noStop, 100000)) == 100000); // symmetric transfer: no stack overflow
        int value = 0;
        run(voidTask(noStop, value));
        REQUIRE(value == 7);
        REQUIRE_THROWS_AS(run(throwing(noStop)), std::runtime_error);

        Member member;
        REQUIRE(run(member.add(noStop, 2)) == 42);
        auto lambda = [](Stop, int v) -> Task<int> { co_return v * 2; };
        REQUIRE(run(lambda(noStop, 21)) == 42);
    }

    TEST_CASE("task with taskflow executor", "[task]")
    {
        tf::Executor executor{ 2 };

        REQUIRE(run(onWorker(noStop, executor)) != std::this_thread::get_id());
        REQUIRE(run(asyncSum(noStop, executor)) == 42);
        REQUIRE_THROWS_AS(run(asyncThrow(noStop, executor)), std::runtime_error);

        std::atomic<int> counter = 0;
        REQUIRE(run(runFlow(noStop, executor, counter)) == 2);

        auto future = spawn(executor, threeDeep(noStop, 1));
        REQUIRE(future.get().value() == 4);
        auto failing = spawn(executor, throwing(noStop));
        REQUIRE_THROWS_AS(failing.get(), std::runtime_error);
    }

    namespace
    {
        Task<int> cancellable(Stop, tf::Executor& executor, std::stop_source& source, int& iterations)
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

        Task<bool> tokenChild(Stop stop)
        {
            co_return stop.stop_requested();
        }

        Task<bool> tokenParent(Stop stop)
        {
            co_return co_await tokenChild(stop);
        }
    }

    TEST_CASE("task cancellation", "[task]")
    {
        tf::Executor executor{ 2 };

        std::stop_source source;
        int iterations = 0;
        REQUIRE(!syncWait(cancellable(source.get_token(), executor, source, iterations)));
        REQUIRE(iterations == 5);

        // already stopped: the task never runs
        int runs = 0;
        REQUIRE(!syncWait(countRuns(source.get_token(), runs)));
        REQUIRE(runs == 0);
        auto future = spawn(executor, countRuns(source.get_token(), runs));
        REQUIRE(!future.get());
        REQUIRE(runs == 0);

        std::stop_source other;
        REQUIRE(!run(tokenParent(other.get_token())));
    }

    TEST_CASE("scoped stop token source", "[task]")
    {
        std::stop_token token;
        {
            ScopedStopSource source;
            token = source.getToken();
            REQUIRE(!token.stop_requested());

            ScopedStopSource moved = std::move(source);
            REQUIRE(!token.stop_requested()); // moving does not stop
            REQUIRE(run(tokenParent(moved)) == false);
        }
        REQUIRE(token.stop_requested()); // destruction does

        ScopedStopSource source;
        auto first = source.getToken();
        source.reset();
        REQUIRE(first.stop_requested());
        REQUIRE(!source.stopRequested());
    }

    namespace
    {
        class IntLoader final : public ILoader<int>
        {
        public:
            Task<Result> loadAsync(Stop, std::filesystem::path path) noexcept override
            {
                co_return std::make_shared<int>(static_cast<int>(path.string().size()));
            }
        };

        Task<int> hopToMain(Stop, ICallQueue& worker, ICallQueue& main, std::thread::id& workerId, std::thread::id& afterId)
        {
            co_await scheduleOn(worker);
            workerId = std::this_thread::get_id();
            co_await scheduleOn(main);
            afterId = std::this_thread::get_id();
            co_return 1;
        }
    }

    TEST_CASE("loader async", "[task]")
    {
        IntLoader loader;
        auto result = run(loader.loadAsync(noStop, "abc"));
        REQUIRE(result.has_value());
        REQUIRE(*result.value() == 3);

        std::stop_source source;
        source.request_stop();
        REQUIRE(!syncWait(loader.loadAsync(source.get_token(), "abc")));
    }

    TEST_CASE("schedule on main thread", "[task]")
    {
        WorkerAndMain queues;

        std::thread::id workerId, afterId;
        REQUIRE(syncWait(hopToMain(noStop, queues.worker, queues.main, workerId, afterId), queues.pump()) == 1);
        REQUIRE(workerId != std::this_thread::get_id());
        REQUIRE(afterId == std::this_thread::get_id());
    }

    namespace
    {
        Task<int> yielding(Stop, tf::Executor& executor)
        {
            co_await scheduleOn(executor);
            co_return 1;
        }

        Task<int> parentOfOwnToken(Stop, tf::Executor& executor, std::stop_token own)
        {
            // the child gets a stopped token that is not ours
            co_return co_await yielding(own, executor);
        }
    }

    TEST_CASE("child with its own stop token", "[task]")
    {
        tf::Executor executor{ 1 };
        std::stop_source stopped;
        stopped.request_stop();
        // the child uses the token of the parent awaiting it, its own is ignored
        REQUIRE(syncWait(parentOfOwnToken(noStop, executor, stopped.get_token())).value() == 1);
    }

    namespace
    {
        Task<expected<void, std::string>> waitThenFlag(Stop, FrameCoroutine& updater, bool& done)
        {
            co_await updater.waitFor(std::chrono::milliseconds(250));
            done = true;
            co_return expected<void, std::string>{};
        }

        Task<expected<void, std::string>> failAfterFrame(Stop, FrameCoroutine& updater)
        {
            co_await updater.nextFrame();
            co_return unexpected<std::string>{ "failed" };
        }

        Task<expected<void, std::string>> countFrames(Stop, FrameCoroutine& updater, int& frames)
        {
            while (true)
            {
                co_await updater.nextFrame();
                ++frames;
            }
            co_return expected<void, std::string>{};
        }
    }

    TEST_CASE("coroutine updater waitFor", "[task]")
    {
        bool done = false;
        FrameCoroutine updater{ [&done](std::stop_token stop, FrameCoroutine& u) { return waitThenFlag(stop, u, done); } };
        REQUIRE(updater.update(0.f)); // starts the coroutine
        REQUIRE(updater.update(0.1f));
        REQUIRE(updater.update(0.1f));
        REQUIRE(!done);
        REQUIRE(updater.update(0.1f)); // 0.3s >= 0.25s
        REQUIRE(done);
    }

    namespace
    {
        Task<expected<void, std::string>> waitThenLog(Stop, FrameCoroutine& updater, std::vector<int>& log, int id, std::chrono::milliseconds time)
        {
            co_await updater.waitFor(time);
            log.push_back(id);
            co_return expected<void, std::string>{};
        }

        Task<expected<void, std::string>> waitInParallel(Stop stop, FrameCoroutine& updater, std::vector<int>& log)
        {
            co_await whenAll(stop,
                waitThenLog(stop, updater, log, 1, std::chrono::milliseconds(250)),
                waitThenLog(stop, updater, log, 2, std::chrono::milliseconds(100)));
            log.push_back(3);
            co_return expected<void, std::string>{};
        }

        Task<expected<void, std::string>> stopWhileOtherWaits(Stop stop, FrameCoroutine& updater, std::vector<int>& log)
        {
            co_await whenAll(stop,
                waitThenLog(stop, updater, log, 1, std::chrono::milliseconds(100)),
                waitThenLog(stop, updater, log, 2, std::chrono::milliseconds(100)));
            co_return expected<void, std::string>{};
        }
    }

    TEST_CASE("coroutine updater concurrent waits", "[task]")
    {
        std::vector<int> log;
        FrameCoroutine updater{ [&log](std::stop_token stop, FrameCoroutine& u) { return waitInParallel(stop, u, log); } };
        REQUIRE(updater.update(0.f)); // starts, both children wait
        REQUIRE(updater.update(0.1f)); // second child is due
        REQUIRE(log == std::vector<int>{ 2 });
        REQUIRE(updater.update(0.1f));
        REQUIRE(log == std::vector<int>{ 2 });
        REQUIRE(updater.update(0.1f)); // first child is due, whenAll completes
        REQUIRE(log == std::vector<int>{ 2, 1, 3 });
    }

    TEST_CASE("coroutine updater waits due in the same frame", "[task]")
    {
        std::vector<int> log;
        FrameCoroutine updater{ [&log](std::stop_token stop, FrameCoroutine& u) { return stopWhileOtherWaits(stop, u, log); } };
        REQUIRE(updater.update(0.f));
        REQUIRE(updater.update(0.1f));
        REQUIRE(log == std::vector<int>{ 1, 2 });
        updater.stop();
        REQUIRE(updater.update(0.1f)); // nothing resumes a dropped frame
        REQUIRE(log == std::vector<int>{ 1, 2 });
    }

    TEST_CASE("coroutine updater reports error results", "[task]")
    {
        FrameCoroutine updater{ [](std::stop_token stop, FrameCoroutine& u) { return failAfterFrame(stop, u); } };
        REQUIRE(updater.update(0.f));
        auto result = updater.update(0.1f);
        REQUIRE(!result);
        REQUIRE(result.error() == "failed");
        REQUIRE(updater.update(0.1f)); // finished, reported once
    }

    TEST_CASE("coroutine updater stop", "[task]")
    {
        int frames = 0;
        FrameCoroutine updater{ [&frames](std::stop_token stop, FrameCoroutine& u) { return countFrames(stop, u, frames); } };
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

        Task<int> stopsInside(Stop, tf::Executor& executor, std::stop_source& source, bool& destroyed, bool& resumed)
        {
            DestroyFlag guard{ destroyed };
            source.request_stop();
            co_await scheduleOn(executor); // stop requested: never resumed
            resumed = true;
            co_return 1;
        }

        Task<int> awaitsStopping(Stop stop, tf::Executor& executor, std::stop_source& source, bool& destroyed, bool& resumed, bool& parentResumed)
        {
            auto value = co_await stopsInside(stop, executor, source, destroyed, resumed);
            parentResumed = true; // the parent is stopped with the child
            co_return value;
        }
    }

    TEST_CASE("stopped tasks are not resumed and unwind normally", "[task]")
    {
        tf::Executor executor{ 1 };
        std::stop_source source;
        bool destroyed = false, resumed = false, parentResumed = false;
        auto outcome = syncWait(awaitsStopping(source.get_token(), executor, source, destroyed, resumed, parentResumed));
        REQUIRE(!outcome);
        REQUIRE(destroyed);
        REQUIRE(!resumed);
        REQUIRE(!parentResumed);
    }

    namespace
    {
        Task<int> delayedInt(Stop stop, tf::Executor& executor, int value)
        {
            co_await scheduleOn(executor);
            co_return value;
        }

        Task<std::string> delayedString(Stop, tf::Executor& executor, std::string value)
        {
            co_await scheduleOn(executor);
            co_return value;
        }

        Task<> delayedVoid(Stop, tf::Executor& executor, std::atomic<int>& counter)
        {
            co_await scheduleOn(executor);
            ++counter;
        }

        Task<std::tuple<int, std::monostate, std::string>> allThree(Stop stop, tf::Executor& executor, std::atomic<int>& counter)
        {
            co_return co_await whenAll(stop, delayedInt(stop, executor, 1), delayedVoid(stop, executor, counter), delayedString(stop, executor, "two"));
        }

        Task<std::vector<int>> allVector(Stop stop, tf::Executor& executor, int count)
        {
            std::vector<Task<int>> tasks;
            for (int i = 0; i < count; ++i)
            {
                tasks.push_back(delayedInt(stop, executor, i * 10));
            }
            co_return co_await whenAll(stop, std::move(tasks));
        }

        Task<int> throwingInt(Stop)
        {
            throw std::runtime_error{ "boom" };
            co_return 0;
        }

        Task<std::tuple<int, int>> allWithFailure(Stop stop, tf::Executor& executor)
        {
            co_return co_await whenAll(stop, delayedInt(stop, executor, 1), throwingInt(stop));
        }

        // never completes by itself, only stops
        Task<int> forever(Stop, tf::Executor& executor)
        {
            while (true)
            {
                co_await scheduleOn(executor);
            }
            co_return 0;
        }

        Task<int> anyOfTwo(Stop stop, tf::Executor& executor, std::stop_source& source)
        {
            co_return co_await whenAny(stop, source, forever(source.get_token(), executor), delayedInt(source.get_token(), executor, 7));
        }

        // any container with iterators works, not only a vector
        Task<int> anyOfList(Stop stop, tf::Executor& executor, std::stop_source& source)
        {
            std::list<Task<int>> tasks;
            tasks.push_back(forever(source.get_token(), executor));
            tasks.push_back(delayedInt(source.get_token(), executor, 9));
            co_return co_await whenAny(stop, source, std::move(tasks));
        }

        Task<std::vector<int>> allOfDeque(Stop stop, tf::Executor& executor)
        {
            std::deque<Task<int>> tasks;
            for (int i = 1; i <= 3; ++i)
            {
                tasks.push_back(delayedInt(stop, executor, i));
            }
            co_return co_await whenAll(stop, std::move(tasks));
        }

        Task<int> anyOfNone(Stop stop, std::stop_source& source)
        {
            co_return co_await whenAny(stop, source, std::vector<Task<int>>{});
        }

        Task<std::variant<int, std::string>> anyMixed(Stop stop, tf::Executor& executor, std::stop_source& source)
        {
            co_return co_await whenAny(stop, source, forever(source.get_token(), executor), delayedString(source.get_token(), executor, "fast"));
        }
    }

    TEST_CASE("whenAll", "[task]")
    {
        tf::Executor executor{ 3 };
        std::atomic<int> counter = 0;
        auto [number, nothing, text] = run(allThree(noStop, executor, counter));
        REQUIRE(number == 1);
        REQUIRE(text == "two");
        REQUIRE(counter == 1);

        REQUIRE_THROWS_AS(run(allWithFailure(noStop, executor)), std::runtime_error);

        // a list of tasks only known at runtime keeps the order of the results
        REQUIRE(run(allVector(noStop, executor, 5)) == std::vector<int>{ 0, 10, 20, 30, 40 });
        REQUIRE(run(allVector(noStop, executor, 0)).empty());
        REQUIRE(run(allOfDeque(noStop, executor)) == std::vector<int>{ 1, 2, 3 });

        // stopped before: nothing starts and the awaiting task is stopped
        std::stop_source source;
        source.request_stop();
        REQUIRE(!syncWait(allThree(source.get_token(), executor, counter)));
        REQUIRE(counter == 1);
    }

    TEST_CASE("whenAny", "[task]")
    {
        tf::Executor executor{ 2 };

        std::stop_source source;
        REQUIRE(run(anyOfTwo(noStop, executor, source)) == 7);
        REQUIRE(source.stop_requested()); // the loser was stopped, and it finished before we got here

        std::stop_source listSource;
        REQUIRE(run(anyOfList(noStop, executor, listSource)) == 9);

        // no tasks: nobody wins and the awaiting task is stopped
        std::stop_source noneSource;
        REQUIRE(!syncWait(anyOfNone(noStop, noneSource)));

        std::stop_source mixedSource;
        auto mixed = run(anyMixed(noStop, executor, mixedSource));
        REQUIRE(std::get<std::string>(mixed) == "fast");
    }

    namespace
    {
        Task<int> onWorker(Stop, ICallQueue& worker, std::thread::id& workerId)
        {
            co_await scheduleOn(worker);
            workerId = std::this_thread::get_id();
            co_return 2;
        }

        Task<int> backHome(Stop stop, ICallQueue& worker, std::thread::id& childId, std::thread::id& afterChild, std::thread::id& afterRun)
        {
            auto value = co_await onWorker(stop, worker, childId);
            afterChild = std::this_thread::get_id();
            co_await runOnQueue(worker, []() {});
            afterRun = std::this_thread::get_id();
            co_return value;
        }

        Task<int> stopAfterRun(std::stop_token token, std::stop_source& source, ICallQueue& worker, bool& reached)
        {
            co_await runOnQueue(worker, [&source]() { source.request_stop(); });
            reached = true; // never: a stopped task does not continue after a co_await
            co_return 1;
        }
    }

    TEST_CASE("tasks go back to their home queue after each co_await", "[task]")
    {
        WorkerAndMain queues;

        std::thread::id childId, afterChild, afterRun;
        auto task = backHome(noStop, queues.worker, childId, afterChild, afterRun);
        task.setHomeQueue(queues.main);
        REQUIRE(syncWait(std::move(task), queues.pump()) == 2);
        REQUIRE(childId != std::this_thread::get_id());
        REQUIRE(afterChild == std::this_thread::get_id());
        REQUIRE(afterRun == std::this_thread::get_id());
    }

    TEST_CASE("a stopped task does not continue after a co_await", "[task]")
    {
        tf::Executor executor{ 2 };
        ExecutorCallQueue worker{ executor };
        std::stop_source source;
        bool reached = false;
        REQUIRE(!syncWait(stopAfterRun(source.get_token(), source, worker, reached)));
        REQUIRE(!reached);
    }

    namespace
    {
        // the children have a token that is never stopped
        Task<int> allOfForever(Stop stop, tf::Executor& executor)
        {
            auto [a, b] = co_await whenAll(stop, forever(std::stop_token{}, executor), forever(std::stop_token{}, executor));
            co_return a + b;
        }

        Task<int> anyOfForever(Stop stop, tf::Executor& executor, std::stop_source& source)
        {
            // the source is only stopped by a winner, there is none
            co_return co_await whenAny(stop, source, forever(source.get_token(), executor), forever(source.get_token(), executor));
        }

        Task<int> awaitsForever(Stop, tf::Executor& executor)
        {
            co_return co_await forever(std::stop_token{}, executor);
        }

        template<typename F>
        bool stoppedFromOutside(std::stop_source& source, F&& makeTask)
        {
            std::jthread stopper{ [&source]()
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                source.request_stop();
            } };
            return !syncWait(makeTask());
        }
    }

    TEST_CASE("stopping a task stops the children it waits for", "[task]")
    {
        tf::Executor executor{ 3 };
        {
            std::stop_source source;
            REQUIRE(stoppedFromOutside(source, [&]() { return allOfForever(source.get_token(), executor); }));
        }
        {
            std::stop_source source, anySource;
            REQUIRE(stoppedFromOutside(source, [&]() { return anyOfForever(source.get_token(), executor, anySource); }));
        }
        {
            std::stop_source source;
            REQUIRE(stoppedFromOutside(source, [&]() { return awaitsForever(source.get_token(), executor); }));
        }
    }

    namespace
    {
        Task<int> waitObserver(Stop, AsyncObserver<int>& observer, int& state)
        {
            co_await observer.wait(1);
            state = 1;
            co_return state;
        }
    }

    TEST_CASE("async observer ignores duplicate scopes", "[task]")
    {
        AsyncObserver<int> observer;
        {
            auto first = observer.start(1);
            {
                auto second = observer.start(1);
            }
            REQUIRE(observer.isPending(1));
        }
        REQUIRE_FALSE(observer.isPending(1));
    }

    TEST_CASE("async observer resumes the waiters", "[task]")
    {
        AsyncObserver<int> observer;
        int state = 0;
        auto scope = std::make_unique<AsyncObserver<int>::Scope>(observer, 1);
        auto future = spawn(waitObserver(noStop, observer, state));
        REQUIRE(state == 0);
        scope.reset();
        REQUIRE(future.get().value() == 1);
        REQUIRE(state == 1);
    }

    TEST_CASE("async observer skips destroyed waiters", "[task]")
    {
        AsyncObserver<int> observer;
        int state = 0;
        auto scope = std::make_unique<AsyncObserver<int>::Scope>(observer, 1);
        auto task = waitObserver(noStop, observer, state);
        task.getHandle().resume();
        REQUIRE_FALSE(task.done());
        task = {};
        scope.reset();
        REQUIRE(state == 0);
    }

    namespace
    {
        Task<std::thread::id> afterResult(Stop stop, TaskCompletionSource<int>& source, int& value)
        {
            value = co_await source.getTask(stop);
            co_return std::this_thread::get_id();
        }
    }

    TEST_CASE("completion source result, exception and stop", "[task]")
    {
        {
            TaskCompletionSource<int> source;
            source.setResult(42);
            REQUIRE(run(source.getTask(noStop)) == 42);
            REQUIRE_FALSE(source.trySetResult(1));
            REQUIRE_THROWS_AS(source.setResult(2), std::logic_error);
            REQUIRE_THROWS_AS(source.setStopped(), std::logic_error);
            REQUIRE(run(source.getTask(noStop)) == 42);
        }
        {
            TaskCompletionSource<> source;
            REQUIRE(source.trySetResult());
            run(source.getTask(noStop));
            REQUIRE_FALSE(source.trySetStopped());
        }
        {
            TaskCompletionSource<int> source;
            source.setException(std::make_exception_ptr(std::runtime_error{"boom"}));
            REQUIRE_THROWS_AS(run(source.getTask(noStop)), std::runtime_error);
            REQUIRE_THROWS_AS(source.trySetException(nullptr), std::logic_error);
        }
        {
            TaskCompletionSource<int> source;
            source.setStopped();
            REQUIRE_FALSE(syncWait(source.getTask(noStop)));
            REQUIRE_FALSE(source.trySetResult(1));
        }
        {
            TaskCompletionSource<int> source;
            auto moved = std::move(source);
            REQUIRE_THROWS_AS(source.getTask(noStop), std::logic_error);
            auto copy = moved;
            copy.setResult(9);
            REQUIRE(run(moved.getTask(noStop)) == 9);
        }
    }

    TEST_CASE("completion source waits, and every waiter gets the result", "[task]")
    {
        TaskCompletionSource<int> source;
        auto first = spawn(source.getTask(noStop));
        auto second = spawn(source.getTask(noStop));
        std::jthread producer{[&source]
                              { source.setResult(7); }};
        REQUIRE(first.get().value() == 7);
        REQUIRE(second.get().value() == 7);

        TaskCompletionSource<int> raced;
        std::atomic<int> wins = 0;
        {
            std::jthread left{[&]
                              {
                                  if(raced.trySetResult(1))
                                  {
                                      ++wins;
                                  }
                              }};
            std::jthread right{[&]
                               {
                                   if(raced.trySetResult(2))
                                   {
                                       ++wins;
                                   }
                               }};
        }
        REQUIRE(wins == 1);
        auto const value = run(raced.getTask(noStop));
        REQUIRE((value == 1 || value == 2));
    }

    TEST_CASE("completion source resumes on the home queue", "[task]")
    {
        ManualCallQueue main;
        TaskCompletionSource<int> source;
        int value = 0;
        auto task = afterResult(noStop, source, value);
        task.setHomeQueue(main);
        std::jthread producer{[&source]
                              { source.setResult(5); }};
        auto const id = syncWait(std::move(task), [&main]
                                  { main.drain(); })
                            .value();
        REQUIRE(value == 5);
        REQUIRE(id == std::this_thread::get_id());
    }

    TEST_CASE("a stopped completion source does not continue the task", "[task]")
    {
        TaskCompletionSource<int> source;
        bool reached = false;
        auto task = [&](Stop stop) -> Task<int>
        {
            auto const value = co_await source.getTask(stop);
            reached = true;
            co_return value;
        }(noStop);
        auto future = spawn(std::move(task));
        source.setStopped();
        REQUIRE_FALSE(future.get());
        REQUIRE_FALSE(reached);
    }
} // namespace darmok::tests
