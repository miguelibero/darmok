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

    const std::shared_ptr<LuaCoroutineState>& LuaCoroutine::getState() const noexcept
    {
        return _state;
    }

    LuaCombinedYieldInstruction::LuaCombinedYieldInstruction(const std::vector<std::shared_ptr<ILuaYieldInstruction>>& instructions) noexcept
        : _instructions{instructions}
    {
    }

    void LuaCombinedYieldInstruction::update(float deltaTime)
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

    void LuaWaitForSeconds::bind(sol::state_view& lua) noexcept
    {
        lua.new_usertype<LuaWaitForSeconds>("WaitForSeconds",
                                            sol::factories(
                                                [](float secs)
                                                { return std::make_shared<LuaWaitForSeconds>(secs); }),
                                            sol::base_classes, sol::bases<ILuaYieldInstruction>());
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

    void LuaMoveTowards::bind(sol::state_view& lua) noexcept
    {
        lua.new_usertype<LuaMoveTowards>("MoveTowards",
                                         sol::factories(
                                             [](Transform& trans, const VarLuaTable<glm::vec3>& pos, float speed) -> std::shared_ptr<ILuaYieldInstruction>
                                             {
                                                 return std::make_shared<LuaMoveTowards>(trans, LuaGlm::tableGet(pos), speed);
                                             }),
                                         sol::base_classes, sol::bases<ILuaYieldInstruction>());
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

    void LuaRotateTowards::bind(sol::state_view& lua) noexcept
    {
        lua.new_usertype<LuaRotateTowards>("RotateTowards",
                                           sol::factories(
                                               [](Transform& trans, const VarLuaTable<glm::quat>& rot, float speed) -> std::shared_ptr<ILuaYieldInstruction>
                                               {
                                                   return std::make_shared<LuaRotateTowards>(trans, LuaGlm::tableGet(rot), speed);
                                               }),
                                           sol::base_classes, sol::bases<ILuaYieldInstruction>());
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

    void LuaEasePosition::bind(sol::state_view& lua) noexcept
    {
        lua.new_usertype<LuaEasePosition>("EasePosition",
                                          sol::factories(
                                              [](Transform& trans, const VarLuaTable<glm::vec3>& pos, float duration, EasingType easing) -> std::shared_ptr<ILuaYieldInstruction>
                                              {
                                                  return std::make_shared<LuaEasePosition>(trans, LuaGlm::tableGet(pos), duration, easing);
                                              },
                                              [](Transform& trans, const VarLuaTable<glm::vec3>& pos, float duration) -> std::shared_ptr<ILuaYieldInstruction>
                                              {
                                                  return std::make_shared<LuaEasePosition>(trans, LuaGlm::tableGet(pos), duration);
                                              }),
                                          sol::base_classes, sol::bases<ILuaYieldInstruction>());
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

    void LuaEaseRotation::bind(sol::state_view& lua) noexcept
    {
        lua.new_usertype<LuaEaseRotation>("EaseRotation",
                                          sol::factories(
                                              [](Transform& trans, const VarLuaTable<glm::quat>& rot, float duration, EasingType easing) -> std::shared_ptr<ILuaYieldInstruction>
                                              {
                                                  return std::make_shared<LuaEaseRotation>(trans, LuaGlm::tableGet(rot), duration, easing);
                                              },
                                              [](Transform& trans, const VarLuaTable<glm::quat>& rot, float duration) -> std::shared_ptr<ILuaYieldInstruction>
                                              {
                                                  return std::make_shared<LuaEaseRotation>(trans, LuaGlm::tableGet(rot), duration);
                                              },
                                              [](Transform& trans, float angle, const VarLuaTable<glm::vec3>& axis, float duration, EasingType easing) -> std::shared_ptr<ILuaYieldInstruction>
                                              {
                                                  return std::make_shared<LuaEaseRotation>(trans, angle, LuaGlm::tableGet(axis), duration, easing);
                                              },
                                              [](Transform& trans, float angle, const VarLuaTable<glm::vec3>& axis, float duration) -> std::shared_ptr<ILuaYieldInstruction>
                                              {
                                                  return std::make_shared<LuaEaseRotation>(trans, angle, LuaGlm::tableGet(axis), duration);
                                              }),
                                          sol::base_classes, sol::bases<ILuaYieldInstruction>());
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

    void LuaEaseScale::bind(sol::state_view& lua) noexcept
    {
        lua.new_usertype<LuaEaseScale>("EaseScale",
                                       sol::factories(
                                           [](Transform& trans, const VarLuaVecTable<glm::vec3>& scale, float duration, EasingType easing) -> std::shared_ptr<ILuaYieldInstruction>
                                           {
                                               return std::make_shared<LuaEaseScale>(trans, LuaGlm::tableGet(scale), duration, easing);
                                           },
                                           [](Transform& trans, const VarLuaVecTable<glm::vec3>& scale, float duration) -> std::shared_ptr<ILuaYieldInstruction>
                                           {
                                               return std::make_shared<LuaEaseScale>(trans, LuaGlm::tableGet(scale), duration);
                                           }),
                                       sol::base_classes, sol::bases<ILuaYieldInstruction>());
    }

    LuaPlayAnimation::LuaPlayAnimation(SkeletalAnimator& animator, const std::string& name) noexcept
        : _animator{animator}, _name{name}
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

    void LuaPlayAnimation::bind(sol::state_view& lua) noexcept
    {
        lua.new_usertype<LuaPlayAnimation>("PlayAnimation",
                                           sol::factories(
                                               [](SkeletalAnimator& anim, const std::string& name) -> std::shared_ptr<ILuaYieldInstruction>
                                               {
                                                   return std::make_shared<LuaPlayAnimation>(anim, name);
                                               }),
                                           sol::base_classes, sol::bases<ILuaYieldInstruction>());
    }

    // https://github.com/ThePhD/sol2/issues/296
    LuaBundledCoroutine::LuaBundledCoroutine(const sol::main_function& func) noexcept
        : thread{sol::thread::create(func.lua_state())}
    {
        // thread needs to be defined after coroutine
        // to guarantee that it's destroyed afterwards
        coroutine = sol::coroutine(thread.state(), func);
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

    void LuaCoroutineRunner::removeUpdater(LuaCoroutineState& state) noexcept
    {
        if(_app && (state.updater != nullptr))
        {
            _app->removeUpdater(*state.updater);
        }
        state.updater = nullptr;
        state.finished = true;
    }

    Task<LuaCoroutineRunner::Result> LuaCoroutineRunner::run(std::stop_token stop, FrameCoroutine& updater, std::shared_ptr<LuaCoroutineState> state) noexcept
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

        auto& coroutine = state->bundle->coroutine;
        // what the awaited instruction returns from yield()
        std::vector<sol::object> resumeValues;
        while(coroutine.runnable())
        {
            co_await stopPoint();
            auto result = LuaUtils::wrapResult(coroutine(sol::as_args(resumeValues)), "running coroutine");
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
                } while(!instr->finished());
                resumeValues = instr->resumeValues(sol::state_view{coroutine.lua_state()});
            }
        }
        co_return Result{};
    }

    LuaCoroutine LuaCoroutineRunner::startCoroutine(const sol::function& func) noexcept
    {
        auto const state = std::make_shared<LuaCoroutineState>();
        state->bundle = std::make_shared<LuaBundledCoroutine>(func);
        if(!_app)
        {
            state->finished = true;
            return LuaCoroutine{state};
        }
        auto& updater = _app->startCoroutine([state](std::stop_token stop, FrameCoroutine& updater)
                                             { return run(std::move(stop), updater, state); });
        state->updater = &updater;
        _running.push_back(state);
        return LuaCoroutine{state};
    }

    bool LuaCoroutineRunner::stopCoroutine(const LuaCoroutine& coroutine) noexcept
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
			if (!state->finished)
			{
				return false;
			}
			removeUpdater(*state);
			return true; });
        return {};
    }

    std::shared_ptr<ILuaYieldInstruction> LuaCoroutineRunner::readYieldInstruction(const sol::object& obj) noexcept
    {
        auto const type = obj.get_type();
        if(type == sol::type::table)
        {
            auto table = obj.as<sol::table>();
            size_t const count = table.size();
            std::vector<std::shared_ptr<ILuaYieldInstruction>> instructions;
            instructions.reserve(count);
            for(size_t i = 1; i <= count; ++i)
            {
                if(auto const instr = readYieldInstruction(table[i]))
                {
                    instructions.push_back(instr);
                }
            }
            return std::make_shared<LuaCombinedYieldInstruction>(instructions);
        }
        if(obj.get_type() == sol::type::number)
        {
            return std::make_shared<LuaWaitForSeconds>(obj.as<float>());
        }
        if(obj.is<std::shared_ptr<ILuaYieldInstruction>>())
        {
            return obj.as<std::shared_ptr<ILuaYieldInstruction>>();
        }
        if(obj.is<LuaCombinedYieldInstruction>())
        {
            return std::make_shared<LuaCombinedYieldInstruction>(obj.as<LuaCombinedYieldInstruction>());
        }
        if(obj.is<LuaWaitForSeconds>())
        {
            return std::make_shared<LuaWaitForSeconds>(obj.as<LuaWaitForSeconds>());
        }
        if(obj.is<LuaCoroutine>())
        {
            return std::make_shared<LuaCoroutine>(obj.as<LuaCoroutine>());
        }
        return nullptr;
    }

    void LuaCoroutineRunner::bind(sol::state_view& lua) noexcept
    {
        LuaWaitForSeconds::bind(lua);
        LuaMoveTowards::bind(lua);
        LuaRotateTowards::bind(lua);
        LuaEasePosition::bind(lua);
        LuaEaseRotation::bind(lua);
        LuaEaseScale::bind(lua);
        LuaPlayAnimation::bind(lua);

        LuaUtils::newEnum<EasingType>(lua, "EasingType");
    }

} // namespace darmok