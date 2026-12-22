#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <darmok/loader.hpp>
#include <darmok/task.hpp>

#include "async.hpp"

#include <fakeit.hpp>

#include <atomic>
#include <filesystem>
#include <memory>
#include <string>

namespace darmok::tests
{
    using Catch::Matchers::ContainsSubstring;
    using fakeit::Verify;
    using fakeit::When;

    namespace
    {
            using Path = std::filesystem::path;

        struct Def final
        {
            int value = 0;
        };

        struct Res final
        {
            int value = 0;

            expected<void, std::string> load(const Def& def) noexcept
            {
                if(def.value < 0)
                {
                    return unexpected<std::string>{"negative value"};
                }
                value = def.value;
                return {};
            }
        };

        using IntLoader = ILoader<int>;
        using DefLoader = ILoader<Def>;
        using ResLoader = ILoader<Res>;
        using IResFromDef = IFromDefinitionLoader<ResLoader, Def>;
        using ResFromDef = FromDefinitionLoader<IResFromDef, DefLoader>;
        using MultiResFromDef = MultiFromDefinitionLoader<IResFromDef>;

        Task<IntLoader::Result> intOk(int v)
        {
            co_return std::make_shared<int>(v);
        }

        Task<IntLoader::Result> intErr(std::string error)
        {
            co_return unexpected<std::string>{std::move(error)};
        }

        Task<DefLoader::Result> defOk(int v)
        {
            co_return std::make_shared<Def>(Def{v});
        }

        Task<DefLoader::Result> defErr(std::string error)
        {
            co_return unexpected<std::string>{std::move(error)};
        }

        // definition loader mock that returns an increasing value on every call
        struct DefSource final
        {
            fakeit::Mock<DefLoader> mock;
            int nextValue = 1;
            bool fail = false;

            DefSource()
            {
                auto load = [this](Stop, Path)
                {
                    if(fail)
                    {
                        return defErr("definition error");
                    }
                    return defOk(nextValue++);
                };
                When(Method(mock, loadAsync)).AlwaysDo(load);
                When(Method(mock, forceLoadAsync)).AlwaysDo(load);
            }

            DefLoader& get() noexcept
            {
                return mock.get();
            }
        };

        class CountingLoader final : public CachedLoader<IntLoader>
        {
          public:
            int loads = 0;
            bool fail = false;

          protected:
            Result doLoad(Path) noexcept override
            {
                ++loads;
                if(fail)
                {
                    return unexpected<std::string>{"load failed"};
                }
                return std::make_shared<int>(loads);
            }
        };

        // thread safe fakes for the concurrency tests, the fakeit mocks are not
        class SafeDefLoader final : public DefLoader
        {
          public:
            Task<Result> loadAsync(Stop, Path) noexcept override
            {
                return defOk(_next++);
            }

          private:
            std::atomic<int> _next = 1;
        };

        class SafeCountingLoader final : public CachedLoader<IntLoader>
        {
          protected:
            Result doLoad(Path) noexcept override
            {
                return std::make_shared<int>(_loads++);
            }

          private:
            std::atomic<int> _loads = 0;
        };
    } // namespace

    TEST_CASE("multi loader returns the first success", "[loader]")
    {
        fakeit::Mock<IntLoader> a;
        fakeit::Mock<IntLoader> b;
        When(Method(a, loadAsync)).AlwaysDo([](Stop, Path) { return intErr("a failed"); });
        When(Method(b, loadAsync)).AlwaysDo([](Stop, Path) { return intOk(7); });
        MultiLoader<IntLoader> multi{a.get(), b.get()};

        auto result = multi.load("x");
        REQUIRE(result);
        REQUIRE(*result.value() == 7);
        Verify(Method(a, loadAsync)).Once();
        Verify(Method(b, loadAsync)).Once();
    }

