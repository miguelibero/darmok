#include <darmok-editor/history.hpp>

#include <google/protobuf/util/message_differencer.h>
#include <google/protobuf/wrappers.pb.h>

#include <algorithm>
#include <unordered_set>

namespace darmok::editor
{
    namespace
    {
        using Any = google::protobuf::Any;
        using Differencer = google::protobuf::util::MessageDifferencer;
        using Kind = SceneChange::Kind;

        bool equals(const google::protobuf::Message& a, const google::protobuf::Message& b) noexcept
        {
            return Differencer::Equals(a, b);
        }

        template<typename T, typename V>
        Any pack(const V& value) noexcept
        {
            T wrapper;
            wrapper.set_value(value);
            Any any;
            if (!any.PackFrom(wrapper))
            {
                return Any{};
            }
            return any;
        }

        template<typename T>
        auto unpack(const std::optional<Any>& any) noexcept
        {
            T wrapper;
            if (!any || !any->UnpackTo(&wrapper))
            {
                wrapper.Clear();
            }
            return wrapper.value();
        }

        template<typename Map, typename Key>
        void setEntry(Map& map, const Key& key, const std::optional<Any>& value) noexcept
        {
            if (value)
            {
                map[key].CopyFrom(*value);
            }
            else
            {
                map.erase(key);
            }
        }

        template<typename Map, typename Make>
        void diffMap(const Map& before, const Map& after, SceneHistoryStep& step, Make make) noexcept
        {
            for (auto& [key, value] : before)
            {
                auto itr = after.find(key);
                if (itr == after.end())
                {
                    step.push_back(make(key, value, std::nullopt));
                }
                else if (!equals(value, itr->second))
                {
                    step.push_back(make(key, value, itr->second));
                }
            }
            for (auto& [key, value] : after)
            {
                if (before.find(key) == before.end())
                {
                    step.push_back(make(key, std::nullopt, value));
                }
            }
        }

        std::optional<Any> copy(OptionalRef<const Any> any) noexcept
        {
            if (!any)
            {
                return std::nullopt;
            }
            return *any;
        }
    }

    SceneHistory::SceneHistory(size_t maxSteps) noexcept
        : _maxSteps{ maxSteps }
    {
    }

    void SceneHistory::reset(const Scene& scene) noexcept
    {
        ++_revision;
        _baseline = scene;
        _undo.clear();
        _redo.clear();
    }

    uint64_t SceneHistory::getRevision() const noexcept
    {
        return _revision;
    }

    bool SceneHistory::commit(const Scene& current) noexcept
    {
        if (equals(_baseline, current))
        {
            return false;
        }
        auto step = diff(_baseline, current);
        if (step.empty())
        {
            return false;
        }
        _baseline = current;
        _redo.clear();
        _undo.push_back(std::move(step));
        while (_undo.size() > _maxSteps)
        {
            _undo.pop_front();
        }
        return true;
    }

    bool SceneHistory::canUndo() const noexcept
    {
        return !_undo.empty();
    }

    bool SceneHistory::canRedo() const noexcept
    {
        return !_redo.empty();
    }

    OptionalRef<const SceneHistoryStep> SceneHistory::undo() noexcept
    {
        if (_undo.empty())
        {
            return std::nullopt;
        }
        ++_revision;
        _redo.push_back(std::move(_undo.back()));
        _undo.pop_back();
        auto& step = _redo.back();
        apply(_baseline, step, false);
        return step;
    }

    OptionalRef<const SceneHistoryStep> SceneHistory::redo() noexcept
    {
        if (_redo.empty())
        {
            return std::nullopt;
        }
        ++_revision;
        _undo.push_back(std::move(_redo.back()));
        _redo.pop_back();
        auto& step = _undo.back();
        apply(_baseline, step, true);
        return step;
    }

