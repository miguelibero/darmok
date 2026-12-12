#pragma once

#include <darmok/alloc.hpp>
#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/glm.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/task.hpp>

#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <span>
#include <string>
#include <unordered_set>
#include <vector>

#include <bgfx/bgfx.h>
#include <bx/bx.h>
#include <glm/gtc/type_ptr.hpp>

namespace darmok
{
    class Data;

    class DataView;

    /**
     * Read-only operations shared by Data and DataView.
     * The derived class only has to provide a const span() returning std::span<const uint8_t>.
     */
    template <typename Derived>
    class DataOps
    {
      public:
        [[nodiscard]] const void* ptr() const noexcept
        {
            return derived().span().data();
        }

        [[nodiscard]] const void* end() const noexcept
        {
            auto const bytes = derived().span();
            return bytes.data() + bytes.size();
        }

        [[nodiscard]] size_t size() const noexcept
        {
            return derived().span().size();
        }

        [[nodiscard]] bool empty() const noexcept
        {
            return derived().span().empty();
        }

        [[nodiscard]] std::string_view stringView(size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] DataView view(size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] const bgfx::Memory* makeRef(size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] const bgfx::Memory* copyMem(size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] std::string toHex(size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] std::string toHeader(std::string_view varName, size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] std::string toString() const noexcept;
        [[nodiscard]] expected<void, std::string> write(const std::filesystem::path& path) const noexcept;

        // hidden friend, a namespace level operator== would hide the global ones from code inside darmok
        template <typename Other>
        [[nodiscard]] friend bool operator==(const DataOps& a, const DataOps<Other>& b) noexcept
        {
            return a.size() == b.size() && (a.empty() || std::memcmp(a.ptr(), b.ptr(), a.size()) == 0);
        }

      private:
        [[nodiscard]] const Derived& derived() const noexcept
        {
            return static_cast<const Derived&>(*this);
        }

        // clamps the range to the data, an offset past the end gives an empty range
        [[nodiscard]] std::span<const uint8_t> subspan(size_t offset, size_t size) const noexcept;
    };

    // read-only non-owning view over a range of bytes
    class DARMOK_EXPORT DataView final : public DataOps<DataView>
    {
      public:
        DataView(const void* ptr = nullptr, size_t size = 0) noexcept;
        DataView(std::string_view str) noexcept;
        DataView(const Data& data) noexcept;
        DataView(const bgfx::Memory& mem) noexcept;
        DataView(const bgfx::TransientVertexBuffer& buffer) noexcept;
        DataView(const bgfx::TransientIndexBuffer& buffer) noexcept;
        DataView(std::span<const uint8_t> span) noexcept;
        DataView(std::span<uint8_t> span) noexcept;

        template <typename T>
        DataView(const std::vector<T>& v) noexcept
            : DataView(v.empty() ? nullptr : &v.front(), sizeof(T) * v.size())
        {
        }

        template <glm::length_t L, typename T, glm::qualifier Q = glm::defaultp>
        DataView(const glm::vec<L, T, Q>& v) noexcept
            : DataView(glm::value_ptr(v), L * sizeof(T))
        {
        }

        template <glm::length_t L1, glm::length_t L2, typename T, glm::qualifier Q = glm::defaultp>
        DataView(const glm::mat<L1, L2, T, Q>& v) noexcept
            : DataView(glm::value_ptr(v), L1 * L2 * sizeof(T))
        {
        }

        [[nodiscard]] std::span<const uint8_t> span() const noexcept;

        // repeats src over this view, the last repetition is truncated.
        // The view must have been created over writable memory (e.g. a Data or a bgfx buffer)
        void fill(const DataView& src) const noexcept;

        template <typename T>
        [[nodiscard]] static DataView fromStatic(const T& data) noexcept
        {
            return DataView(&data, sizeof(T));
        }

      private:
        std::span<const uint8_t> _span;
    };


    class DARMOK_EXPORT Data final : public DataOps<Data>
    {
      public:
        using Allocator = StdAllocator<uint8_t>;

        Data(const OptionalRef<bx::AllocatorI>& alloc);
        Data(size_t size = 0, const OptionalRef<bx::AllocatorI>& alloc = nullptr);
        Data(const void* ptr, size_t size, const OptionalRef<bx::AllocatorI>& alloc = nullptr);

        template <typename T>
        Data(const std::vector<T>& v, const OptionalRef<bx::AllocatorI>& alloc = nullptr)
            : Data(v.empty() ? nullptr : &v.front(), sizeof(T) * v.size(), alloc)
        {
        }

        template <glm::length_t L, typename T, glm::qualifier Q = glm::defaultp>
        Data(const glm::vec<L, T, Q>& v, const OptionalRef<bx::AllocatorI>& alloc = nullptr)
            : Data(glm::value_ptr(v), L * sizeof(T), alloc)
        {
        }

