#include <darmok/progress.hpp>

namespace darmok
{
    LoadProgress::LoadProgress(LoadProgress& parent, float begin, float end) noexcept
        : _parent{parent}
        , _begin{begin}
        , _end{end}
    {
    }

    void LoadProgress::setParent(LoadProgress& parent, float begin, float end) noexcept
    {
        _parent = parent;
        _begin = begin;
        _end = end;
    }

    void LoadProgress::resetParent() noexcept
    {
        _parent.reset();
    }

    void LoadProgress::set(float fraction, std::string_view label) noexcept
    {
        fraction = fraction < 0.F ? 0.F : (fraction > 1.F ? 1.F : fraction);
        _fraction.store(fraction);
        if (!label.empty())
        {
            std::lock_guard lock{_mutex};
            _label = label;
        }
        if (_parent)
        {
            _parent->set(_begin + (_end - _begin) * fraction, label);
        }
        if (fraction >= 1.F)
        {
            resetParent();
        }
    }

    void LoadProgress::report(size_t done, size_t total, std::string_view label) noexcept
    {
        set(total == 0 ? 1.F : static_cast<float>(done) / static_cast<float>(total), label);
    }

    float LoadProgress::getFraction() const noexcept
    {
        return _fraction.load();
    }

    std::string LoadProgress::getLabel() const
    {
        std::lock_guard lock{_mutex};
        return _label;
    }

    bool LoadProgress::finished() const noexcept
    {
        return getFraction() >= 1.F;
    }

    void LoadProgress::reset() noexcept
    {
        std::lock_guard lock{_mutex};
        _parent.reset();
        _label.clear();
        _fraction.store(0.F);
    }
}