    TEST_CASE("multi loader stops at the first success", "[loader]")
    {
        fakeit::Mock<IntLoader> a;
        fakeit::Mock<IntLoader> b;
        When(Method(a, loadAsync)).AlwaysDo([](Stop, Path) { return intOk(1); });
        MultiLoader<IntLoader> multi{a.get(), b.get()};

        REQUIRE(multi.load("x"));
        Verify(Method(b, loadAsync)).Never();
    }

    TEST_CASE("multi loader joins the errors", "[loader]")
    {
        fakeit::Mock<IntLoader> a;
        fakeit::Mock<IntLoader> b;
        When(Method(a, loadAsync)).AlwaysDo([](Stop, Path) { return intErr("a failed"); });
        When(Method(b, loadAsync)).AlwaysDo([](Stop, Path) { return intErr("b failed"); });
        MultiLoader<IntLoader> multi{a.get(), b.get()};

        auto result = multi.load("x");
        REQUIRE(!result);
        REQUIRE_THAT(result.error(), ContainsSubstring("a failed"));
        REQUIRE_THAT(result.error(), ContainsSubstring("b failed"));
    }

    TEST_CASE("multi loader without loaders fails", "[loader]")
    {
        MultiLoader<IntLoader> multi;
        auto result = multi.load("x");
        REQUIRE(!result);
        REQUIRE_THAT(result.error(), ContainsSubstring("no loader for"));
    }

    TEST_CASE("multi loader prefers loaders matching the extension", "[loader]")
    {
        fakeit::Mock<IntLoader> png;
        fakeit::Mock<IntLoader> any;
        When(Method(png, loadAsync)).AlwaysDo([](Stop, Path) { return intOk(1); });
        When(Method(any, loadAsync)).AlwaysDo([](Stop, Path) { return intOk(2); });
        MultiLoader<IntLoader> multi;
        multi.addBack(any.get());
        multi.addBack(png.get(), ".png");

        REQUIRE(*multi.load("image.png").value() == 1);
        REQUIRE(*multi.load("image.jpg").value() == 2);
        Verify(Method(png, loadAsync)).Once();
    }

    TEST_CASE("multi loader forces every loader", "[loader]")
    {
        fakeit::Mock<IntLoader> a;
        fakeit::Mock<IntLoader> b;
        When(Method(a, forceLoadAsync)).AlwaysDo([](Stop, Path) { return intErr("a failed"); });
        When(Method(b, forceLoadAsync)).AlwaysDo([](Stop, Path) { return intOk(3); });
        MultiLoader<IntLoader> multi{a.get(), b.get()};

        auto result = syncWait(multi.forceLoadAsync(Stop{}, "x")).value();
        REQUIRE(result);
        REQUIRE(*result.value() == 3);
        Verify(Method(a, forceLoadAsync)).Once();
        Verify(Method(b, forceLoadAsync)).Once();
        Verify(Method(a, loadAsync)).Never();
        Verify(Method(b, loadAsync)).Never();
    }

    TEST_CASE("cached loader caches while the resource is alive", "[loader]")
    {
        CountingLoader loader;
        auto first = loader.load("x");
        auto second = loader.load("x");
        REQUIRE(first);
        REQUIRE(first.value() == second.value());
        REQUIRE(loader.loads == 1);
        REQUIRE(loader.isCached("x"));
        REQUIRE(loader.isResourceCached(*first.value()));
    }

    TEST_CASE("cached loader force load replaces the cache", "[loader]")
    {
        CountingLoader loader;
        auto first = loader.load("x");
        auto forced = loader.forceLoad("x");
        REQUIRE(forced);
        REQUIRE(forced.value() != first.value());
        REQUIRE(loader.loads == 2);
        REQUIRE(loader.load("x").value() == forced.value());
    }

    TEST_CASE("cached loader does not cache errors", "[loader]")
    {
        CountingLoader loader;
        loader.fail = true;
        auto result = loader.load("x");
        REQUIRE(!result);
        REQUIRE(result.error() == "load failed");
        REQUIRE(!loader.isCached("x"));
    }

