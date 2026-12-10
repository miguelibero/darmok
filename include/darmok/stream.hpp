#pragma once

#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>

#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <thread>

#include <bx/readerwriter.h>
#include <nlohmann/json.hpp>

namespace darmok
{
    namespace StreamUtils
    {
        expected<std::string, std::string> readString(std::istream& input) noexcept;
        expected<std::string, std::string> readString(const std::filesystem::path& path) noexcept;
        void copy(std::istream& input, std::ostream& output, size_t bufferSize = 4096);
        void log(std::string_view msg, bool error = false) noexcept;

        // runs a function and logs any thrown exception instead of letting it escape
        template <typename F>
        void tryLog(F&& func) noexcept
        {
            try
            {
                std::forward<F>(func)();
            }
            catch(const std::exception& ex)
            {
                log(ex.what(), true);
            }
            catch(...)
            {
                log("unknown exception", true);
            }
        }
        void writeUtf8Bom(std::ostream& out);

        expected<nlohmann::json, std::string> parseJson(std::istream&& input) noexcept;
        expected<nlohmann::ordered_json, std::string> parseOrderedJson(std::istream&& input) noexcept;
        expected<nlohmann::json, std::string> parseJson(const std::filesystem::path& path) noexcept;
        expected<nlohmann::ordered_json, std::string> parseOrderedJson(const std::filesystem::path& path) noexcept;
    }; // namespace StreamUtils

    class PrefixBuffer final : public std::streambuf
    {
      public:
        PrefixBuffer(OptionalRef<std::streambuf> buffer, const std::string& prefix) noexcept;

      protected:
        int overflow(int ch) override;
        int sync() override;

      private:
        OptionalRef<std::streambuf> _buffer;
        std::string _prefix;
        bool _needsPrefix{true};
    };

    class PrefixStream final : public std::ostream
    {
      public:
        PrefixStream(std::ostream& os, const std::string& prefix) noexcept;

      private:
        PrefixBuffer _buffer;
    };

    class SpinnerBuffer final : public std::streambuf
    {
      public:
        SpinnerBuffer(std::streambuf& buffer, bool enabled) noexcept;
        ~SpinnerBuffer() noexcept override;

      protected:
        int overflow(int ch) override;
        std::streamsize xsputn(const char* s, std::streamsize n) override;
        int sync() override;

      private:
        void clearSpinner() noexcept;
        void draw() noexcept;
        static bool useUnicode() noexcept;
        static void enableAnsiEscapes() noexcept;

        std::streambuf& _buffer;
        std::mutex _mutex;
        bool _visible = false;
        size_t _frame = 0;
        std::jthread _thread;
    };

    class SpinnerStream final : public std::ostream
    {
      public:
        SpinnerStream(std::ostream& os) noexcept;
        static bool isTerminal(const std::ostream& os) noexcept;

      private:
        SpinnerBuffer _buffer;
    };

    class StreamWriter final : public bx::WriterI
    {
      public:
        StreamWriter(std::ostream& stream) noexcept;
        int32_t write(const void* data, int32_t size, bx::Error* err) override;

      private:
        std::ostream& _stream;
    };

    class StreamReader final : public bx::ReaderI
    {
      public:
        StreamReader(std::istream& stream) noexcept;
        int32_t read(void* data, int32_t size, bx::Error* err) override;

      private:
        std::istream& _stream;
    };
} // namespace darmok