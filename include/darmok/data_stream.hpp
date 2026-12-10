#pragma once

#include <darmok/export.h>

#include <iostream>

#include <bx/readerwriter.h>

namespace darmok
{
    class DataView;
    class Data;

    class DARMOK_EXPORT DataViewStreamBuffer final : public std::streambuf
    {
      public:
        DataViewStreamBuffer(const DataView& data) noexcept;
    };

    class DARMOK_EXPORT DataInputStream final : public std::istream
    {
      public:
        DataInputStream(const DataView& data) noexcept;

      private:
        DataViewStreamBuffer _buffer;
    };

    class DARMOK_EXPORT DataStreamBuffer final : public std::streambuf
    {
      public:
        DataStreamBuffer(Data& data, float overflowSizeFactor = 2.F) noexcept;
        [[nodiscard]] size_t size() const noexcept;
        void writebin(const void* data, std::size_t size) noexcept;

        template <typename T>
        void writebin(const T& value) noexcept
        {
            writebin(&value, sizeof(T));
        }

      protected:
        int_type overflow(int_type ch) override;
        std::streampos seekoff(std::streamoff off, std::ios_base::seekdir way, std::ios_base::openmode which) override;
        std::streampos seekpos(std::streampos pos, std::ios_base::openmode which) override;

      private:
        Data& _data;
        float _overflowSizeFactor;
    };

    class DARMOK_EXPORT DataOutputStream final : public std::ostream
    {
      public:
        DataOutputStream(Data& data) noexcept;

        void writebin(const void* data, std::size_t size) noexcept;

        template <typename T>
        void writebin(const T& value) noexcept
        {
            writebin(&value, sizeof(T));
        }

      private:
        DataStreamBuffer _buffer;
    };

    class DARMOK_EXPORT DataMemoryBlock final : public bx::MemoryBlockI
    {
      public:
        DataMemoryBlock(Data& data) noexcept;
        void* more(uint32_t size = 0) override;
        uint32_t getSize() override;

      private:
        Data& _data;
    };
} // namespace darmok
