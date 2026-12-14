#include "lua/coroutine.hpp"
#include "lua/glm.hpp"
#include "lua/utils.hpp"
#include <cstddef>
#include <darmok/coroutine.hpp>
#include <darmok/easing.hpp>
#include <darmok/expected.hpp>
#include <darmok/math.hpp>
#include <darmok/skeleton.hpp>
#include <darmok/task.hpp>
#include <darmok/transform.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/fwd.hpp>
#include <memory>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace darmok
{
    LuaCoroutine::LuaCoroutine(std::shared_ptr<LuaCoroutineState> state) noexcept
        : _state{std::move(state)}
    {
    }

    bool LuaCoroutine::finished() const noexcept
    {
        return !_state || _state->finished;
    }

    const std::shared_ptr<LuaCoroutineState>& LuaCoroutine::getState() const
    {
        return _state;
    }

    LuaCombinedYieldInstruction::LuaCombinedYieldInstruction(const std::vector<std::shared_ptr<ILuaYieldInstruction>>& instructions) noexcept
        : _instructions{instructions}
    {
    }

    void LuaCombinedYieldInstruction::update(float deltaTime) noexcept
    {
        for(auto const& instr : _instructions)
        {
            instr->update(deltaTime);
        }
    }

    bool LuaCombinedYieldInstruction::finished() const noexcept
    {
        for(const auto& instr : _instructions)
        {
            if(!instr->finished())
            {
                return false;
            }
        }
        return true;
    }

    LuaWaitForSeconds::LuaWaitForSeconds(float secs) noexcept
        : _secs{secs}
    {
    }

    void LuaWaitForSeconds::update(float deltaTime) noexcept
    {
        _secs -= deltaTime;
    }

    bool LuaWaitForSeconds::finished() const noexcept
    {
        return _secs <= 0;
    }

    void LuaWaitForSeconds::bind(lua_State* L)
    {
        luabridge::getGlobalNamespace(L)
            .deriveClass<LuaWaitForSeconds, ILuaYieldInstruction>("WaitForSeconds", luaClassOptions)
            .addConstructorFrom<std::shared_ptr<LuaWaitForSeconds>>(
                [](float secs)
        {
            return std::make_shared<LuaWaitForSeconds>(secs);
        });
    }

    LuaMoveTowards::LuaMoveTowards(Transform& trans, const glm::vec3& position, float speed) noexcept
        : _trans{trans}, _position{position}, _speed{speed}
    {
    }

    void LuaMoveTowards::update(float deltaTime) noexcept
    {
        glm::vec3 pos = _trans.get().getPosition();
        pos = Math::moveTowards(pos, _position, deltaTime * _speed);
        _trans.get().setPosition(pos);
    }

    bool LuaMoveTowards::finished() const noexcept
    {
        return _trans.get().getPosition() == _position;
    }

    void LuaMoveTowards::bind(lua_State* L)
    {
                luabridge::getGlobalNamespace(L)
            .deriveClass<LuaMoveTowards, ILuaYieldInstruction>("MoveTowards", luaClassOptions)
            .addConstructorFrom<std::shared_ptr<LuaMoveTowards>>(
                                             [](Transform& trans, const LuaTableArg<glm::vec3>& pos, float speed) -> std::shared_ptr<LuaMoveTowards>
        {
            return std::make_shared<LuaMoveTowards>(trans, pos, speed);
        });
    }

    LuaRotateTowards::LuaRotateTowards(Transform& trans, const glm::quat& rotation, float speed) noexcept
        : _trans{trans}, _rotation{rotation}, _speed{speed}
    {
    }

    void LuaRotateTowards::update(float deltaTime) noexcept
    {
        glm::quat rot = _trans.get().getRotation();
        rot = Math::rotateTowards(rot, _rotation, deltaTime * _speed);
        _trans.get().setRotation(rot);
    }

    bool LuaRotateTowards::finished() const noexcept
    {
        return _trans.get().getRotation() == _rotation;
    }

    void LuaRotateTowards::bind(lua_State* L)
    {
                luabridge::getGlobalNamespace(L)
            .deriveClass<LuaRotateTowards, ILuaYieldInstruction>("RotateTowards", luaClassOptions)
            .addConstructorFrom<std::shared_ptr<LuaRotateTowards>>(
                                               [](Transform& trans, const LuaTableArg<glm::quat>& rot, float speed) -> std::shared_ptr<LuaRotateTowards>
        {
            return std::make_shared<LuaRotateTowards>(trans, rot, speed);
        });
    }

    LuaEasePosition::LuaEasePosition(Transform& trans, const glm::vec3& position, float duration, EasingType easing) noexcept
        : _trans{trans}, _startPosition{trans.getPosition()}, _endPosition{position}, _duration{duration}, _easing{easing}
    {
    }

    void LuaEasePosition::update(float deltaTime) noexcept
    {
        _normalizedTime += _duration > 0.F ? deltaTime / _duration : 1.F;
        if(_normalizedTime >= 1.F)
        {
            _trans.get().setPosition(_endPosition);
            _normalizedTime = 1.F;
            return;
        }
        auto const f = Easing::apply(_easing, _normalizedTime, 0.F, 1.F);
        auto const pos = Math::lerp(_startPosition, _endPosition, f);
        _trans.get().setPosition(pos);
    }

    bool LuaEasePosition::finished() const noexcept
    {
        return _normalizedTime >= 1.F;
    }

    void LuaEasePosition::bind(lua_State* L)
    {
                luabridge::getGlobalNamespace(L)
            .deriveClass<LuaEasePosition, ILuaYieldInstruction>("EasePosition", luaClassOptions)
            .addConstructorFrom<std::shared_ptr<LuaEasePosition>>(
                                              [](Transform& trans, const LuaTableArg<glm::vec3>& pos, float duration, EasingType easing) -> std::shared_ptr<LuaEasePosition>
        {
            return std::make_shared<LuaEasePosition>(trans, pos, duration, easing);
        },
                                              [](Transform& trans, const LuaTableArg<glm::vec3>& pos, float duration) -> std::shared_ptr<LuaEasePosition>
        {
            return std::make_shared<LuaEasePosition>(trans, pos, duration);
        });
    }

    LuaEaseRotation::LuaEaseRotation(Transform& trans, const glm::quat& rotation, float duration, EasingType easing) noexcept
        : _trans{trans}, _startRotation{trans.getRotation()}, _endRotation{rotation}, _angle{0.F}, _axis{0}, _duration{duration}, _normalizedTime{0.F}, _easing{easing}
    {
    }

    LuaEaseRotation::LuaEaseRotation(Transform& trans, float angle, const glm::vec3& axis, float duration, EasingType easing) noexcept
        : _trans{trans}, _startRotation{trans.getRotation()}, _endRotation{_startRotation * glm::angleAxis(angle, axis)}, _angle{angle}, _axis{axis}, _duration{duration}, _normalizedTime{0.F}, _easing{easing}
    {
    }

    void LuaEaseRotation::update(float deltaTime) noexcept
    {
        _normalizedTime += _duration > 0.F ? deltaTime / _duration : 1.F;
        if(_normalizedTime >= 1.F)
        {
            _trans.get().setRotation(_endRotation);
            _normalizedTime = 1.F;
            return;
        }
        auto const f = Easing::apply(_easing, _normalizedTime, 0.F, 1.F);

        glm::quat rot;
        if(_angle != 0.F)
        {
            rot = _startRotation * glm::angleAxis(_angle * f, _axis);
        }
        else
        {
            rot = glm::slerp(_startRotation, _endRotation, f);
        }

        _trans.get().setRotation(rot);
    }

    bool LuaEaseRotation::finished() const noexcept
    {
        return _normalizedTime >= 1.F;
    }

    void LuaEaseRotation::bind(lua_State* L)
    {
                luabridge::getGlobalNamespace(L)
            .deriveClass<LuaEaseRotation, ILuaYieldInstruction>("EaseRotation", luaClassOptions)
            .addConstructorFrom<std::shared_ptr<LuaEaseRotation>>(
                                              [](Transform& trans, const LuaTableArg<glm::quat>& rot, float duration, EasingType easing) -> std::shared_ptr<LuaEaseRotation>
        {
            return std::make_shared<LuaEaseRotation>(trans, rot, duration, easing);
        },
                                              [](Transform& trans, const LuaTableArg<glm::quat>& rot, float duration) -> std::shared_ptr<LuaEaseRotation>
        {
            return std::make_shared<LuaEaseRotation>(trans, rot, duration);
        },
                                              [](Transform& trans, float angle, const LuaTableArg<glm::vec3>& axis, float duration, EasingType easing) -> std::shared_ptr<LuaEaseRotation>
        {
            return std::make_shared<LuaEaseRotation>(trans, angle, axis, duration, easing);
        },
                                              [](Transform& trans, float angle, const LuaTableArg<glm::vec3>& axis, float duration) -> std::shared_ptr<LuaEaseRotation>
        {
            return std::make_shared<LuaEaseRotation>(trans, angle, axis, duration);
        });
    }

    LuaEaseScale::LuaEaseScale(Transform& trans, const glm::vec3& scale, float duration, EasingType easing) noexcept
        : _trans{trans}, _startScale{trans.getScale()}, _endScale{scale}, _duration{duration}, _easing{easing}
    {
    }

    void LuaEaseScale::update(float deltaTime) noexcept
    {
        _normalizedTime += _duration > 0.F ? deltaTime / _duration : 1.F;
        if(_normalizedTime >= 1.F)
        {
            _trans.get().setScale(_endScale);
            _normalizedTime = 1.F;
            return;
        }
        auto const f = Easing::apply(_easing, _normalizedTime, 0.F, 1.F);
        auto const scale = Math::lerp(_startScale, _endScale, f);
        _trans.get().setScale(scale);
    }

    bool LuaEaseScale::finished() const noexcept
    {
        return _normalizedTime >= 1.F;
    }

    void LuaEaseScale::bind(lua_State* L)
    {
                luabridge::getGlobalNamespace(L)
            .deriveClass<LuaEaseScale, ILuaYieldInstruction>("EaseScale", luaClassOptions)
            .addConstructorFrom<std::shared_ptr<LuaEaseScale>>(
                                           [](Transform& trans, const LuaTableBroadcastArg<glm::vec3>& scale, float duration, EasingType easing) -> std::shared_ptr<LuaEaseScale>
        {
            return std::make_shared<LuaEaseScale>(trans, scale, duration, easing);
        },
                                           [](Transform& trans, const LuaTableBroadcastArg<glm::vec3>& scale, float duration) -> std::shared_ptr<LuaEaseScale>
        {
            return std::make_shared<LuaEaseScale>(trans, scale, duration);
        });
    }

    LuaPlayAnimation::LuaPlayAnimation(SkeletalAnimator& animator, std::string name) noexcept
        : _animator{animator}, _name{std::move(name)}
    {
        _animator->addListener(*this);
        auto const state = _animator->getCurrentState();
        if(!state || state->getName() != _name)
        {
            if(!_animator->play(_name))
            {
                _finished = true;
            }
        }
    }

    LuaPlayAnimation::~LuaPlayAnimation() noexcept
    {
        if(_animator)
        {
            _animator->removeListener(*this);
        }
    }

    bool LuaPlayAnimation::finished() const noexcept
    {
        return _finished;
    }

    void LuaPlayAnimation::onAnimatorDestroyed(SkeletalAnimator& /*animator*/) noexcept
    {
        _animator.reset();
    }

    void LuaPlayAnimation::onAnimatorStateFinished(SkeletalAnimator& /*animator*/, std::string_view state) noexcept
    {
        if(state != _name)
        {
            return;
        }
        _finished = true;
        if(_animator)
        {
            _animator->removeListener(*this);
        }
        _animator.reset();
    }

    void LuaPlayAnimation::bind(lua_State* L)
    {
                luabridge::getGlobalNamespace(L)
            .deriveClass<LuaPlayAnimation, ILuaYieldInstruction>("PlayAnimation", luaClassOptions)
            .addConstructorFrom<std::shared_ptr<LuaPlayAnimation>>(
                                               [](SkeletalAnimator& anim, const std::string& name) -> std::shared_ptr<LuaPlayAnimation>
        {
            return std::make_shared<LuaPlayAnimation>(anim, name);
        });
    }

    LuaBundledCoroutine::LuaBundledCoroutine(const LuaRef& func) noexcept
        : _thread{func.state()}, _func{LuaUtils::mainRef(func)}, _state{nullptr}
    {
        auto* L = _func.state();
        // the reference keeps the thread alive
        _state = lua_newthread(L);
        _thread = LuaRef::fromStack(L);
    }

    lua_State* LuaBundledCoroutine::getMainState() const noexcept
    {
        return _func.state();
    }

    bool LuaBundledCoroutine::runnable() const noexcept
    {
        return !_finished;
    }

    expected<LuaRef, std::string> LuaBundledCoroutine::resume(const std::vector<LuaRef>& args, std::string_view prefix) noexcept
    {
        auto* L = getMainState();
        if(_finished)
        {
            return unexpected{LuaUtils::prefixError("coroutine is not runnable", prefix)};
        }
        auto const status = lua_status(_state);
        int nargs = 0;
        if(status == LUA_OK && lua_gettop(_state) == 0)
        {
            // first run, the function is the start of the thread
            _func.push(_state);
        }
        if(!lua_checkstack(_state, static_cast<int>(args.size()) + 1))
        {
            _finished = true;
            return unexpected{LuaUtils::prefixError("not enough stack space", prefix)};
        }
        for(auto const& arg : args)
        {
            arg.push(_state);
            ++nargs;
        }
        int nres = 0;
        auto const result = lua_resume(_state, L, nargs, &nres);
        if(result == LUA_OK)
        {
            _finished = true;
        }
        else if(result != LUA_YIELD)
        {
            _finished = true;
            std::string err = "unknown error";
            if(lua_gettop(_state) > 0)
            {
                size_t len = 0;
                auto const* msg = luaL_tolstring(_state, -1, &len);
                err.assign(msg, len);
                lua_pop(_state, 2);
            }
            return unexpected{LuaUtils::prefixError(err, prefix)};
        }
        // the first yielded or returned value, nil if there are none
        LuaRef value{L};
        if(nres > 0)
        {
            lua_pushvalue(_state, -nres);
            lua_xmove(_state, L, 1);
            value = LuaRef::fromStack(L);
        }
        lua_pop(_state, nres);
        return value;
    }

    expected<void, std::string> LuaCoroutineRunner::init(App& app) noexcept
    {
        _app = app;
        return {};
    }

    expected<void, std::string> LuaCoroutineRunner::shutdown() noexcept
    {
        for(auto const& state : _running)
        {
            removeUpdater(*state);
        }
        _running.clear();
        _app.reset();
        return {};
    }

    void LuaCoroutineRunner::removeUpdater(LuaCoroutineState& state)
    {
        if(_app && (state.updater != nullptr))
        {
            _app->removeUpdater(*state.updater);
        }
        state.updater = nullptr;
        state.finished = true;
    }

    Task<LuaCoroutineRunner::Result> LuaCoroutineRunner::run(std::stop_token stop, FrameCoroutine& updater, std::shared_ptr<LuaCoroutineState> state)
    {
        // runs when the task ends, finishes or is destroyed while suspended
        struct FinishGuard final
        {
            LuaCoroutineState& state;
            ~FinishGuard()
            {
                state.finished = true;
            }
        } guard{*state};

        auto& coroutine = *state->bundle;
        // what the awaited instruction returns from yield()
        std::vector<LuaRef> resumeValues;
        while(coroutine.runnable())
        {
            co_await stopPoint();
            auto result = coroutine.resume(resumeValues, "running coroutine");
            resumeValues.clear();
            if(!result)
            {
                co_return unexpected{std::move(result).error()};
            }
            if(!coroutine.runnable())
            {
                break;
            }
            auto const instr = readYieldInstruction(result.value());
            if(!instr)
            {
                // plain yield, continue next frame
                co_await updater.nextFrame();
            }
            else
            {
                // same order as before: update first, then check if finished
                do
                {
                    auto const dt = co_await updater.nextFrame();
                    instr->update(dt);
                }
                while(!instr->finished());
                resumeValues = instr->resumeValues(coroutine.getMainState());
            }
        }
        co_return Result{};
    }

    LuaCoroutine LuaCoroutineRunner::startCoroutine(const LuaRef& func)
    {
        auto const state = std::make_shared<LuaCoroutineState>();
        state->bundle = std::make_shared<LuaBundledCoroutine>(func);
        if(!_app)
        {
            state->finished = true;
            return LuaCoroutine{state};
        }
        auto& updater = _app->startCoroutine([state](std::stop_token stop, FrameCoroutine& updater)
        {
            return run(std::move(stop), updater, state);
        });
        state->updater = &updater;
        _running.push_back(state);
        return LuaCoroutine{state};
    }

    bool LuaCoroutineRunner::stopCoroutine(const LuaCoroutine& coroutine)
    {
        const auto& state = coroutine.getState();
        if(!state || state->finished)
        {
            return false;
        }
        // the coroutine can stop itself, so don't destroy the task from here,
        // ask the updater to drop it, the runner removes it in the next update
        state->finished = true;
        if(state->updater != nullptr)
        {
            state->updater->stop();
        }
        return true;
    }

    expected<void, std::string> LuaCoroutineRunner::update(float /*deltaTime*/) noexcept
    {
        std::erase_if(_running, [this](auto& state)
        {
            if(!state->finished)
            {
                return false;
            }
            removeUpdater(*state);
            return true;
        });
        return {};
    }

    std::shared_ptr<ILuaYieldInstruction> LuaCoroutineRunner::readYieldInstruction(const LuaRef& obj)
    {
        if(obj.isTable())
        {
            size_t const count = obj.length();
            std::vector<std::shared_ptr<ILuaYieldInstruction>> instructions;
            instructions.reserve(count);
            for(size_t i = 1; i <= count; ++i)
            {
                if(auto const instr = readYieldInstruction(LuaRef{obj[i]}))
                {
                    instructions.push_back(instr);
                }
            }
            return std::make_shared<LuaCombinedYieldInstruction>(instructions);
        }
        if(obj.isNumber())
        {
            return std::make_shared<LuaWaitForSeconds>(obj.unsafe_cast<float>());
        }
        if(!obj.isUserdata())
        {
            return nullptr;
        }
        if(obj.isInstance<LuaCombinedYieldInstruction>())
        {
            return std::make_shared<LuaCombinedYieldInstruction>(obj.unsafe_cast<LuaCombinedYieldInstruction>());
        }
        // waiting instructions are copied, so they can be reused
        if(obj.isInstance<LuaWaitForSeconds>())
        {
            return std::make_shared<LuaWaitForSeconds>(obj.unsafe_cast<LuaWaitForSeconds>());
        }
        if(obj.isInstance<LuaCoroutine>())
        {
            return std::make_shared<LuaCoroutine>(obj.unsafe_cast<LuaCoroutine>());
        }
        if(obj.isInstance<ILuaYieldInstruction*>())
        {
            // derived instruction, keep the lua object alive while it is used
            auto* ptr = obj.unsafe_cast<ILuaYieldInstruction*>();
            return std::shared_ptr<ILuaYieldInstruction>{ptr, [keep = obj](ILuaYieldInstruction*) {}};
        }
        return nullptr;
    }

    void LuaCoroutineRunner::bind(lua_State* L)
    {
        luabridge::getGlobalNamespace(L).beginClass<ILuaYieldInstruction>("YieldInstruction", luaClassOptions).endClass();
        luabridge::getGlobalNamespace(L)
            .deriveClass<LuaCoroutine, ILuaYieldInstruction>("Coroutine", luaClassOptions)
            .endClass();

        LuaWaitForSeconds::bind(L);
        LuaMoveTowards::bind(L);
        LuaRotateTowards::bind(L);
        LuaEasePosition::bind(L);
        LuaEaseRotation::bind(L);
        LuaEaseScale::bind(L);
        LuaPlayAnimation::bind(L);

        LuaUtils::newEnum<EasingType>(L, "EasingType");
    }

} // namespace darmok
