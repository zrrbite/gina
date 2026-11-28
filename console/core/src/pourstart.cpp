#include "gina/pourstart.hpp"

#include <algorithm>

namespace gina
{

namespace
{
constexpr double EPS = 1e-9;
} // namespace

PourDetector::PourDetector(const PourConfig &_config) : config_(_config) {}

void PourDetector::reset(double _t, double _grams, uint32_t _raw)
{
    level_ = {_t, _grams, _raw};
    recent_.clear();
    riseStart_.reset();
    jumped_ = false;
    reported_ = false;
}

std::optional<PourStart> PourDetector::update(double _t, double _grams, uint32_t _raw)
{
    if (reported_)
    {
        return std::nullopt;
    }

    // Still for steadySeconds: a new level, whatever came before it. Keep one
    // reading at or before the window's start, so the window is known to
    // span the whole period.
    recent_.push_back({_t, _grams, _raw});
    const double windowStart = _t - config_.steadySeconds;
    while (recent_.size() > 1 && recent_[1].t <= windowStart + EPS)
    {
        recent_.pop_front();
    }
    if (recent_.front().t <= windowStart + EPS)
    {
        const auto [lo, hi] = std::minmax_element(recent_.begin(), recent_.end(),
                                                  [](const Reading &_a, const Reading &_b)
                                                  { return _a.grams < _b.grams; });
        if (hi->grams - lo->grams <= config_.steadyBandG + EPS)
        {
            level_ = recent_.back();
            riseStart_.reset();
            jumped_ = false;
            return std::nullopt;
        }
    }

    if (_grams <= level_.grams + config_.startG)
    {
        riseStart_.reset(); // back down: whatever it was, it wasn't a pour
        jumped_ = false;
        return std::nullopt;
    }
    if (!riseStart_)
    {
        riseStart_ = _t;
    }
    if (!jumped_ && _grams > level_.grams + config_.pourG)
    {
        if (_t - *riseStart_ >= config_.riseS - EPS)
        {
            reported_ = true;
            return PourStart{*riseStart_, level_.grams, level_.raw};
        }
        jumped_ = true; // there all at once: set down, not poured
    }
    return std::nullopt;
}

} // namespace gina
