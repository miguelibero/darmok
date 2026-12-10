#include <darmok/string.hpp>
#include <darmok/utils.hpp>
#include <process.hpp>

#include <algorithm>
#include <array>
#include <bx/error.h>
#include <cstdint>
#include <cstdio>
#include <entt/core/fwd.hpp>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#ifdef _MSC_VER
#include <io.h>
#else
#include <unistd.h>
#endif

namespace darmok
{
    std::optional<std::string> checkError(bx::Error const& err) noexcept
    {
        if(err.isOk())
        {
            return std::nullopt;
        }
        const auto& msg = err.getMessage();
        std::stringstream ss;
        ss << std::string_view(msg.getCPtr(), msg.getLength());
        ss << "( " << err.get().code << ")";
        return ss.str();
    }

    RandomGenerator::RandomGenerator(uint32_t seed) noexcept
        : _seed{seed}
    {
    }

    uint32_t RandomGenerator::hash(uint32_t input) noexcept
    {
        // PGC hash
        uint32_t const state = (input * 747796405U) + 2891336453U;
        uint32_t const word = ((state >> ((state >> 28U) + 4U)) ^ state) * 277803737U;
        return (word >> 22U) ^ word;
    }

    namespace Exec
    {
        static std::string escapeArgument(std::string_view arg) noexcept
        {
            std::ostringstream oss;

            bool needsQuotes = false;
            for(char const c : arg)
            {
                if(c == ' ' || c == '\t' || c == '"' || c == '\\')
                {
                    needsQuotes = true;
                    break;
                }
            }

            if(needsQuotes)
            {
                oss << '"';
                for(char const c : arg)
                {
                    if(c == '"' || c == '\\')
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
            for(const auto& arg : args)
            {
                std::string strArg;
                if(const auto* path = std::get_if<std::filesystem::path>(&arg))
                {
                    strArg = path->string();
                    std::ranges::replace(strArg, '\\', '/');
                }
                else if(const auto* constChar = std::get_if<const char*>(&arg))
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
            auto const cmd = argsToString(args);
            std::ostringstream out;
            std::ostringstream err;
            TinyProcessLib::Process process{cmd, path.string(),
                                            [&out](const char* bytes, size_t n)
                                            {
                                                out.write(bytes, n);
                                            },
                                            [&err](const char* bytes, size_t n)
                                            {
                                                err.write(bytes, n);
                                            }};
            auto const code = process.get_exit_status();
            return Result{
                .out = out.str(),
                .err = err.str(),
                .returnCode = code,
            };
        }
    } // namespace Exec

    std::filesystem::path getTempPath(std::string_view prefix) noexcept
    {
        auto const filename = std::string{prefix} + "XXXXXX";
        auto path = (std::filesystem::temp_directory_path() / filename).string();
        std::vector<char> data;
        data.insert(data.end(), path.begin(), path.end());
        data.push_back(0);
#ifdef _MSC_VER
        _mktemp_s(&data.front(), data.size());
#else
        // mkstemp creates the file and keeps it open, we only need the name
        if(auto const fd = mkstemp(&data.front()); fd >= 0)
        {
            close(fd);
        }
#endif
        path = &data.front();
        if(!std::filesystem::exists(path))
        {
            std::ofstream{path}.close();
        }
        return path;
    }

    entt::id_type getPtrId(const void* ptr) noexcept
    {
        return static_cast<entt::id_type>((uintptr_t)ptr);
    }
} // namespace darmok
