#include "lua/debugger.hpp"

#ifdef DARMOK_LUAU

#include <darmok/lua.hpp>
#include <darmok/stream.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include <asio.hpp>

namespace darmok
{
    namespace
    {
        using json = nlohmann::json;

        std::string normalizePath(const std::string& path)
        {
            std::error_code ec;
            auto norm = std::filesystem::weakly_canonical(path, ec);
            return (ec ? std::filesystem::path{path}.lexically_normal() : norm).string();
        }

        class Debugger final
        {
          public:
            lua_State* L = nullptr;
            bool active = false;
            int debugLevel = 1;

            bool start(lua_State* state, uint16_t port, bool wait)
            {
                detach();
                L = state;
                if(!acceptor.is_open() && !listen(port))
                {
                    return false;
                }
                if(!client.is_open())
                {
                    startAccept();
                }
                active = true;
                debugLevel = 2;
                auto* cb = lua_callbacks(L);
                cb->debugbreak = &Debugger::onBreak;
                if(wait)
                {
                    StreamUtils::log("waiting for the lua debugger on port " + std::to_string(port) + "...");
                    while(!configured && active)
                    {
                        pump(100);
                    }
                }
                return true;
            }

            void detach()
            {
                if(L != nullptr)
                {
                    auto* cb = lua_callbacks(L);
                    cb->debugbreak = nullptr;
                }
                L = nullptr;
                chunks.clear();
                chunkLines.clear();
                stepLines.clear();
                applied.clear();
                varRefs.clear();
                paused = false;
                active = false;
            }

            void stop()
            {
                if(client.is_open())
                {
                    sendEvent("terminated", json::object());
                }
                detach();
                std::error_code ec;
                client.close(ec);
                acceptor.close(ec);
                configured = false;
                breakpoints.clear();
            }

            void pump(int timeoutMs)
            {
                if(io.stopped())
                {
                    io.restart();
                }
                if(timeoutMs > 0)
                {
                    io.run_one_for(std::chrono::milliseconds{timeoutMs});
                }
                else
                {
                    io.poll();
                }
            }

            void onLoad(lua_State* state, const char* chunkName)
            {
                if(!active || chunkName == nullptr || chunkName[0] != '@')
                {
                    return;
                }
                auto const key = normalizePath(chunkName + 1);
                if(auto itr = chunks.find(key); itr != chunks.end())
                {
                    lua_unref(state, itr->second);
                }
                chunks[key] = lua_ref(state, -1);
                chunkLines[key] = countLines(key);
                applied.erase(key);
                applyBreakpoints(key);
            }

            static Debugger& instance() noexcept;

          private:
            enum class Step
            {
                None,
                In,
                Over,
                Out,
            };

            struct VarRef final
            {
                bool isTable = false;
                int level = 0;
                int luaRef = 0;
            };

            asio::io_context io;
            asio::ip::tcp::acceptor acceptor{io};
            asio::ip::tcp::socket client{io};
            std::array<char, 4096> readBuffer;
            std::string inbuf;
            int seq = 1;
            bool configured = false;
            bool paused = false;
            Step step = Step::None;
            int stepDepth = 0;
            int stepLine = 0;
            std::map<std::string, std::set<int>> breakpoints;
            std::map<std::string, std::set<int>> applied;
            std::map<std::string, int> chunks;
            std::map<std::string, int> chunkLines;
            std::map<std::string, std::set<int>> stepLines;
            std::vector<VarRef> varRefs;

            bool listen(uint16_t port)
            {
                asio::ip::tcp::endpoint const endpoint{asio::ip::address_v4::loopback(), port};
                std::error_code ec;
                acceptor.open(endpoint.protocol(), ec);
                if(!ec)
                {
                    acceptor.set_option(asio::ip::tcp::acceptor::reuse_address{true}, ec);
                }
                if(!ec)
                {
                    acceptor.bind(endpoint, ec);
                }
                if(!ec)
                {
                    acceptor.listen(1, ec);
                }
                if(ec)
                {
                    StreamUtils::log("could not listen for the lua debugger on port " + std::to_string(port) + ": " + ec.message(), true);
                    acceptor.close(ec);
                    return false;
                }
                return true;
            }

            void startAccept()
            {
                acceptor.async_accept(client, [this](const std::error_code& ec)
                {
                    if(ec)
                    {
                        return;
                    }
                    inbuf.clear();
                    startRead();
                });
            }

            void startRead()
            {
                client.async_read_some(asio::buffer(readBuffer), [this](const std::error_code& ec, size_t size)
                {
                    if(ec)
                    {
                        if(ec != asio::error::operation_aborted)
                        {
                            disconnected();
                        }
                        return;
                    }
                    inbuf.append(readBuffer.data(), size);
                    processInput();
                    if(client.is_open())
                    {
                        startRead();
                    }
                });
            }

