#include <darmok/data.hpp>
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/task.hpp>

#include <bgfx/bgfx.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <istream>
#include <new>
#include <ostream>
#include <sstream>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>

namespace darmok
{
    DataView::DataView(const void* ptr, size_t size) noexcept
        : _span{static_cast<const uint8_t*>(ptr), ptr == nullptr ? 0 : size}
    {
    }

    DataView::DataView(std::string_view str) noexcept
        : DataView(str.data(), str.size())
    {
    }

    DataView::DataView(const Data& data) noexcept
        : _span{data.span()}
    {
    }

    DataView::DataView(const bgfx::Memory& mem) noexcept
        : DataView(mem.data, mem.size)
    {
    }

    DataView::DataView(const bgfx::TransientVertexBuffer& buffer) noexcept
        : DataView(buffer.data, buffer.size)
    {
    }

    DataView::DataView(const bgfx::TransientIndexBuffer& buffer) noexcept
        : DataView(buffer.data, buffer.size)
    {
    }

    DataView::DataView(std::span<const uint8_t> span) noexcept
        : _span{span}
    {
    }

    DataView::DataView(std::span<uint8_t> span) noexcept
        : _span{span}
    {
    }

    std::span<const uint8_t> DataView::span() const noexcept
    {
        return _span;
    }

    namespace
    {
        Data::Allocator makeAllocator(const OptionalRef<bx::AllocatorI>& alloc) noexcept
        {
            return alloc ? Data::Allocator{*alloc} : Data::Allocator{};
        }

        struct ScopedFile final
        {
            FILE* _fh;
            ScopedFile(FILE* fh) noexcept
                : _fh{fh}
            {
            }

            ScopedFile(const ScopedFile&) = delete;
            ScopedFile& operator=(const ScopedFile&) = delete;

            ScopedFile(ScopedFile&& other) noexcept
                : _fh{std::exchange(other._fh, nullptr)}
            {
            }

            void close() noexcept
            {
                if(_fh != nullptr)
                {
                    std::fclose(_fh);
                    _fh = nullptr;
                }
            }

            ScopedFile& operator=(ScopedFile&& other) noexcept
            {
                if(this != &other)
                {
                    close();
                    _fh = std::exchange(other._fh, nullptr);
                }
                return *this;
            }

            ~ScopedFile() noexcept
            {
                close();
            }

            operator FILE*() const noexcept
            {
                return _fh;
            }

            [[nodiscard]] static std::expected<ScopedFile, std::string> open(const std::filesystem::path& path, const char* mode) noexcept
            {
                FILE* fh = nullptr;
#ifdef _MSC_VER
                auto err = fopen_s(&fh, path.string().c_str(), mode);
#else
                fh = std::fopen(path.string().c_str(), mode);
                int err = 0;
                if(fh == nullptr)
                {
                    err = errno;
                }
#endif
                if(err != 0)
                {
                    return unexpected<std::string>{std::strerror(err)};
                }
                return ScopedFile{fh};
            }
        };

        // gets the size of an open file, leaving it at the start
        expected<size_t, std::string> getFileSize(FILE* fh, const std::filesystem::path& path) noexcept
        {
            if(std::fseek(fh, 0, SEEK_END) != 0)
            {
                return unexpected<std::string>{"failed to seek to end of file: " + path.string()};
            }
            auto const size = std::ftell(fh);
            if(size < 0)
            {
                return unexpected<std::string>{"failed to get the size of " + path.string()};
            }
            if(std::fseek(fh, 0, SEEK_SET) != 0)
            {
                return unexpected<std::string>{"failed to seek to beginning of file: " + path.string()};
            }
            return static_cast<size_t>(size);
        }

        int hexValue(char c) noexcept
        {
            if(c >= '0' && c <= '9')
            {
                return c - '0';
            }
            if(c >= 'a' && c <= 'f')
            {
                return c - 'a' + 10;
            }
            if(c >= 'A' && c <= 'F')
            {
                return c - 'A' + 10;
            }
            return -1;
        }
    } // namespace

    template <typename Derived>
    std::span<const uint8_t> DataOps<Derived>::subspan(size_t offset, size_t size) const noexcept
    {
        auto const bytes = derived().span();
        // an offset past the end gives an empty range, a size of -1 or too big goes to the end
        offset = std::min(offset, bytes.size());
        size = std::min(size, bytes.size() - offset);
        return bytes.subspan(offset, size);
    }