        template <glm::length_t L1, glm::length_t L2, typename T, glm::qualifier Q = glm::defaultp>
        Data(const glm::mat<L1, L2, T, Q>& v, const OptionalRef<bx::AllocatorI>& alloc = nullptr)
            : Data(glm::value_ptr(v), L1 * L2 * sizeof(T), alloc)
        {
        }

        Data(const Data& other) = default;
        Data& operator=(const Data& other) = default;
        Data(Data&& other) noexcept = default;
        Data& operator=(Data&& other) noexcept = default;
        ~Data() = default;

        // like std::string from std::string_view, a view is only copied into a Data explicitly
        explicit Data(const DataView& other, const OptionalRef<bx::AllocatorI>& alloc = nullptr);
        Data& operator=(const DataView& other);
        Data(std::string_view str, const OptionalRef<bx::AllocatorI>& alloc = nullptr);
        Data& operator=(std::string_view str);
        Data& operator=(const char* str);

        using DataOps::ptr;
        using DataOps::end;
        [[nodiscard]] void* ptr() noexcept;
        [[nodiscard]] void* end() noexcept;
        [[nodiscard]] std::span<uint8_t> span() noexcept;
        [[nodiscard]] std::span<const uint8_t> span() const noexcept;

        void clear() noexcept;
        void resize(size_t size);
        void fill(const DataView& data) noexcept;
        // reads at most size bytes from the stream into the data starting at offset, returns the amount read
        size_t read(std::istream& in, size_t offset = 0, size_t size = -1) noexcept;

        [[nodiscard]] static Data fromHex(std::string_view hex, const OptionalRef<bx::AllocatorI>& alloc = nullptr);
        [[nodiscard]] static expected<Data, std::string> fromFile(const std::filesystem::path& path, const OptionalRef<bx::AllocatorI>& alloc = nullptr);

        struct AsyncReadConfig final
        {
            OptionalRef<bx::AllocatorI> alloc;
            size_t blockSize{1024 * 1024};
            OptionalRef<ICallQueue> queue;
        };

        [[nodiscard]] static Task<expected<Data, std::string>> fromFileAsync(std::stop_token stop, const std::filesystem::path& path, const AsyncReadConfig& config = {});

      private:
        std::vector<uint8_t, Allocator> _bytes;
    };

    extern template class DARMOK_EXPORT DataOps<DataView>;
    extern template class DARMOK_EXPORT DataOps<Data>;

    class DARMOK_EXPORT BX_NO_VTABLE IDataLoader
    {
      public:
        using Resource = Data;
        virtual ~IDataLoader() = default;

        [[nodiscard]] expected<Data, std::string> load(const std::filesystem::path& path) noexcept
        {
            try
            {
                auto outcome = blockOn(loadAsync(std::stop_token{}, path));
                if(!outcome)
                {
                    return unexpected<std::string>{"stopped"};
                }
                return std::move(outcome).value();
            }
            catch(const std::exception& ex)
            {
                return unexpected<std::string>{ex.what()};
            }
        }

        [[nodiscard]] virtual Task<expected<Data, std::string>> loadAsync(std::stop_token, std::filesystem::path path) = 0;
    };

    class DARMOK_EXPORT FileDataLoader final : public IDataLoader
    {
      public:
        using Resource = Data;
        FileDataLoader(const OptionalRef<bx::AllocatorI>& alloc = nullptr);

        bool setBasePath(const std::filesystem::path& path) noexcept;
        bool addRootPath(const std::filesystem::path& path) noexcept;
        bool removeRootPath(const std::filesystem::path& path) noexcept;
        [[nodiscard]] bool getAbsolutePathsAllowed() const noexcept;
        void setAbsolutePathsAllowed(bool allowed) noexcept;

        void setWorkCallQueue(OptionalRef<ICallQueue> queue) noexcept;

        void setBlockSize(size_t size) noexcept;
        [[nodiscard]] size_t getBlockSize() const noexcept;

        [[nodiscard]] Task<expected<Data, std::string>> loadAsync(std::stop_token /*unused*/, std::filesystem::path path) override;

      private:
        OptionalRef<ICallQueue> _queue;
        std::filesystem::path _basePath;
        std::unordered_set<std::filesystem::path> _rootPaths;
        OptionalRef<bx::AllocatorI> _alloc;
        bool _absolutePathsAllowed{true};
        size_t _blockSize{DefaultBlockSize};
        static constexpr size_t DefaultBlockSize = 1024 * 1024;

        [[nodiscard]] expected<std::filesystem::path, std::string> resolvePath(const std::filesystem::path& path) const noexcept;
        static bool isSubpath(const std::filesystem::path& base, const std::filesystem::path& path) noexcept;
    };
} // namespace darmok

DARMOK_EXPORT std::ostream& operator<<(std::ostream& out, const darmok::DataView& data);
DARMOK_EXPORT std::istream& operator>>(std::istream& in, darmok::Data& data);
