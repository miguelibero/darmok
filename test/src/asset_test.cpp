#include <catch2/catch_test_macros.hpp>
#include <darmok/data.hpp>
#include <darmok/task.hpp>
#include <darmok/loader.hpp>

#include <filesystem>
#include <fstream>
#include <functional>
#include <atomic>
#include <mutex>
#include <thread>

using namespace darmok;

namespace
{
    using Stop = std::stop_token;
    const Stop noStop;
}

namespace
{
    Task<expected<Data, std::string>> readFile(Stop stop, IDataLoader& loader, std::filesystem::path path, std::thread::id& afterId)
    {
        auto result = co_await loader.loadAsync(stop, path);
        afterId = std::this_thread::get_id();
        co_return result;
    }
}

TEST_CASE("file data loader async", "[asset]")
{
    auto dir = std::filesystem::temp_directory_path() / "darmok_file_loader_test";
    std::filesystem::create_directories(dir);
    auto file = dir / "data.txt";
    {
        std::ofstream{ file } << "hello";
    }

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

    FileDataLoader loader;
    loader.addRootPath(dir);
    loader.setAsyncContext(context);

    std::thread::id afterId;
    auto outcome = syncWait(readFile(noStop, loader, "data.txt", afterId), pump);
    REQUIRE(outcome.has_value());
    REQUIRE(outcome->has_value());
    REQUIRE(outcome->value().size() == 5);
    REQUIRE(afterId == std::this_thread::get_id()); // back on the thread that started it

    auto missing = syncWait(readFile(noStop, loader, "missing.txt", afterId), pump);
    REQUIRE(missing.has_value());
    REQUIRE(!missing->has_value());

    std::stop_source source;
    source.request_stop();
    REQUIRE(!syncWait(readFile(source.get_token(), loader, "data.txt", afterId), pump));

    // read in small blocks, yielding in between, and as a single block
    for (size_t blockSize : { size_t{ 1 }, size_t{ 2 }, size_t{ 0 }, size_t{ 1024 } })
    {
        loader.setBlockSize(blockSize);
        auto blocks = syncWait(readFile(noStop, loader, "data.txt", afterId), pump);
        REQUIRE(blocks.has_value());
        REQUIRE(blocks->has_value());
        REQUIRE(blocks->value().toString() == "hello");
        REQUIRE(afterId == std::this_thread::get_id());
    }

    // a stop request in the middle of the file ends the load: with one byte blocks reading
    // the whole file takes far longer than the pump needs to request the stop
    {
        std::stop_source midSource;
        loader.setBlockSize(1);
        auto big = dir / "big.bin";
        {
            std::ofstream out{ big, std::ios::binary };
            out << std::string(256 * 1024, 'x');
        }
        auto stopPump = [&]()
        {
            midSource.request_stop();
            pump();
        };
        REQUIRE(!syncWait(readFile(midSource.get_token(), loader, "big.bin", afterId), stopPump));
    }

    std::filesystem::remove_all(dir);
}

namespace
{
    // counts how it is called, a real file would be read on a worker by FileDataLoader::loadAsync
    class CountingDataLoader final : public IDataLoader
    {
    public:
        std::atomic<int> syncCalls = 0;
        std::atomic<int> asyncCalls = 0;

        expected<Data, std::string> operator()(const std::filesystem::path& path) override
        {
            ++syncCalls;
            return Data{ "abc", 3 };
        }

        Task<expected<Data, std::string>> loadAsync(std::stop_token, std::filesystem::path path) override
        {
            ++asyncCalls;
            co_return Data{ "abcde", 5 };
        }
    };

    class SizeLoader final : public DataDecodingLoader<ILoader<size_t>>
    {
    public:
        std::thread::id decodeThread;

        SizeLoader(IDataLoader& dataLoader) noexcept
            : DataDecodingLoader<ILoader<size_t>>{ dataLoader }
        {
        }

        Result decode(const std::filesystem::path&, Data&& data) noexcept override
        {
            decodeThread = std::this_thread::get_id();
            return std::make_shared<size_t>(data.size());
        }
    };
}

TEST_CASE("decoding loader uses the async data loader", "[asset]")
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

    CountingDataLoader dataLoader;
    SizeLoader loader{ dataLoader };
    loader.setAsyncContext(context);

    auto sync = loader("x");
    REQUIRE(*sync.value() == 3);
    REQUIRE(dataLoader.syncCalls == 1);

    auto outcome = syncWait(loader.loadAsync(noStop, "x"), pump);
    REQUIRE(outcome.has_value());
    REQUIRE(outcome->has_value());
    REQUIRE(***outcome == 5);
    // the data came from loadAsync, not from the synchronous call
    REQUIRE(dataLoader.asyncCalls == 1);
    REQUIRE(dataLoader.syncCalls == 1);
    // the decoding ran on a worker
    REQUIRE(loader.decodeThread != std::this_thread::get_id());
}
