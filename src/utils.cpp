#include <darmok/utils.hpp>
#include <darmok/string.hpp>
#include <process.hpp>

#include <sstream>
#include <stdexcept>
#include <cstdio>
#include <array>
#include <fstream>

#ifdef _MSC_VER
#include <io.h>
#else
#include <unistd.h>
#endif

namespace darmok
{
	std::optional<std::string> checkError(bx::Error& err) noexcept
    {
        if (err.isOk())
        {
            return std::nullopt;
        }
        auto& msg = err.getMessage();
        std::stringstream ss;
        ss << std::string_view(msg.getCPtr(), msg.getLength());
        ss << "( " << err.get().code << ")";
        return ss.str();
	}

    RandomGenerator::RandomGenerator(uint32_t seed) noexcept
        : _seed{ seed }
    {
    }

    uint32_t RandomGenerator::hash(uint32_t input) noexcept
    {
        // PGC hash
        uint32_t state = input * 747796405u + 2891336453u;
        uint32_t word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
        return (word >> 22u) ^ word;
    }

    namespace Exec
    {
        std::string escapeArgument(std::string_view arg) noexcept
        {
            std::ostringstream oss;

            bool needsQuotes = false;
            for (char c : arg)
            {
                if (c == ' ' || c == '\t' || c == '"' || c == '\\')
                {
                    needsQuotes = true;
                    break;
                }
            }

            if (needsQuotes)
            {
                oss << '"';
                for (char c : arg)
                {
                    if (c == '"' || c == '\\')
                    {
                        oss << '\\';
                    }
                    oss << c;
                }
                oss << '"';
            }
            else
            {
                oss << arg;
            }

            return oss.str();
        }

        std::string argsToString(const std::vector<Arg>& args)
        {
            std::ostringstream ss;
            for (const auto& arg : args)
            {
                std::string strArg;
                if (auto path = std::get_if<std::filesystem::path>(&arg))
                {
                    strArg = path->string();
                    std::ranges::replace(strArg, '\\', '/');
                }
                else if (auto constChar = std::get_if<const char*>(&arg))
                {
                    strArg = *constChar;
                }
                else
                {
                    strArg = std::get<std::string>(arg);
                }
                ss << escapeArgument(strArg) << " ";
            }
            return ss.str();
        }

        Result run(const std::vector<Arg>& args, const std::filesystem::path& path)
        {
            auto cmd = argsToString(args);
            std::ostringstream out;
            std::ostringstream err;
            TinyProcessLib::Process process{ cmd, path.string(),
                [&out](const char* bytes, size_t n)
                {
                    out.write(bytes, n);
                },
                [&err](const char* bytes, size_t n)
                {
                    err.write(bytes, n);
                }
            };
            auto code = process.get_exit_status();
            return Result{
                .out = out.str(),
                .err = err.str(),
                .returnCode = code
            };
        }
    }

    std::filesystem::path getTempPath(std::string_view prefix) noexcept
    {
        auto filename = std::string{ prefix } + "XXXXXX";
        auto path = (std::filesystem::temp_directory_path() / filename).string();
        std::vector<char> data;
        data.insert(data.end(), path.begin(), path.end());
        data.push_back(0);
#ifdef _MSC_VER
        _mktemp_s(&data.front(), data.size());
#else
        // mkstemp creates the file and keeps it open, we only need the name
        if (auto fd = mkstemp(&data.front()); fd >= 0)
        {
            close(fd);
        }
#endif
        path = &data.front();
        if (!std::filesystem::exists(path))
        {
            std::ofstream{ path }.close();
        }
        return path;
    }

    entt::id_type getPtrId(const void* ptr) noexcept
    {
        return (entt::id_type)(uintptr_t)ptr;
    }
}