            void disconnected()
            {
                std::error_code ec;
                client.close(ec);
                configured = false;
                disarmStep();
                for(auto const& [key, lines] : applied)
                {
                    setLines(key, lines, {});
                }
                applied.clear();
                breakpoints.clear();
                resume(Step::None);
                if(acceptor.is_open())
                {
                    startAccept();
                }
            }

            void send(const json& msg)
            {
                if(!client.is_open())
                {
                    return;
                }
                auto const body = msg.dump();
                auto const data = "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
                std::error_code ec;
                asio::write(client, asio::buffer(data), ec);
            }

            void sendEvent(const std::string& event, const json& body)
            {
                send({{"seq", seq++}, {"type", "event"}, {"event", event}, {"body", body}});
            }

            void respond(const json& req, bool success, const json& body = json::object(), const std::string& message = "")
            {
                json res = {
                    {"seq", seq++},
                    {"type", "response"},
                    {"request_seq", req.value("seq", 0)},
                    {"success", success},
                    {"command", req.value("command", "")},
                    {"body", body},
                };
                if(!success)
                {
                    res["message"] = message;
                }
                send(res);
            }

            void processInput()
            {
                while(true)
                {
                    auto const end = inbuf.find("\r\n\r\n");
                    if(end == std::string::npos)
                    {
                        return;
                    }
                    auto const header = inbuf.substr(0, end);
                    auto const pos = header.find("Content-Length:");
                    if(pos == std::string::npos)
                    {
                        inbuf.erase(0, end + 4);
                        continue;
                    }
                    auto const len = static_cast<size_t>(std::stoul(header.substr(pos + 15)));
                    if(inbuf.size() < end + 4 + len)
                    {
                        return;
                    }
                    auto const body = inbuf.substr(end + 4, len);
                    inbuf.erase(0, end + 4 + len);
                    auto const req = json::parse(body, nullptr, false);
                    if(req.is_object())
                    {
                        handle(req);
                    }
                }
            }

            void handle(const json& req)
            {
                auto const cmd = req.value("command", "");
                auto const args = req.contains("arguments") ? req["arguments"] : json::object();
                if(cmd == "initialize")
                {
                    respond(req, true, {{"supportsConfigurationDoneRequest", true}});
                    sendEvent("initialized", json::object());
                }
                else if(cmd == "launch" || cmd == "attach" || cmd == "setExceptionBreakpoints")
                {
                    respond(req, true);
                }
                else if(cmd == "setBreakpoints")
                {
                    handleSetBreakpoints(req, args);
                }
                else if(cmd == "configurationDone")
                {
                    configured = true;
                    respond(req, true);
                }
                else if(cmd == "threads")
                {
                    respond(req, true, {{"threads", json::array({{{"id", 1}, {"name", "main"}}})}});
                }
                else if(cmd == "disconnect")
                {
                    respond(req, true);
                    disconnected();
                }
                else if(!paused)
                {
                    respond(req, false, json::object(), "the program is not paused");
                }
                else if(cmd == "stackTrace")
                {
                    handleStackTrace(req);
                }
                else if(cmd == "scopes")
                {
                    varRefs.push_back({false, args.value("frameId", 0), 0});
                    respond(req, true, {{"scopes", json::array({{{"name", "Locals"}, {"variablesReference", varRefs.size()}, {"expensive", false}}})}});
                }
                else if(cmd == "variables")
                {
                    handleVariables(req, args.value("variablesReference", 0));
                }
                else if(cmd == "continue")
                {
                    respond(req, true, {{"allThreadsContinued", true}});
                    resume(Step::None);
                }
                else if(cmd == "next" || cmd == "stepIn" || cmd == "stepOut")
                {
                    respond(req, true);
                    resume(cmd == "next" ? Step::Over : cmd == "stepIn" ? Step::In : Step::Out);
                }
                else
                {
                    respond(req, false, json::object(), "unsupported request: " + cmd);
                }
            }

            void setLines(const std::string& key, const std::set<int>& oldLines, const std::set<int>& newLines)
            {
                auto itr = chunks.find(key);
                if(itr == chunks.end() || L == nullptr)
                {
                    return;
                }
                for(auto line : oldLines)
                {
                    if(!newLines.contains(line))
                    {
                        lua_getref(L, itr->second);
                        lua_breakpoint(L, -1, line, 0);
                        lua_pop(L, 1);
                    }
                }
                for(auto line : newLines)
                {
                    lua_getref(L, itr->second);
                    lua_breakpoint(L, -1, line, 1);
                    lua_pop(L, 1);
                }
            }

            void applyBreakpoints(const std::string& key)
            {
                auto const& lines = breakpoints[key];
                setLines(key, applied[key], lines);
                applied[key] = lines;
            }

