#include <catch2/catch_test_macros.hpp>
#include <darmok/alloc.hpp>
#include <darmok/data.hpp>

#include <bx/allocator.h>

#include <vector>

namespace darmok::tests
{
    namespace
    {
        struct CountingAllocator final : public bx::AllocatorI
        {
            size_t allocs{0};
            size_t frees{0};

            void* realloc(void* ptr, size_t size, size_t align, const char* file, uint32_t line) override
            {
                if(ptr == nullptr && size > 0)
                {
                    ++allocs;
                }
                else if(size == 0)
                {
                    ++frees;
                }
                return _impl.realloc(ptr, size, align, file, line);
            }

            bx::DefaultAllocator _impl;
        };
    }

    TEST_CASE("std allocator uses the bx allocator", "[alloc]")
    {
        CountingAllocator alloc;
        {
            std::vector<uint8_t, StdAllocator<uint8_t>> v{StdAllocator<uint8_t>{alloc}};
            v.resize(100);
            REQUIRE(alloc.allocs >= 1);
            auto copy = v;
            REQUIRE(copy.get_allocator() == v.get_allocator());
            auto moved = std::move(copy);
            REQUIRE(moved.size() == 100);
        }
        REQUIRE(alloc.allocs == alloc.frees);
    }

    TEST_CASE("data uses the bx allocator", "[alloc]")
    {
        CountingAllocator alloc;
        {
            Data data{16, alloc};
            Data copy{data};
            copy = Data{std::string_view{"abc"}, alloc};
            REQUIRE(copy.stringView(0, 3) == "abc");
        }
        REQUIRE(alloc.allocs > 0);
        REQUIRE(alloc.allocs == alloc.frees);
    }
} // namespace darmok::tests
