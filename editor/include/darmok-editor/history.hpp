#pragma once

#include <darmok/optional_ref.hpp>
#include <darmok/protobuf/scene.pb.h>
#include <google/protobuf/any.pb.h>

#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <vector>

namespace darmok::editor
{
    struct SceneChange final
    {
        enum class Kind
        {
            Name,
            EntityCount,
            SceneComponent,
            Component,
            Asset,
        };

        using Any = google::protobuf::Any;

        Kind kind = Kind::Name;
        uint32_t typeId = 0;
        uint32_t entity = 0;
        std::string path;
        std::optional<Any> before;
        std::optional<Any> after;
    };

    using SceneHistoryStep = std::vector<SceneChange>;

    class SceneHistory final
    {
    public:
        using Scene = protobuf::Scene;

        explicit SceneHistory(size_t maxSteps = 200) noexcept;

        void reset(const Scene& scene) noexcept;
        bool commit(const Scene& current) noexcept;

        bool canUndo() const noexcept;
        bool canRedo() const noexcept;

        uint64_t getRevision() const noexcept;

        OptionalRef<const SceneHistoryStep> undo() noexcept;
        OptionalRef<const SceneHistoryStep> redo() noexcept;

        static void apply(Scene& scene, const SceneChange& change, bool forward) noexcept;
        static void apply(Scene& scene, const SceneHistoryStep& step, bool forward) noexcept;
        static SceneHistoryStep diff(const Scene& before, const Scene& after) noexcept;

    private:
        Scene _baseline;
        std::deque<SceneHistoryStep> _undo;
        std::vector<SceneHistoryStep> _redo;
        size_t _maxSteps;
        uint64_t _revision = 0;
    };
}