            void handleSetBreakpoints(const json& req, const json& args)
            {
                auto const path = args.contains("source") ? args["source"].value("path", "") : "";
                auto const key = normalizePath(path);
                std::set<int> lines;
                json result = json::array();
                if(args.contains("breakpoints"))
                {
                    for(auto const& bp : args["breakpoints"])
                    {
                        auto const line = bp.value("line", 0);
                        lines.insert(line);
                        result.push_back({{"verified", true}, {"line", line}});
                    }
                }
                breakpoints[key] = lines;
                if(L != nullptr)
                {
                    applyBreakpoints(key);
                }
                respond(req, true, {{"breakpoints", result}});
            }

            static std::string sourcePath(const char* source)
            {
                if(source != nullptr && source[0] == '@')
                {
                    return source + 1;
                }
                return {};
            }

            void handleStackTrace(const json& req)
            {
                json frames = json::array();
                lua_Debug ar;
                for(int level = 0; lua_getinfo(L, level, "sln", &ar); ++level)
                {
                    lua_Debug next;
                    auto const isLast = !lua_getinfo(L, level + 1, "s", &next);
                    json frame = {
                        {"id", level},
                        {"name", ar.name != nullptr ? ar.name : (isLast ? "(main chunk)" : "(anonymous)")},
                        {"line", std::max(ar.currentline, 0)},
                        {"column", 1},
                    };
                    auto const path = sourcePath(ar.source);
                    if(!path.empty())
                    {
                        frame["source"] = {{"name", std::filesystem::path{path}.filename().string()}, {"path", path}};
                    }
                    else
                    {
                        frame["presentationHint"] = "subtle";
                    }
                    frames.push_back(frame);
                }
                respond(req, true, {{"stackFrames", frames}, {"totalFrames", frames.size()}});
            }

            json variable(const std::string& name)
            {
                auto const t = lua_type(L, -1);
                std::string value;
                int ref = 0;
                switch(t)
                {
                case LUA_TNIL:
                    value = "nil";
                    break;
                case LUA_TBOOLEAN:
                    value = lua_toboolean(L, -1) ? "true" : "false";
                    break;
                case LUA_TNUMBER:
                {
                    char buf[40];
                    std::snprintf(buf, sizeof(buf), "%.14g", lua_tonumber(L, -1));
                    value = buf;
                    break;
                }
                case LUA_TSTRING:
                {
                    size_t len = 0;
                    auto const* str = lua_tolstring(L, -1, &len);
                    value = "\"" + std::string{str, std::min<size_t>(len, 200)} + (len > 200 ? "..." : "") + "\"";
                    break;
                }
                case LUA_TTABLE:
                    value = "table";
                    lua_pushvalue(L, -1);
                    varRefs.push_back({true, 0, lua_ref(L, -1)});
                    lua_pop(L, 1);
                    ref = static_cast<int>(varRefs.size());
                    break;
                default:
                    // metamethods are not called, they could fail or have side effects
                    value = lua_typename(L, t);
                    break;
                }
                json res = {{"name", name}, {"value", value}, {"type", lua_typename(L, t)}, {"variablesReference", ref}};
                return res;
            }

            void handleVariables(const json& req, int id)
            {
                json vars = json::array();
                if(id >= 1 && id <= static_cast<int>(varRefs.size()))
                {
                    auto const ref = varRefs[id - 1];
                    lua_checkstack(L, 16);
                    if(!ref.isTable)
                    {
                        for(int n = 1;; ++n)
                        {
                            auto const* name = lua_getlocal(L, ref.level, n);
                            if(name == nullptr)
                            {
                                break;
                            }
                            if(name[0] != '(')
                            {
                                vars.push_back(variable(name));
                            }
                            lua_pop(L, 1);
                        }
                    }
                    else
                    {
                        auto const base = lua_gettop(L);
                        lua_getref(L, ref.luaRef);
                        lua_pushnil(L);
                        size_t count = 0;
                        while(lua_next(L, -2) != 0)
                        {
                            if(count++ >= 200)
                            {
                                break;
                            }
                            std::string name;
                            auto const keyType = lua_type(L, -2);
                            if(keyType == LUA_TSTRING)
                            {
                                name = lua_tostring(L, -2);
                            }
                            else if(keyType == LUA_TNUMBER)
                            {
                                name = "[" + std::to_string(static_cast<long long>(lua_tonumber(L, -2))) + "]";
                            }
                            else
                            {
                                name = std::string{"["} + lua_typename(L, keyType) + "]";
                            }
                            vars.push_back(variable(name));
                            lua_pop(L, 1);
                        }
                        lua_settop(L, base);
                    }
                }
                respond(req, true, {{"variables", vars}});
            }

