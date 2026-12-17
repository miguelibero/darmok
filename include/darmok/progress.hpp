#pragma once

#include <darmok/export.h>
#include <darmok/optional_ref.hpp>

#include <atomic>
#include <cstddef>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

namespace darmok
{
    class DARMOK_EXPORT LoadProgress final
    {
      public:
        LoadProgress() noexcept = default;
        LoadProgress(LoadProgress& parent, float begin, float end) noexcept;

        void setParent(LoadProgress& parent, float begin = 0.F, float end = 1.F) noexcept;
        void resetParent() noexcept;
        void set(float fraction, std::string_view label = {}) noexcept;
        void report(size_t done, size_t total, std::string_view label = {}) noexcept;
        [[nodiscard]] float getFraction() const noexcept;
        [[nodiscard]] std::string getLabel() const;
        [[nodiscard]] bool finished() const noexcept;
        void reset() noexcept;

      private:
        OptionalRef<LoadProgress> _parent;
        float _begin{0.F};
        float _end{1.F};
        std::atomic<float> _fraction{0.F};
        mutable std::mutex _mutex;
        std::string _label;
    };
} // namespace darmok