    template <typename Derived>
    std::string DataOps<Derived>::toString() const noexcept
    {
        // raw bytes, not hex
        return std::string{stringView()};
    }

    template <typename Derived>
    expected<void, std::string> DataOps<Derived>::write(const std::filesystem::path& path) const noexcept
    {
        auto result = ScopedFile::open(path, "wb");
        if(!result)
        {
            return unexpected<std::string>{result.error()};
        }
        auto fh = std::move(result.value());
        std::fwrite(derived().span().data(), sizeof(uint8_t), derived().span().size(), fh);
        return {};
    }

    template <typename Derived>
    std::string DataOps<Derived>::toHex(size_t offset, size_t size) const noexcept
    {
        auto const bytes = subspan(offset, size);
        std::stringstream ss;
        ss << std::hex << std::setfill('0');
        for(auto const byte : bytes)
        {
            ss << std::setw(2) << static_cast<int>(byte);
        }
        return ss.str();
    }

    template <typename Derived>
    std::string DataOps<Derived>::toHeader(std::string_view varName, size_t offset, size_t size) const noexcept
    {
        auto const bytes = subspan(offset, size);
        size = bytes.size();

        std::string fixVarName(varName);
        std::ranges::replace(fixVarName, '.', '_');
        std::stringstream ss;

        ss << "#include <cstdint>\n\n";
        ss << "static const uint8_t " << fixVarName << "[" << size << "] = " << '\n';
        ss << "{" << '\n';
        ss << std::hex << std::setfill('0');
        size_t i = 0;
        for(; i < size; ++i)
        {
            if(i % 16 == 0)
            {
                ss << "  ";
            }
            ss << "0x" << std::setw(2) << static_cast<int>(bytes[i]);
            if(i < size - 1)
            {
                ss << ", ";
            }
            if(i % 16 == 15)
            {
                ss << '\n';
            }
        }
        if(i % 16 != 0)
        {
            ss << '\n';
        }
        ss << "};" << '\n';
        return ss.str();
    }

    template <typename Derived>
    std::string_view DataOps<Derived>::stringView(size_t offset, size_t size) const noexcept
    {
        auto const bytes = subspan(offset, size);
        return std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    }

    template <typename Derived>
    DataView DataOps<Derived>::view(size_t offset, size_t size) const noexcept
    {
        return DataView{subspan(offset, size)};
    }

    template <typename Derived>
    const bgfx::Memory* DataOps<Derived>::makeRef(size_t offset, size_t size) const noexcept
    {
        auto const bytes = subspan(offset, size);
        if(bytes.empty())
        {
            return nullptr;
        }
        return bgfx::makeRef(bytes.data(), static_cast<uint32_t>(bytes.size()));
    }

    template <typename Derived>
    const bgfx::Memory* DataOps<Derived>::copyMem(size_t offset, size_t size) const noexcept
    {
        auto const bytes = subspan(offset, size);
        if(bytes.empty())
        {
            return nullptr;
        }
        return bgfx::copy(bytes.data(), static_cast<uint32_t>(bytes.size()));
    }

    void DataView::fill(const DataView& src) const noexcept
    {
        if(src.empty())
        {
            return;
        }
        auto* dst = const_cast<uint8_t*>(_span.data());
        for(size_t offset = 0; offset < _span.size(); offset += src.size())
        {
            auto const count = std::min(src.size(), _span.size() - offset);
            std::memcpy(dst + offset, src.ptr(), count);
        }
    }

    template class DARMOK_EXPORT DataOps<DataView>;
    template class DARMOK_EXPORT DataOps<Data>;

    Data::Data(size_t size, const OptionalRef<bx::AllocatorI>& alloc)
        : _bytes(size, makeAllocator(alloc))
    {
    }

    Data::Data(const OptionalRef<bx::AllocatorI>& alloc)
        : _bytes(makeAllocator(alloc))
    {
    }

    Data::Data(const void* ptr, size_t size, const OptionalRef<bx::AllocatorI>& alloc)
        : _bytes(makeAllocator(alloc))
    {
        if(ptr != nullptr && size > 0)
        {
            auto const* bytes = static_cast<const uint8_t*>(ptr);
            _bytes.assign(bytes, bytes + size);
        }
    }

