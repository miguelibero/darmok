#include <darmok/data_stream.hpp>
#include <darmok/data.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <ios>
#include <iosfwd>
#include <istream>
#include <ostream>
#include <utility>

namespace darmok
{
    DataViewStreamBuffer::DataViewStreamBuffer(const DataView& data) noexcept
    {
        auto* base = (char*)data.ptr();
        auto const size = data.size();
        setg(base, base, base + size);
        setp(base, base + size);
    }

    DataInputStream::DataInputStream(const DataView& data) noexcept
        : std::istream(&_buffer)
        , _buffer{ data }
    {
        rdbuf(&_buffer);
    }

    DataStreamBuffer::DataStreamBuffer(Data& data, float overflowSizeFactor) noexcept
        : _data{ data }
        , _overflowSizeFactor{ overflowSizeFactor }
    {
        auto* base = static_cast<char*>(data.ptr());
        auto const size = data.size();
        setg(base, base, base + size);
        setp(base, base + size);
    }

    size_t DataStreamBuffer::size() const noexcept
    {
        return _data.size();
    }

    void DataStreamBuffer::writebin(const void* data, std::size_t size) noexcept
    {
        sputn(reinterpret_cast<const char *>(data), size);
    }

    std::streampos DataStreamBuffer::seekoff(std::streamoff off, std::ios_base::seekdir way, std::ios_base::openmode which)
    {
        if((which & std::ios_base::out) != 0u)
        {
            std::streamoff newpos = 0;
            if (way == std::ios_base::beg)
            {
                newpos = off;
            }
            else if (way == std::ios_base::cur)
            {
                newpos = (pptr() - pbase()) + off;
            }
            else if (way == std::ios_base::end)
            {
                newpos = size() + off;
            }
            else {
                return -1;
            }
            if (newpos < 0 || std::cmp_greater(newpos, size()))
            {
                return -1;
            }
            setp(pbase(), epptr());
            pbump(static_cast<int>(newpos));
            return newpos;
        }
        return -1;
    }

    std::streampos DataStreamBuffer::seekpos(std::streampos pos, std::ios_base::openmode which)
    {
        if((which & std::ios_base::out) != 0u)
        {
            if (pos < 0 || pos > size())
            {
                return -1;
            }
            setp(pbase(), epptr());
            pbump(static_cast<int>(pos));
            return pos;
        }
        return -1;
    }

    DataStreamBuffer::int_type DataStreamBuffer::overflow(int_type ch)
    {
        if (ch != EOF)
        {
            auto const oldSize = static_cast<int>(pptr() - pbase());
            auto const dataSize = _data.size();
            _data.resize(((dataSize != 0u) ? dataSize : 1) * _overflowSizeFactor);
            auto* base = static_cast<char*>(_data.ptr());
            auto const size = _data.size();
            setp(base, base + size);
            pbump(oldSize);
            *pptr() = static_cast<char>(ch);
            pbump(1);
        }
        return ch;
    }

    DataOutputStream::DataOutputStream(Data& data) noexcept
        : std::ostream(&_buffer)
        , _buffer{ data }
    {
        rdbuf(&_buffer);
    }

    void DataOutputStream::writebin(const void* data, std::size_t size) noexcept
    {
        _buffer.writebin(data, size);
    }

    DataMemoryBlock::DataMemoryBlock(Data& data) noexcept
        : _data{ data }
    {
    }

    void* DataMemoryBlock::more(uint32_t size)
    {
        _data.resize(size);
        return _data.ptr();
    }

    uint32_t DataMemoryBlock::getSize()
    {
        return static_cast<uint32_t>(_data.size());
    }
}
