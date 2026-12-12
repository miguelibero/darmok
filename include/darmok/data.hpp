#pragma once

#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/glm.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/task.hpp>

#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

#include <bgfx/bgfx.h>
#include <bx/bx.h>
#include <glm/gtc/type_ptr.hpp>

namespace bx
{
    struct AllocatorI;
}

namespace darmok
{
    class Data;

    class DARMOK_EXPORT DataView final
    {
      public:
        DataView(const void* ptr = nullptr, size_t size = 0) noexcept;
        DataView(std::string_view str) noexcept;
        DataView(const Data& data) noexcept;
        DataView(const bgfx::Memory& mem) noexcept;

        DataView(void* ptr, size_t size) noexcept;
        DataView(Data& data) noexcept;
        DataView(bgfx::Memory& mem) noexcept;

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

        [[nodiscard]] const void* ptr() const noexcept;
        [[nodiscard]] const void* end() const noexcept;
        [[nodiscard]] bool writable() const noexcept;
        [[nodiscard]] void* writePtr() const noexcept;
        [[nodiscard]] size_t size() const noexcept;
        [[nodiscard]] bool empty() const noexcept;
        [[nodiscard]] bool operator==(const DataView& other) const noexcept;
        [[nodiscard]] bool operator!=(const DataView& other) const noexcept;

        [[nodiscard]] std::string_view stringView(size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] DataView view(size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] const bgfx::Memory* makeRef(size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] const bgfx::Memory* copyMem(size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] std::string toHex(size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] std::string toHeader(std::string_view varName, size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] std::string toString() const noexcept;
        [[nodiscard]] expected<void, std::string> write(const std::filesystem::path& path) const noexcept;
        expected<size_t, std::string> write(std::istream& in) const noexcept;
        void fill(const DataView& data) noexcept;

        template <typename T>
        [[nodiscard]] static DataView fromStatic(const T& data) noexcept
        {
            return DataView(&data, sizeof(T));
        }

      private:
        const void* _ptr;
        size_t _size;
        bool _writable;

        DataView(const void* ptr, size_t size, bool writable) noexcept;
        size_t fixOffset(size_t offset, void*& ptr) const noexcept;
        [[nodiscard]] size_t fixSize(size_t size, size_t offset = 0) const noexcept;
    };

    class DARMOK_EXPORT Data final
    {
      public:
        Data(const OptionalRef<bx::AllocatorI>& alloc) noexcept;
        Data(size_t size = 0, const OptionalRef<bx::AllocatorI>& alloc = nullptr) noexcept;
        Data(const void* ptr, size_t size, const OptionalRef<bx::AllocatorI>& alloc = nullptr) noexcept;
        ~Data() noexcept;

        template <typename T>
        Data(const std::vector<T>& v, const OptionalRef<bx::AllocatorI>& alloc = nullptr) noexcept
            : Data(v.empty() ? nullptr : &v.front(), sizeof(T) * v.size(), alloc)
        {
        }

        template <glm::length_t L, typename T, glm::qualifier Q = glm::defaultp>
        Data(const glm::vec<L, T, Q>& v, const OptionalRef<bx::AllocatorI>& alloc = nullptr) noexcept
            : Data(glm::value_ptr(v), L * sizeof(T), alloc)
        {
        }

        template <glm::length_t L1, glm::length_t L2, typename T, glm::qualifier Q = glm::defaultp>
        Data(const glm::mat<L1, L2, T, Q>& v, const OptionalRef<bx::AllocatorI>& alloc = nullptr) noexcept
            : Data(glm::value_ptr(v), L1 * L2 * sizeof(T), alloc)
        {
        }

        Data(const Data& other) noexcept;
        Data& operator=(const Data& other) noexcept;
        Data(const DataView& other, const OptionalRef<bx::AllocatorI>& alloc = nullptr) noexcept;
        Data& operator=(const DataView& other) noexcept;
        Data(Data&& other) noexcept;
        Data& operator=(Data&& other) noexcept;
        Data(std::string_view str, const OptionalRef<bx::AllocatorI>& alloc = nullptr) noexcept;
        Data& operator=(std::string_view str) noexcept;
        Data& operator=(const char* str) noexcept;

        [[nodiscard]] void* ptr() const noexcept;
        [[nodiscard]] void* end() const noexcept;
        [[nodiscard]] size_t size() const noexcept;
        [[nodiscard]] bool empty() const noexcept;

        [[nodiscard]] bool operator==(const Data& other) const noexcept;
        [[nodiscard]] bool operator!=(const Data& other) const noexcept;

        [[nodiscard]] std::string_view stringView(size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] DataView view(size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] DataView view(size_t offset = 0, size_t size = -1) noexcept;
        [[nodiscard]] const bgfx::Memory* makeRef(size_t offset = 0, size_t size = -1) const noexcept;
        [[nodiscard]] const bgfx::Memory* copyMem(size_t offset = 0, size_t size = -1) const noexcept;

        void release() noexcept;
        void clear() noexcept;
        void resize(size_t size) noexcept;
        void fill(const DataView& data) noexcept;

        [[nodiscard]] std::string toString() const noexcept;
        [[nodiscard]] static Data fromHex(std::string_view hex, const OptionalRef<bx::AllocatorI>& alloc = nullptr);
        [[nodiscard]] static expected<Data, std::string> fromFile(const std::filesystem::path& path, const OptionalRef<bx::AllocatorI>& alloc = nullptr);

        struct AsyncReadConfig final
        {
            OptionalRef<bx::AllocatorI> alloc;
            size_t blockSize{1024 * 1024};
            OptionalRef<ICallQueue> queue;
        };

        [[nodiscard]] static Task<expected<Data, std::string>> fromFileAsync(std::stop_token stop, const std::filesystem::path& path, const AsyncReadConfig& config);
        // clang rejects `= {}` here: the nested default member initializers are not complete yet
        [[nodiscard]] static Task<expected<Data, std::string>> fromFileAsync(std::stop_token stop, const std::filesystem::path& path);

      private:
        void* _ptr;
        size_t _size;
        OptionalRef<bx::AllocatorI> _alloc;

        static void* malloc(size_t size, const OptionalRef<bx::AllocatorI>& alloc) noexcept;
    };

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
DARMOK_EXPORT std::istream& operator>>(std::istream& in, darmok::Data const& data);