    void* Data::ptr() noexcept
    {
        return _bytes.data();
    }

    void* Data::end() noexcept
    {
        return _bytes.data() + _bytes.size();
    }

    std::span<uint8_t> Data::span() noexcept
    {
        return _bytes;
    }

    std::span<const uint8_t> Data::span() const noexcept
    {
        return _bytes;
    }

    void Data::clear() noexcept
    {
        // releases the memory, keeping the allocator
        _bytes = std::vector<uint8_t, Allocator>{_bytes.get_allocator()};
    }

    void Data::resize(size_t size)
    {
        _bytes.resize(size);
    }

    void Data::fill(const DataView& data) noexcept
    {
        view().fill(data);
    }

    size_t Data::read(std::istream& in, size_t offset, size_t size) noexcept
    {
        offset = std::min(offset, _bytes.size());
        size = std::min(size, _bytes.size() - offset);
        if(size == 0)
        {
            return 0;
        }
        in.read(reinterpret_cast<char*>(_bytes.data() + offset), static_cast<std::streamsize>(size));
        return static_cast<size_t>(in.gcount());
    }

    Data Data::fromHex(std::string_view hex, const OptionalRef<bx::AllocatorI>& alloc)
    {
        Data data{alloc};
        data._bytes.reserve(hex.size() / 2);
        int high = -1;
        for(auto const c : hex)
        {
            if(std::isspace(static_cast<unsigned char>(c)) != 0)
            {
                continue;
            }
            auto const value = hexValue(c);
            if(value < 0)
            {
                // stop at the first invalid character
                break;
            }
            if(high < 0)
            {
                high = value;
            }
            else
            {
                data._bytes.push_back(static_cast<uint8_t>(high << 4 | value));
                high = -1;
            }
        }
        return data;
    }

    expected<Data, std::string> Data::fromFile(const std::filesystem::path& path, const OptionalRef<bx::AllocatorI>& alloc)
    {
        auto result = ScopedFile::open(path, "rb");
        if(!result)
        {
            return unexpected<std::string>{"failed to open file: " + result.error()};
        }
        auto fh = std::move(result).value();
        auto sizeResult = getFileSize(fh, path);
        if(!sizeResult)
        {
            return unexpected<std::string>{std::move(sizeResult).error()};
        }
        auto const size = sizeResult.value();
        Data data{alloc};
        try
        {
            data.resize(size);
        }
        catch(const std::bad_alloc&)
        {
            return unexpected<std::string>{"failed to allocate memory to read " + path.string()};
        }
        if(size > 0 && std::fread(data.ptr(), 1, size, fh) != size)
        {
            return unexpected<std::string>{"failed to read " + path.string()};
        }
        return data;
    }

    Task<expected<Data, std::string>> Data::fromFileAsync(std::stop_token stop, const std::filesystem::path& path, const AsyncReadConfig& config)
    {
        co_await scheduleOn(config.queue);

        auto result = ScopedFile::open(path, "rb");
        if(!result)
        {
            co_return unexpected<std::string>{"could not open " + path.string()};
        }
        auto fh = std::move(result).value();

        auto sizeResult = getFileSize(fh, path);
        if(!sizeResult)
        {
            co_return unexpected<std::string>{std::move(sizeResult).error()};
        }
        auto const size = sizeResult.value();

        Data data{size, config.alloc};
        auto const block = config.blockSize == 0 ? size : config.blockSize;

        size_t offset = 0;
        while(offset < size)
        {
            auto const count = std::min(block, size - offset);
            auto const read = std::fread(data.span().data() + offset, 1, count, fh);

            if(read != count)
            {
                co_return unexpected<std::string>{"failed to read " + path.string()};
            }

            offset += read;

            if(offset < size)
            {
                co_await scheduleOn(config.queue);
            }
        }

        co_return std::move(data);
    }

    Data::Data(const DataView& other, const OptionalRef<bx::AllocatorI>& alloc)
        : Data(other.ptr(), other.size(), alloc)
    {
    }

    Data& Data::operator=(const DataView& other)
    {
        auto const size = other.size();
        // the view may point into this data, so copy with memmove
        resize(size);
        if(size > 0)
        {
            std::memmove(_bytes.data(), other.ptr(), size);
        }
        return *this;
    }

    Data::Data(std::string_view str, const OptionalRef<bx::AllocatorI>& alloc)
        : Data(alloc)
    {
        *this = str;
    }