    TEST_CASE("cached loader releases the cache", "[loader]")
    {
        CountingLoader loader;
        auto res = loader.load("x");
        REQUIRE(loader.releaseCache("x"));
        REQUIRE(!loader.releaseCache("x"));
        REQUIRE(!loader.isCached("x"));
        REQUIRE(loader.load("x").value() != res.value());
    }

    TEST_CASE("cached loader reloadCache reports success and errors", "[loader]")
    {
        CountingLoader loader;
        auto reloaded = loader.reloadCache("x");
        REQUIRE(reloaded);
        REQUIRE(reloaded.value());
        loader.fail = true;
        auto failed = loader.reloadCache("x");
        REQUIRE(!failed);
        REQUIRE(failed.error() == "load failed");
    }

    TEST_CASE("from definition loader caches definition and resource", "[loader]")
    {
        DefSource src;
        ResFromDef loader{src.get()};

        auto first = loader.load("x");
        auto second = loader.load("x");
        REQUIRE(first);
        REQUIRE(first.value() == second.value());
        REQUIRE(first.value()->value == 1);
        REQUIRE(loader.isCached("x"));
        REQUIRE(loader.isResourceCached(*first.value()));
        REQUIRE(loader.getDefinition(*first.value()) != nullptr);
        Verify(Method(src.mock, loadAsync)).Once();
    }

    TEST_CASE("from definition loader reports definition errors", "[loader]")
    {
        DefSource src;
        src.fail = true;
        ResFromDef loader{src.get()};

        auto result = loader.load("x");
        REQUIRE(!result);
        REQUIRE_THAT(result.error(), ContainsSubstring("definition error"));
        REQUIRE(!loader.isCached("x"));
    }

    TEST_CASE("from definition loader force load forces the definition loader", "[loader]")
    {
        DefSource src;
        ResFromDef loader{src.get()};

        auto first = loader.load("x");
        auto forced = loader.forceLoad("x");
        REQUIRE(forced);
        REQUIRE(forced.value() != first.value());
        REQUIRE(forced.value()->value == 2);
        Verify(Method(src.mock, loadAsync)).Once();
        Verify(Method(src.mock, forceLoadAsync)).Once();
        REQUIRE(loader.load("x").value() == forced.value());
    }

    TEST_CASE("from definition loader forced async load forces the definition loader", "[loader]")
    {
        DefSource src;
        ResFromDef loader{src.get()};

        auto result = syncWait(loader.forceLoadAsync(Stop{}, "x")).value();
        REQUIRE(result);
        REQUIRE(result.value()->value == 1);
        Verify(Method(src.mock, forceLoadAsync)).Once();
        Verify(Method(src.mock, loadAsync)).Never();
    }

    TEST_CASE("from definition loader releases the cache", "[loader]")
    {
        DefSource src;
        ResFromDef loader{src.get()};

        auto res = loader.load("x");
        REQUIRE(loader.releaseCache("x"));
        REQUIRE(!loader.releaseCache("x"));
        REQUIRE(!loader.isCached("x"));
        REQUIRE(loader.load("x").value() != res.value());
    }

    TEST_CASE("from definition loader reloadCache reports success and errors", "[loader]")
    {
        DefSource src;
        ResFromDef loader{src.get()};

        auto reloaded = loader.reloadCache("x");
        REQUIRE(reloaded);
        REQUIRE(reloaded.value());

        src.fail = true;
        auto failed = loader.reloadCache("x");
        REQUIRE(!failed);
        REQUIRE_THAT(failed.error(), ContainsSubstring("definition error"));
    }

    TEST_CASE("from definition loader reloads a resource in place", "[loader]")
    {
        DefSource src;
        ResFromDef loader{src.get()};

        auto res = loader.load("x").value();
        auto oldDef = loader.getDefinition(*res);
        REQUIRE(res->value == 1);

        auto reloaded = loader.reloadResource(*oldDef);
        REQUIRE(reloaded);
        REQUIRE(reloaded.value() == res);
        REQUIRE(res->value == 2);
        REQUIRE(loader.getDefinition(*res) != oldDef);
        Verify(Method(src.mock, forceLoadAsync)).Once();
    }