            void releaseRefs()
            {
                for(auto const& ref : varRefs)
                {
                    if(ref.isTable && L != nullptr)
                    {
                        lua_unref(L, ref.luaRef);
                    }
                }
                varRefs.clear();
            }

            static int countLines(const std::string& path)
            {
                std::ifstream in(path, std::ios::binary);
                int count = 0;
                for(std::string line; std::getline(in, line);)
                {
                    ++count;
                }
                return count + 1;
            }

            // luau only single steps when the interpreter loop is entered, so stepping
            // is done by breakpoints on every line, filtered by the call depth when hit
            void armStep()
            {
                for(auto const& [key, ref] : chunks)
                {
                    auto const& user = breakpoints[key];
                    auto& lines = stepLines[key];
                    for(int line = 1; line <= chunkLines[key]; ++line)
                    {
                        if(!user.contains(line))
                        {
                            lua_getref(L, ref);
                            lua_breakpoint(L, -1, line, 1);
                            lua_pop(L, 1);
                            lines.insert(line);
                        }
                    }
                }
            }

            void disarmStep()
            {
                if(L != nullptr)
                {
                    for(auto const& [key, lines] : stepLines)
                    {
                        auto itr = chunks.find(key);
                        if(itr == chunks.end())
                        {
                            continue;
                        }
                        for(auto line : lines)
                        {
                            lua_getref(L, itr->second);
                            lua_breakpoint(L, -1, line, 0);
                            lua_pop(L, 1);
                        }
                    }
                }
                stepLines.clear();
            }

            void resume(Step s)
            {
                step = s;
                paused = false;
            }

            void enterPause(lua_State* state, const char* reason)
            {
                lua_State* const prev = L;
                L = state;
                disarmStep();
                paused = true;
                sendEvent("stopped", {{"reason", reason}, {"threadId", 1}, {"allThreadsStopped", true}});
                while(paused && client.is_open())
                {
                    pump(100);
                }
                paused = false;
                releaseRefs();
                if(step != Step::None && client.is_open())
                {
                    lua_Debug ar;
                    stepDepth = lua_stackdepth(L);
                    stepLine = lua_getinfo(L, 0, "l", &ar) ? ar.currentline : 0;
                    armStep();
                }
                L = prev;
            }

            static void onBreak(lua_State* state, lua_Debug*)
            {
                auto& dbg = instance();
                if(!dbg.active || !dbg.client.is_open())
                {
                    return;
                }
                lua_Debug ar;
                if(!lua_getinfo(state, 0, "sl", &ar))
                {
                    return;
                }
                auto const depth = lua_stackdepth(state);
                bool stop = false;
                const char* reason = "breakpoint";
                if(ar.source != nullptr && ar.source[0] == '@')
                {
                    auto const key = normalizePath(ar.source + 1);
                    auto itr = dbg.breakpoints.find(key);
                    stop = itr != dbg.breakpoints.end() && itr->second.contains(ar.currentline);
                }
                if(!stop && dbg.step != Step::None)
                {
                    reason = "step";
                    switch(dbg.step)
                    {
                    case Step::In:
                        stop = depth != dbg.stepDepth || ar.currentline != dbg.stepLine;
                        break;
                    case Step::Over:
                        stop = depth < dbg.stepDepth || (depth == dbg.stepDepth && ar.currentline != dbg.stepLine);
                        break;
                    case Step::Out:
                        stop = depth < dbg.stepDepth;
                        break;
                    case Step::None:
                        break;
                    }
                }
                if(stop)
                {
                    dbg.step = Step::None;
                    dbg.enterPause(state, reason);
                }
            }
        };

        Debugger& Debugger::instance() noexcept
        {
            static Debugger dbg;
            return dbg;
        }
    } // namespace

    bool luauDebuggerStart(lua_State* L, uint16_t port, bool waitForClient)
    {
        return Debugger::instance().start(L, port, waitForClient);
    }

    void luauDebuggerPoll()
    {
        auto& dbg = Debugger::instance();
        if(dbg.active)
        {
            dbg.pump(0);
        }
    }

    void luauDebuggerDetach()
    {
        Debugger::instance().detach();
    }

    void luauDebuggerStop()
    {
        Debugger::instance().stop();
    }

    int luauDebugLevel() noexcept
    {
        return Debugger::instance().debugLevel;
    }

    void luauDebugOnLoad(lua_State* L, const char* chunkName)
    {
        Debugger::instance().onLoad(L, chunkName);
    }
} // namespace darmok

#else

namespace darmok
{
    bool luauDebuggerStart(lua_State*, uint16_t, bool)
    {
        return false;
    }

    void luauDebuggerPoll()
    {
    }

    void luauDebuggerDetach()
    {
    }

    void luauDebuggerStop()
    {
    }
} // namespace darmok

#endif
