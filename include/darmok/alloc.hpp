#pragma once

#include <bx/allocator.h>

#include <cstddef>
#include <cstdlib>
#include <new>
#include <type_traits>

namespace darmok
{
    /**
     * Adapts a bx::AllocatorI to the C++ standard allocator requirements
     * so it can be used with standard containers, e.g. std::vector<T, StdAllocator<T>>.
     * Without a bx allocator it falls back to the global malloc/free.
     *
     * The allocator travels with the container on copy, move and swap
     * so a buffer is always released by the allocator that created it.
     */
    template <typename T>
    class StdAllocator final
    {
      public:
        using value_type = T;
        using size_type = std::size_t;
        using difference_type = std::ptrdiff_t;
        using propagate_on_container_copy_assignment = std::true_type;
        using propagate_on_container_move_assignment = std::true_type;
        using propagate_on_container_swap = std::true_type;
        using is_always_equal = std::false_type;

        StdAllocator() noexcept = default;

        StdAllocator(bx::AllocatorI& alloc) noexcept
            : _alloc{&alloc}
        {
        }

        template <typename U>
        StdAllocator(const StdAllocator<U>& other) noexcept
            : _alloc{other.getBx()}
        {
        }

        [[nodiscard]] T* allocate(std::size_t n)
        {
            if(n == 0)
            {
                return nullptr;
            }
            auto const size = n * sizeof(T);
            if(size / sizeof(T) != n)
            {
                throw std::bad_array_new_length{};
            }
            void* ptr = _alloc == nullptr ? std::malloc(size) : bx::alloc(_alloc, size, alignof(T));
            if(ptr == nullptr)
            {
                throw std::bad_alloc{};
            }
            return static_cast<T*>(ptr);
        }

        void deallocate(T* ptr, std::size_t /*n*/) noexcept
        {
            if(ptr == nullptr)
            {
                return;
            }
            if(_alloc == nullptr)
            {
                std::free(ptr);
            }
            else
            {
                bx::free(_alloc, ptr, alignof(T));
            }
        }

        [[nodiscard]] bx::AllocatorI* getBx() const noexcept
        {
            return _alloc;
        }

        template <typename U>
        [[nodiscard]] bool operator==(const StdAllocator<U>& other) const noexcept
        {
            return _alloc == other.getBx();
        }

        template <typename U>
        [[nodiscard]] bool operator!=(const StdAllocator<U>& other) const noexcept
        {
            return !(*this == other);
        }

      private:
        bx::AllocatorI* _alloc{nullptr};
    };
} // namespace darmok