    TEST_CASE("from definition loader reload returns the load error", "[loader]")
    {
        DefSource src;
        ResFromDef loader{src.get()};

        auto res = loader.load("x").value();
        auto def = loader.getDefinition(*res);
        src.nextValue = -1;

        auto reloaded = loader.reloadResource(*def);
        REQUIRE(!reloaded);
        REQUIRE_THAT(reloaded.error(), ContainsSubstring("negative value"));
        REQUIRE(res->value == 1);
    }

    TEST_CASE("from definition loader reload of an unknown definition returns null", "[loader]")
    {
        DefSource src;
        ResFromDef loader{src.get()};

        Def unknown;
        auto reloaded = loader.reloadResource(unknown);
        REQUIRE(reloaded);
        REQUIRE(reloaded.value() == nullptr);
    }

    TEST_CASE("multi from definition loader reloads using the loader that has the resource", "[loader]")
    {
        DefSource srcA;
        DefSource srcB;
        ResFromDef a{srcA.get()};
        ResFromDef b{srcB.get()};
        MultiResFromDef multi{a, b};

        auto res = b.load("x").value();
        auto def = b.getDefinition(*res);

        auto reloaded = multi.reloadResource(*def);
        REQUIRE(reloaded);
        REQUIRE(reloaded.value() == res);
        REQUIRE(res->value == 2);
    }

    TEST_CASE("multi from definition loader reload of an unknown definition returns null", "[loader]")
    {
        DefSource srcA;
        DefSource srcB;
        ResFromDef a{srcA.get()};
        ResFromDef b{srcB.get()};
        MultiResFromDef multi{a, b};

        Def unknown;
        auto reloaded = multi.reloadResource(unknown);
        REQUIRE(reloaded);
        REQUIRE(reloaded.value() == nullptr);
    }

    TEST_CASE("multi from definition loader reload returns the load error", "[loader]")
    {
        DefSource srcA;
        DefSource srcB;
        ResFromDef a{srcA.get()};
        ResFromDef b{srcB.get()};
        MultiResFromDef multi{a, b};

        auto res = b.load("x").value();
        auto def = b.getDefinition(*res);
        srcB.nextValue = -1;

        auto reloaded = multi.reloadResource(*def);
        REQUIRE(!reloaded);
        REQUIRE_THAT(reloaded.error(), ContainsSubstring("negative value"));
    }

    TEST_CASE("multi from definition loader without loaders fails to reload", "[loader]")
    {
        MultiResFromDef multi;
        Def def;
        auto reloaded = multi.reloadResource(def);
        REQUIRE(!reloaded);
        REQUIRE_THAT(reloaded.error(), ContainsSubstring("no loaders found"));
    }

    TEST_CASE("multi from definition loader forces the whole chain", "[loader]")
    {
        DefSource srcA;
        srcA.fail = true;
        DefSource srcB;
        ResFromDef a{srcA.get()};
        ResFromDef b{srcB.get()};
        MultiResFromDef multi{a, b};

        auto first = multi.load("x");
        REQUIRE(first);
        auto forced = multi.forceLoad("x");
        REQUIRE(forced);
        REQUIRE(forced.value() != first.value());
        Verify(Method(srcB.mock, forceLoadAsync)).Once();
    }

    TEST_CASE("from definition loader reloadCache updates a live resource in place", "[loader]")
    {
        DefSource src;
        ResFromDef loader{src.get()};

        auto res = loader.load("x").value();
        REQUIRE(res->value == 1);

        auto reloaded = loader.reloadCache("x");
        REQUIRE(reloaded);
        REQUIRE(reloaded.value());
        REQUIRE(res->value == 2);
        REQUIRE(loader.load("x").value() == res);
        Verify(Method(src.mock, forceLoadAsync)).Once();
    }