    Data& Data::operator=(std::string_view str)
    {
        auto const strSize = str.size() + 1;
        if(_bytes.size() < strSize)
        {
            resize(strSize);
        }
        std::memmove(_bytes.data(), str.data(), str.size());
        _bytes[str.size()] = 0;
        return *this;
    }

    Data& Data::operator=(const char* str)
    {
        return operator=(std::string_view(str));
    }

    [[nodiscard]] expected<Data, std::string> IDataLoader::load(const std::filesystem::path& path) noexcept
    {
        return catchExceptions([&] -> expected<Data, std::string>
        {
            auto outcome = blockOn(loadAsync(std::stop_token{}, path));
            if(!outcome)
            {
                return unexpected<std::string>{"stopped"};
            }
            return std::move(outcome).value();
        });
    }

    FileDataLoader::FileDataLoader(const OptionalRef<bx::AllocatorI>& alloc)
        : _alloc{alloc}
    {
    }

    void FileDataLoader::setBlockSize(size_t size) noexcept
    {
        _blockSize = size;
    }

    size_t FileDataLoader::getBlockSize() const noexcept
    {
        return _blockSize;
    }

    bool FileDataLoader::setBasePath(const std::filesystem::path& path) noexcept
    {
        if(_basePath == path)
        {
            return false;
        }
        _basePath = path;
        return true;
    }

    bool FileDataLoader::addRootPath(const std::filesystem::path& path) noexcept
    {
        if(_rootPaths.contains(path))
        {
            return false;
        }
        _rootPaths.insert(path);
        return true;
    }
    bool FileDataLoader::removeRootPath(const std::filesystem::path& path) noexcept
    {
        return _rootPaths.erase(path) != 0U;
    }

    bool FileDataLoader::getAbsolutePathsAllowed() const noexcept
    {
        return _absolutePathsAllowed;
    }

    void FileDataLoader::setAbsolutePathsAllowed(bool allowed) noexcept
    {
        _absolutePathsAllowed = allowed;
    }

    bool FileDataLoader::isSubpath(const std::filesystem::path& base, const std::filesystem::path& path) noexcept
    {
        auto const rel = path.lexically_relative(base);

        if(rel.empty())
        {
            return false;
        }

        auto const itr = rel.begin();
        return itr == rel.end() || *itr != "..";
    }

    void FileDataLoader::setWorkCallQueue(OptionalRef<ICallQueue> queue) noexcept
    {
        _queue = queue;
    }

    Task<expected<Data, std::string>> FileDataLoader::loadAsync(std::stop_token stop, std::filesystem::path path)
    {
        auto pathResult = resolvePath(path);
        if(!pathResult)
        {
            co_return unexpected<std::string>{std::move(pathResult).error()};
        }
        auto const& file = pathResult.value();
        co_return co_await Data::fromFileAsync(stop, file, {_blockSize, _alloc, _queue});
    }

    expected<std::filesystem::path, std::string> FileDataLoader::resolvePath(const std::filesystem::path& path) const noexcept
    {
        if(path.is_absolute())
        {
            if(_absolutePathsAllowed)
            {
                return path;
            }
            for(const auto& rootPath : _rootPaths)
            {
                auto const basePath = rootPath / _basePath;
                if(isSubpath(basePath, path))
                {
                    return path;
                }
            }
            return unexpected<std::string>{"paths outside of root"};
        }
        auto const fpath = (_basePath / path).relative_path().lexically_normal();
        if(!_absolutePathsAllowed && !fpath.empty() && *fpath.begin() == "..")
        {
            // a relative path must not escape the root paths either
            return unexpected<std::string>{"paths outside of root"};
        }
        for(const auto& rootPath : _rootPaths)
        {
            auto combPath = rootPath / fpath;
            std::error_code ec;
            if(std::filesystem::exists(combPath, ec))
            {
                return combPath;
            }
        }
        return unexpected<std::string>{std::string{"path "} + path.string() + " does not exist"};
    }

} // namespace darmok

std::ostream& operator<<(std::ostream& out, const darmok::DataView& data)
{
    out.write(static_cast<const char*>(data.ptr()), data.size());
    return out;
}

std::istream& operator>>(std::istream& in, darmok::Data& data)
{
    data.read(in);
    return in;
}
