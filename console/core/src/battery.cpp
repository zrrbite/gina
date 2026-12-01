#include "gina/battery.hpp"

#include <algorithm>
#include <cmath>

namespace gina
{

void BatteryLevel::read(int _percent, double _t)
{
    if (!measured_)
    {
        percent_ = _percent;
        readAt_ = _t;
    }
}

void BatteryLevel::notified(int _percent)
{
    percent_ = _percent;
    measured_ = true;
}

int BatteryLevel::percent(double _now) const
{
    if (!measured_ && _now - readAt_ < SETTLE_S - 1e-9)
    {
        return -1;
    }
    return percent_;
}

BatteryState batteryState(int _percent)
{
    return _percent < 20   ? BatteryState::Low
           : _percent < 50 ? BatteryState::Medium
                           : BatteryState::Good;
}

int batteryCells(int _percent, int _cells)
{
    if (_cells <= 0 || _percent <= 0)
    {
        return 0;
    }
    if (_percent >= 100)
    {
        return _cells;
    }
    const int lit = static_cast<int>(std::lround(_percent * _cells / 100.0));
    return std::clamp(lit, 1, std::max(1, _cells - 1));
}

} // namespace gina
