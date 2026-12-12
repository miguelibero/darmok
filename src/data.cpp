#include <algorithm>
#include <darmok/data.hpp>
#include <darmok/string.hpp>

#include <bx/allocator.h>
#include <bx/file.h>

#include <algorithm>
#include <bgfx/bgfx.h>
#include <bx/bx.h>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/task.hpp>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <ios>
#include <istream>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace darmok
{
    DataView::DataView(const void* ptr, size_t size, bool writable) noexcept
        : _ptr{ptr}, _size{size}, _writable{writable}
    {
    }

    DataView::DataView(const void* ptr, size_t size) noexcept
        : DataView(ptr, size, false)
    {
    }

    DataView::DataView(void* ptr, size_t size) noexcept
        : DataView(ptr, size, true)
    {
    }

    DataView::DataView(std::string_view str) noexcept
        : DataView(str.data(), str.size(), false)
    {
    }

    DataView::DataView(Data& data) noexcept
        : DataView(data.ptr(), data.size(), true)
    {
    }

    DataView::DataView(bgfx::Memory& mem) noexcept
        : DataView(mem.data, mem.size, true)
    {
    }

    DataView::DataView(const Data& data) noexcept
        : DataView(data.ptr(), data.size(), false)
    {
    }

    DataView::DataView(const bgfx::Memory& mem) noexcept
        : DataView(mem.data, mem.size, false)
    {
    }

    bool DataView::writable() const noexcept
    {
        return _writable;
    }

    void* DataView::writePtr() const noexcept
    {
        return _writable ? const_cast<void*>(_ptr) : nullptr;
    }

    const void* DataView::ptr() const noexcept
    {
        return _ptr;
    }

    const void* DataView::end() const noexcept
    {
        return static_cast<const uint8_t*>(_ptr) + _size;
    }

    size_t DataView::size() const noexcept
    {
        return _size;
    }

    bool DataView::empty() const noexcept
    {
        return _ptr == nullptr || _size == 0;
    }

    bool DataView::operator==(const DataView& other) const noexcept
    {
        if(_size != other._size)
        {
            return false;
        }
        return std::memcmp(_ptr, other._ptr, _size) == 0;
    }

    bool DataView::operator!=(const DataView& other) const noexcept
    {
        return !(*this == other);
    }

    std::string DataView::toString() const noexcept
    {
        // raw bytes, not hex
        return std::string{stringView()};
    }

    expected<size_t, std::string> DataView::write(std::istream& in) const noexcept
    {
        if(!_writable)
        {
            return unexpected<std::string>{"data view is read-only"};
        }
        if(empty())
        {
            return size_t{0};
        }
        in.read(static_cast<char*>(writePtr()), static_cast<std::streamsize>(_size));
        return static_cast<size_t>(in.gcount());
    }

    struct ScopedFileCloser final
    {
        ScopedFileCloser(FILE* fh) noexcept
            : _fh{fh}
        {
        }
        ~ScopedFileCloser() noexcept
        {
            if(_fh != nullptr)
            {
                std::fclose(_fh);
            }
        }
        FILE* _fh;
    };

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
            : _fh{ std::exchange(other._fh, nullptr) }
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

    expected<void, std::string> DataView::write(const std::filesystem::path& path) const noexcept
    {
        auto result = ScopedFile::open(path, "wb");
        if(!result)
        {
            return unexpected<std::string>{result.error()};
        }
        auto fh = std::move(result.value());
        std::fwrite(_ptr, sizeof(uint8_t), _size, fh);
        return {};
    }

    std::string DataView::toHex(size_t offset, size_t size) const noexcept
    {
        void* ptr = nullptr;
        offset = fixOffset(offset, ptr);
        size = fixSize(size, offset);
        std::stringstream ss;
        ss << std::hex << std::setfill('0');
        for(size_t i = 0; i < size; i++)
        {
            ss << std::setw(2) << static_cast<int>((static_cast<uint8_t*>(ptr))[i]);
        }
        return ss.str();
    }

    std::string DataView::toHeader(std::string_view varName, size_t offset, size_t size) const noexcept
    {
        void* ptr = nullptr;
        offset = fixOffset(offset, ptr);
        size = fixSize(size, offset);
        auto const* uptr = static_cast<uint8_t*>(ptr);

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
            ss << "0x" << std::setw(2) << static_cast<int>(uptr[i]);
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

    std::string_view DataView::stringView(size_t offset, size_t size) const noexcept
    {
        void* ptr = nullptr;
        offset = fixOffset(offset, ptr);
        size = fixSize(size, offset);
        return std::string_view(static_cast<char*>(ptr), size);
    }

    DataView DataView::view(size_t offset, size_t size) const noexcept
    {
        void* ptr = nullptr;
        offset = fixOffset(offset, ptr);
        size = fixSize(size, offset);
        return DataView(ptr, size, _writable);
    }

    const bgfx::Memory* DataView::makeRef(size_t offset, size_t size) const noexcept
    {
        void* ptr = nullptr;
        offset = fixOffset(offset, ptr);
        size = fixSize(size, offset);
        if(size == 0)
        {
            return nullptr;
        }
        return bgfx::makeRef(ptr, static_cast<uint32_t>(size));
    }

    const bgfx::Memory* DataView::copyMem(size_t offset, size_t size) const noexcept
    {
        void* ptr = nullptr;
        offset = fixOffset(offset, ptr);
        size = fixSize(size, offset);
        if(size == 0)
        {
            return nullptr;
        }
        return bgfx::copy(ptr, static_cast<uint32_t>(size));
    }

    size_t DataView::fixOffset(size_t offset, void*& ptr) const noexcept
    {
        // an offset past the end gives an empty view,
        // (_size - 1 would underflow for empty data and return the last byte otherwise)
        offset = std::min(offset, _size);
        ptr = ((uint8_t*)_ptr) + offset;
        return offset;
    }

    size_t DataView::fixSize(size_t size, size_t offset) const noexcept
    {
        if(std::cmp_equal(size, -1))
        {
            size = _size;
        }
        auto const max = _size - offset;
        size = std::min(size, max);
        return size;
    }

    void DataView::fill(const DataView& data) noexcept
    {
        if(data.empty())
        {
            return;
        }
        auto* ptr = const_cast<uint8_t*>(static_cast<const uint8_t*>(_ptr));
        const auto* endPtr = static_cast<const uint8_t*>(end());
        for(; ptr < endPtr; ptr += data.size())
        {
            auto ptrSize = data.size();
            if(ptr + ptrSize > endPtr)
            {
                ptrSize = endPtr - ptr;
            }
            std::memcpy(ptr, data.ptr(), ptrSize);
        }
    }

    void* Data::malloc(size_t size, const OptionalRef<bx::AllocatorI>& alloc) noexcept
    {
        if(size == 0)
        {
            return nullptr;
        }
        return alloc == nullptr ? std::malloc(size) : bx::alloc(alloc.ptr(), size);
    }

    Data::Data(size_t size, const OptionalRef<bx::AllocatorI>& alloc) noexcept
        : _ptr{malloc(size, alloc.ptr())}, _size{size}, _alloc{alloc}
    {
    }

    Data::Data(const OptionalRef<bx::AllocatorI>& alloc) noexcept
        : Data(0, alloc)
    {
    }

    Data::Data(const void* ptr, size_t size, const OptionalRef<bx::AllocatorI>& alloc) noexcept
        : Data(ptr == nullptr ? 0 : size, alloc)
    {
        if(_ptr != nullptr)
        {
            bx::memCopy(_ptr, ptr, size);
        }
    }

    void* Data::ptr() const noexcept
    {
        return _ptr;
    }

    void* Data::end() const noexcept
    {
        return (static_cast<uint8_t*>(_ptr)) + _size;
    }

    size_t Data::size() const noexcept
    {
        return _size;
    }

    bool Data::empty() const noexcept
    {
        return _ptr == nullptr || _size == 0;
    }

    bool Data::operator==(const Data& other) const noexcept
    {
        if(_size != other._size)
        {
            return false;
        }
        return std::memcmp(_ptr, other._ptr, _size) == 0;
    }

    bool Data::operator!=(const Data& other) const noexcept
    {
        return !(*this == other);
    }

    std::string_view Data::stringView(size_t offset, size_t size) const noexcept
    {
        return DataView{static_cast<const void*>(_ptr), _size}.stringView(offset, size);
    }

    DataView Data::view(size_t offset, size_t size) const noexcept
    {
        return DataView{static_cast<const void*>(_ptr), _size}.view(offset, size);
    }

    DataView Data::view(size_t offset, size_t size) noexcept
    {
        return DataView{_ptr, _size}.view(offset, size);
    }

    const bgfx::Memory* Data::makeRef(size_t offset, size_t size) const noexcept
    {
        return view().makeRef(offset, size);
    }

    const bgfx::Memory* Data::copyMem(size_t offset, size_t size) const noexcept
    {
        return view().copyMem(offset, size);
    }

    Data::~Data() noexcept
    {
        clear();
    }

    void Data::release() noexcept
    {
        _size = 0;
        _ptr = nullptr;
    }

    void Data::clear() noexcept
    {
        _size = 0;
        if(_ptr == nullptr)
        {
            return;
        }
        if(_alloc == nullptr)
        {
            std::free(_ptr);
        }
        else
        {
            bx::free(_alloc.ptr(), _ptr);
        }
        _ptr = nullptr;
    }

    void Data::resize(size_t size) noexcept
    {
        if(size == _size)
        {
            return;
        }
        if(size == 0)
        {
            clear();
            return;
        }
        void* ptr = nullptr;
        if(empty())
        {
            ptr = malloc(size, _alloc);
        }
        else if(_alloc == nullptr)
        {
            ptr = std::realloc(_ptr, size);
        }
        else
        {
            ptr = bx::realloc(_alloc.ptr(), _ptr, size);
        }
        if(ptr != nullptr)
        {
            _size = size;
            _ptr = ptr;
        }
    }

    void Data::fill(const DataView& data) noexcept
    {
        view().fill(data);
    }

    std::string Data::toString() const noexcept
    {
        return view().toString();
    }

    Data Data::fromHex(std::string_view hex, const OptionalRef<bx::AllocatorI>& alloc)
    {
        Data data{hex.size() / 2, alloc};
        auto* ptr = static_cast<uint8_t*>(data.ptr());
        size_t i = 0;
        std::istringstream input{std::string{hex}};
        while(!input.eof())
        {
            char high = 0;
            char low = 0;
            input >> high >> low;
            if(input.fail())
            {
                break;
            }
            std::string const byteStr{high, low};
            ptr[i] = static_cast<uint8_t>(std::stoi(byteStr, nullptr, 16));
            ++i;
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
        if(std::fseek(fh, 0, SEEK_END) != 0)
        {
            return unexpected<std::string>{"failed to seek to end of file: " + path.string()};
        }
        long const size = ftell(fh);
        if(std::fseek(fh, 0, SEEK_SET) != 0)
        {
            return unexpected<std::string>{"failed to seek to beginning of file: " + path.string()};
        }
        if(size < 0)
        {
            return unexpected<std::string>{"failed to get the size of " + path.string()};
        }
        Data data(size, alloc);
        if(size > 0 && data.ptr() == nullptr)
        {
            return unexpected<std::string>{"failed to allocate memory to read " + path.string()};
        }
        auto const read = size > 0 ? std::fread(data.ptr(), size, 1, fh) : 1;
        if(read != 1)   
        {
            return unexpected<std::string>{"failed to read " + path.string()};
        }
        return data;
    }

    Task<expected<Data, std::string>> Data::fromFileAsync(std::stop_token stop, const std::filesystem::path& path)
    {
        return fromFileAsync(std::move(stop), path, AsyncReadConfig{});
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

        if(std::fseek(fh, 0, SEEK_END) != 0)
        {
            co_return unexpected<std::string>{"failed to seek " + path.string()};
        }

        auto const fileSize = std::ftell(fh);
        if(fileSize < 0)
        {
            co_return unexpected<std::string>{"failed to get size of " + path.string()};
        }

        auto const size = static_cast<size_t>(fileSize);

        if(std::fseek(fh, 0, SEEK_SET) != 0)
        {
            co_return unexpected<std::string>{"failed to seek " + path.string()};
        }

        Data data{size, config.alloc};
        auto const block = config.blockSize == 0 ? size : config.blockSize;

        size_t offset = 0;
        while(offset < size)
        {
            auto const count = std::min(block, size - offset);
            auto const read = std::fread(data.view(offset, count).writePtr(), 1, count, fh);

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

    Data::Data(const Data& other) noexcept
        : Data(other._ptr, other._size, other._alloc)
    {
    }

    Data& Data::operator=(const Data& other) noexcept
    {
        if(this != &other)
        {
            // build the copy with the allocator of the other data, the old buffer is freed with its own
            *this = Data{other};
        }
        return *this;
    }

    Data::Data(const DataView& other, const OptionalRef<bx::AllocatorI>& alloc) noexcept
        : Data(other.ptr(), other.size(), alloc)
    {
    }

    Data& Data::operator=(const DataView& other) noexcept
    {
        resize(other.size());
        if(_size > 0)
        {
            bx::memCopy(_ptr, other.ptr(), _size);
        }
        return *this;
    }

    Data::Data(Data&& other) noexcept
        : _ptr{other._ptr}, _size{other._size}, _alloc{other._alloc}
    {
        other._ptr = nullptr;
        other._size = 0;
    }

    Data& Data::operator=(Data&& other) noexcept
    {
        clear();
        _ptr = other._ptr;
        _size = other._size;
        _alloc = other._alloc;
        other._ptr = nullptr;
        other._size = 0;
        return *this;
    }

    Data::Data(std::string_view str, const OptionalRef<bx::AllocatorI>& alloc) noexcept
        : Data(str.size() + 1, alloc)
    {
        *this = str;
    }

    Data& Data::operator=(std::string_view str) noexcept
    {
        auto const strSize = str.size() + 1;
        if(_size < strSize)
        {
            resize(strSize);
        }
        bx::memCopy(_ptr, str.data(), str.size());
        static_cast<std::string_view::pointer>(_ptr)[str.size()] = 0;
        return *this;
    }

    Data& Data::operator=(const char* str) noexcept
    {
        return operator=(std::string_view(str));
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
        co_return co_await Data::fromFileAsync(stop, file, {_alloc, _blockSize, _queue});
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

std::istream& operator>>(std::istream& in, darmok::Data const& data)
{
    in.read(static_cast<char*>(data.ptr()), data.size());
    return in;
}
