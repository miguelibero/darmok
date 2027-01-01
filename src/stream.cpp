#include <array>
#include <bx/debug.h>
#include <bx/platform.h>
#include <bx/string.h>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/stream.hpp>
#include <exception>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iostream>
#include <istream>
#include <mutex>
#include <nlohmann/json_fwd.hpp>
#include <ostream>
#include <print>
#include <sstream>
#include <stop_token>
#include <streambuf>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <cstdlib>
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace darmok
{
    namespace StreamUtils
    {
        expected<std::string, std::string> readString(std::istream& input) noexcept
        {
            if(input.fail())
            {
                return unexpected{"could not open input stream"};
            }

            if(input.tellg() < 0)
            {
                std::ostringstream oss;
                oss << input.rdbuf();
                return oss.str();
            }

            input.seekg(0, std::ios::end);
            auto const size = input.tellg();
            std::string str(size, '\0');
            if(size > 0)
            {
                input.seekg(0, std::ios::beg);
                if(!input.read(&str.front(), size))
                {
                    return unexpected{"could not read input stream"};
                }
            }

            return str;
        }

        expected<std::string, std::string> readString(const std::filesystem::path& path) noexcept
        {
            if(!std::filesystem::exists(path))
            {
                return unexpected{"file not found"};
            }
            std::ifstream input{path, std::ios::binary};
            return readString(input);
        }

        expected<void, std::string> writeString(std::ostream& output, const std::string& str) noexcept
        {
            if(output.fail())
            {
                return unexpected{"could not open output stream"};
            }

            output << str;
            return {};
        }

        expected<void, std::string> writeString(const std::filesystem::path& path, const std::string& str) noexcept
        {
            std::ofstream output{path};
            return writeString(output, str);
        }

        void copy(std::istream& input, std::ostream& output, size_t bufferSize)
        {
            std::vector<char> buffer(bufferSize);
            while(input.read(&buffer.front(), bufferSize) || input.gcount() > 0)
            {
                output.write(&buffer.front(), input.gcount());
            }
        }

        static constexpr std::string_view _utf8Bom{"\xEF\xBB\xBF", 3};

        void writeUtf8Bom(std::ostream& out)
        {
            out << _utf8Bom;
        }

        expected<nlohmann::json, std::string> parseJson(std::istream&& input) noexcept
        {
            return catchExceptions([&] -> expected<nlohmann::json, std::string>
            {
                return nlohmann::json::parse(input);
            });
        }

        expected<nlohmann::ordered_json, std::string> parseOrderedJson(std::istream&& input) noexcept
        {
            return catchExceptions([&] -> expected<nlohmann::ordered_json, std::string>
            {
                return nlohmann::ordered_json::parse(input);
            });
        }

        expected<nlohmann::json, std::string> parseJson(const std::filesystem::path& path) noexcept
        {
            return parseJson(std::ifstream{path});
        }

        expected<nlohmann::ordered_json, std::string> parseOrderedJson(const std::filesystem::path& path) noexcept
        {
            return parseOrderedJson(std::ifstream{path});
        }
    } // namespace StreamUtils

    PrefixBuffer::PrefixBuffer(OptionalRef<std::streambuf> buffer, std::string prefix) noexcept
        : _buffer(std::move(buffer)), _prefix(std::move(prefix))
    {
    }

    int PrefixBuffer::overflow(int ch)
    {
        if(_needsPrefix && ch != EOF)
        {
            _buffer->sputn(_prefix.c_str(), _prefix.size());
            _needsPrefix = false;
        }
        if(ch == '\n')
        {
            _needsPrefix = true;
        }
        return _buffer->sputc(ch);
    }

    int PrefixBuffer::sync()
    {
        return _buffer->pubsync();
    }

    PrefixStream::PrefixStream(std::ostream& os, const std::string& prefix) noexcept
        : std::ostream(&_buffer), _buffer(os.rdbuf(), prefix)
    {
    }

    // Braille frames need a UTF-8 console and a font with braille glyphs.
    // The legacy Windows console (cmd.exe/conhost) has neither, so fall
    // back to ASCII there. Windows Terminal sets WT_SESSION.
    bool SpinnerBuffer::useUnicode() noexcept
    {
#ifdef _WIN32
        static const bool value = std::getenv("WT_SESSION") != nullptr;
        return value;
#else
        return true;
#endif
    }

    // The clear sequence needs ANSI escape processing, which is off by
    // default on the legacy Windows console.
    void SpinnerBuffer::enableAnsiEscapes() noexcept
    {
#ifdef _WIN32
        for(auto id : {STD_OUTPUT_HANDLE, STD_ERROR_HANDLE})
        {
            auto handle = GetStdHandle(id);
            DWORD mode = 0;
            if(handle != INVALID_HANDLE_VALUE && GetConsoleMode(handle, &mode))
            {
                SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
            }
        }
#endif
    }

    SpinnerBuffer::SpinnerBuffer(std::streambuf& buffer, bool enabled) noexcept
        : _buffer{buffer}
    {
        if(!enabled)
        {
            return;
        }
        enableAnsiEscapes();
        _thread = std::jthread([this](const std::stop_token& stop)
        {
            using namespace std::chrono_literals;
            std::mutex waitMutex;
            std::condition_variable_any cv;
            while(!stop.stop_requested())
            {
                draw();
                std::unique_lock lock{waitMutex};
                cv.wait_for(lock, stop, 100ms, []
                {
                    return false;
                });
            }
        });
    }

    SpinnerBuffer::~SpinnerBuffer() noexcept
    {
        if(_thread.joinable())
        {
            _thread.request_stop();
            _thread.join();
        }
        std::scoped_lock const lock{_mutex};
        clearSpinner();
        _buffer.pubsync();
    }

    void SpinnerBuffer::clearSpinner() noexcept
    {
        if(_visible)
        {
            static constexpr std::string_view clear = "\r\x1b[K";
            _buffer.sputn(clear.data(), clear.size());
            _visible = false;
        }
    }

    void SpinnerBuffer::draw() noexcept
    {
        static constexpr std::array<std::string_view, 8> unicodeFrames{"\u28FE", "\u28FD", "\u28FB", "\u28BF", "\u287F", "\u28DF", "\u28EF", "\u28F7"};
        static constexpr std::array<std::string_view, 4> asciiFrames{"|", "/", "-", "\\"};
        std::scoped_lock const lock{_mutex};
        auto const frame = useUnicode()
                               ? unicodeFrames[_frame++ % unicodeFrames.size()]
                               : asciiFrames[_frame++ % asciiFrames.size()];
        _buffer.sputc('\r');
        _buffer.sputn(frame.data(), frame.size());
        _buffer.sputc(' ');
        _buffer.pubsync();
        _visible = true;
    }

    int SpinnerBuffer::overflow(int ch)
    {
        if(ch == EOF)
        {
            return 0;
        }
        std::scoped_lock const lock{_mutex};
        clearSpinner();
        return _buffer.sputc(static_cast<char>(ch));
    }

    std::streamsize SpinnerBuffer::xsputn(const char* s, std::streamsize n)
    {
        std::scoped_lock const lock{_mutex};
        clearSpinner();
        return _buffer.sputn(s, n);
    }

    int SpinnerBuffer::sync()
    {
        std::scoped_lock const lock{_mutex};
        return _buffer.pubsync();
    }

    SpinnerStream::SpinnerStream(std::ostream& os) noexcept
        : std::ostream(&_buffer), _buffer(*os.rdbuf(), isTerminal(os))
    {
    }

    bool SpinnerStream::isTerminal(const std::ostream& os) noexcept
    {
#ifdef _WIN32
        if(&os == &std::cout)
        {
            return _isatty(_fileno(stdout)) != 0;
        }
        if(&os == &std::cerr)
        {
            return _isatty(_fileno(stderr)) != 0;
        }
#else
        if(&os == &std::cout)
        {
            return isatty(STDOUT_FILENO) != 0;
        }
        if(&os == &std::cerr)
        {
            return isatty(STDERR_FILENO) != 0;
        }
#endif
        return false;
    }

    StreamWriter::StreamWriter(std::ostream& stream) noexcept
        : _stream(stream)
    {
    }

    int32_t StreamWriter::write(const void* data, int32_t size, bx::Error* /*err*/)
    {
        _stream.write(static_cast<const char*>(data), size);
        return size;
    }

    StreamReader::StreamReader(std::istream& stream) noexcept
        : _stream(stream)
    {
    }

    int32_t StreamReader::read(void* data, int32_t size, bx::Error* /*err*/)
    {
        _stream.read(static_cast<char*>(data), size);
        return size;
    }
} // namespace darmok
