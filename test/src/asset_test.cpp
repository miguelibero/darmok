#include <catch2/catch_test_macros.hpp>
#include <darmok/data.hpp>
#include <darmok/task.hpp>
#include <darmok/task_taskflow.hpp>
#include <darmok/loader.hpp>

#include "async.hpp"

#include <filesystem>
#include <fstream>
#include <functional>
#include <atomic>
#include <mutex>
#include <thread>

namespace darmok::tests
{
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

        WorkerAndMain queues;
        auto pump = queues.pump();

        FileDataLoader loader;
        loader.addRootPath(dir);
        loader.setWorkCallQueue(queues.worker);

        std::thread::id afterId;
        auto outcome = syncWait(readFile(noStop, loader, "data.txt", afterId), pump);
        REQUIRE(outcome.has_value());
        REQUIRE(outcome->has_value());
        REQUIRE(outcome->value().size() == 5);
        REQUIRE(afterId != std::this_thread::get_id()); // continues from the call queue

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
            REQUIRE(afterId != std::this_thread::get_id());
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
            std::atomic<int> asyncCalls = 0;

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
        WorkerAndMain queues;
        auto pump = queues.pump();

        CountingDataLoader dataLoader;
        SizeLoader loader{ dataLoader };
        loader.setWorkCallQueue(queues.worker);

        // the blocking load runs the asynchronous one and waits for it on this thread
        auto sync = loader.load("x");
        REQUIRE(sync.has_value());
        REQUIRE(*sync.value() == 5);
        REQUIRE(dataLoader.asyncCalls == 1);

        auto outcome = syncWait(loader.loadAsync(noStop, "x"), pump);
        REQUIRE(outcome.has_value());
        REQUIRE(outcome->has_value());
        REQUIRE(***outcome == 5);
        REQUIRE(dataLoader.asyncCalls == 2);
        // the decoding ran on a worker
        REQUIRE(loader.decodeThread != std::this_thread::get_id());
    }
} // namespace darmok::tests