    TEST_CASE("from definition loader reloadCache creates the resource when it is gone", "[loader]")
    {
        DefSource src;
        ResFromDef loader{src.get()};

        loader.load("x");
        auto reloaded = loader.reloadCache("x");
        REQUIRE(reloaded);
        REQUIRE(reloaded.value());
        REQUIRE(loader.isCached("x"));
    }

    TEST_CASE("from definition loader drops the replaced definition of an expired resource", "[loader]")
    {
        DefSource src;
        ResFromDef loader{src.get()};

        auto res = loader.load("x").value();
        auto oldDef = loader.getDefinition(*res);
        res.reset();
        REQUIRE(loader.forceLoad("x"));
        REQUIRE(!loader.isDefinitionCached(*oldDef));
    }

    TEST_CASE("from definition loader keeps the replaced definition of a live resource", "[loader]")
    {
        DefSource src;
        ResFromDef loader{src.get()};

        auto res = loader.load("x").value();
        auto oldDef = loader.getDefinition(*res);
        auto forced = loader.forceLoad("x");
        REQUIRE(forced);
        REQUIRE(loader.getDefinition(*res) == oldDef);
    }

    TEST_CASE("multi from definition loader reloadCache reloads where the resource is cached", "[loader]")
    {
        DefSource srcA;
        DefSource srcB;
        ResFromDef a{srcA.get()};
        ResFromDef b{srcB.get()};
        MultiResFromDef multi{a, b};

        auto res = b.load("x").value();
        auto reloaded = multi.reloadCache("x");
        REQUIRE(reloaded);
        REQUIRE(reloaded.value());
        REQUIRE(res->value == 2);
        REQUIRE(!a.isCached("x"));
    }

    TEST_CASE("multi from definition loader reloadCache loads when nothing is cached", "[loader]")
    {
        DefSource srcA;
        DefSource srcB;
        ResFromDef a{srcA.get()};
        ResFromDef b{srcB.get()};
        MultiResFromDef multi{a, b};

        auto reloaded = multi.reloadCache("x");
        REQUIRE(reloaded);
        REQUIRE(reloaded.value());
        REQUIRE(a.isCached("x"));
    }

    TEST_CASE("multi from definition loader reloadCache reports the errors", "[loader]")
    {
        DefSource srcA;
        srcA.fail = true;
        DefSource srcB;
        srcB.fail = true;
        ResFromDef a{srcA.get()};
        ResFromDef b{srcB.get()};
        MultiResFromDef multi{a, b};

        auto reloaded = multi.reloadCache("x");
        REQUIRE(!reloaded);
        REQUIRE_THAT(reloaded.error(), ContainsSubstring("definition error"));
    }

    TEST_CASE("from definition loader can be used from many threads", "[loader][threads]")
    {
        SafeDefLoader src;
        ResFromDef loader{src};

        auto failures = runConcurrently([&](size_t thread, size_t i)
        {
            switch((thread + i) % 6)
            {
            case 0:
                return static_cast<bool>(loader.load("x"));
            case 1:
                return static_cast<bool>(loader.forceLoad("x"));
            case 2:
                return static_cast<bool>(loader.reloadCache("x"));
            case 3:
                loader.releaseCache("x");
                return true;
            case 4:
                loader.pruneCache();
                return true;
            default:
                return loader.isCached("x") || true;
            }
        });
        REQUIRE(failures == 0);
    }

    TEST_CASE("cached loader can be used from many threads", "[loader][threads]")
    {
        SafeCountingLoader loader;

        auto failures = runConcurrently([&](size_t thread, size_t i)
        {
            switch((thread + i) % 5)
            {
            case 0:
                return static_cast<bool>(loader.load("x"));
            case 1:
                return static_cast<bool>(loader.forceLoad("x"));
            case 2:
                loader.releaseCache("x");
                return true;
            case 3:
                loader.pruneCache();
                return true;
            default:
                return loader.isCached("x") || true;
            }
        });
        REQUIRE(failures == 0);
    }
} // namespace darmok::tests