    void SceneHistory::apply(Scene& scene, const SceneHistoryStep& step, bool forward) noexcept
    {
        if (forward)
        {
            for (auto itr = step.begin(); itr != step.end(); ++itr)
            {
                apply(scene, *itr, true);
            }
        }
        else
        {
            for (auto itr = step.rbegin(); itr != step.rend(); ++itr)
            {
                apply(scene, *itr, false);
            }
        }
    }

    void SceneHistory::apply(Scene& scene, const SceneChange& change, bool forward) noexcept
    {
        auto& value = forward ? change.after : change.before;
        switch (change.kind)
        {
        case Kind::Name:
            scene.set_name(unpack<google::protobuf::StringValue>(value));
            break;
        case Kind::EntityCount:
            scene.mutable_registry()->set_entities(unpack<google::protobuf::UInt32Value>(value));
            break;
        case Kind::SceneComponent:
            setEntry(*scene.mutable_scene_components(), change.typeId, value);
            break;
        case Kind::Component:
        {
            auto& types = *scene.mutable_registry()->mutable_components();
            if (value)
            {
                setEntry(*types[change.typeId].mutable_components(), change.entity, value);
            }
            else if (auto itr = types.find(change.typeId); itr != types.end())
            {
                itr->second.mutable_components()->erase(change.entity);
            }
            break;
        }
        case Kind::Asset:
            setEntry(*scene.mutable_assets()->mutable_assets(), change.path, value);
            break;
        }
    }

    SceneHistoryStep SceneHistory::diff(const Scene& before, const Scene& after) noexcept
    {
        SceneHistoryStep step;
        if (before.name() != after.name())
        {
            SceneChange change;
            change.kind = Kind::Name;
            change.before = pack<google::protobuf::StringValue>(before.name());
            change.after = pack<google::protobuf::StringValue>(after.name());
            step.push_back(std::move(change));
        }
        if (before.registry().entities() != after.registry().entities())
        {
            SceneChange change;
            change.kind = Kind::EntityCount;
            change.before = pack<google::protobuf::UInt32Value>(before.registry().entities());
            change.after = pack<google::protobuf::UInt32Value>(after.registry().entities());
            step.push_back(std::move(change));
        }

        diffMap(before.scene_components(), after.scene_components(), step,
            [](uint32_t typeId, OptionalRef<const Any> b, OptionalRef<const Any> a)
            {
                SceneChange change;
                change.kind = Kind::SceneComponent;
                change.typeId = typeId;
                change.before = copy(b);
                change.after = copy(a);
                return change;
            });

        std::unordered_set<uint32_t> typeIds;
        for (auto& [typeId, _] : before.registry().components())
        {
            typeIds.insert(typeId);
        }
        for (auto& [typeId, _] : after.registry().components())
        {
            typeIds.insert(typeId);
        }
        auto& emptyComps = protobuf::RegistryComponents::default_instance();
        for (auto typeId : typeIds)
        {
            auto bItr = before.registry().components().find(typeId);
            auto aItr = after.registry().components().find(typeId);
            auto& bComps = bItr == before.registry().components().end() ? emptyComps : bItr->second;
            auto& aComps = aItr == after.registry().components().end() ? emptyComps : aItr->second;
            diffMap(bComps.components(), aComps.components(), step,
                [typeId](uint32_t entity, OptionalRef<const Any> b, OptionalRef<const Any> a)
                {
                    SceneChange change;
                    change.kind = Kind::Component;
                    change.typeId = typeId;
                    change.entity = entity;
                    change.before = copy(b);
                    change.after = copy(a);
                    return change;
                });
        }

        diffMap(before.assets().assets(), after.assets().assets(), step,
            [](const std::string& path, OptionalRef<const Any> b, OptionalRef<const Any> a)
            {
                SceneChange change;
                change.kind = Kind::Asset;
                change.path = path;
                change.before = copy(b);
                change.after = copy(a);
                return change;
            });
        return step;
    }
}
