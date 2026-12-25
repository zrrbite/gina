#include "gina/battery.hpp"

#include <algorithm>
#include <cmath>

namespace gina
{

void BatteryLevel::read(int _percent, double _t)
{
    lost(_t); // a connection nobody saw the end of
    read_ = _percent;
    readAt_ = _t;
}

void BatteryLevel::notified(int _percent)
{
    percent_ = _percent;
    read_ = -1;
    old_ = false;
}

void BatteryLevel::lost(double _t)
{
    if (readStands(_t))
    {
        notified(read_);
    }
    read_ = -1; // too soon to tell: it never counted
    if (percent_ >= 0 && !old_)
    {
        old_ = true;
        heardAt_ = _t;
    }
}

bool BatteryLevel::readStands(double _now) const
{
    return read_ >= 0 && _now - readAt_ >= SETTLE_S - 1e-9;
}

int BatteryLevel::percent(double _now) const
{
    return readStands(_now) ? read_ : percent_;
}

bool BatteryLevel::isOld(double _now) const
{
    return old_ && !readStands(_now);
}

double BatteryLevel::age(double _now) const
{
    return isOld(_now) ? std::max(0.0, _now - heardAt_) : 0.0;
}

BatteryState batteryState(int _percent, int _lowUnder)
{
    return _percent < _lowUnder ? BatteryState::Low
           : _percent < 50      ? BatteryState::Medium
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
