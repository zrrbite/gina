#include "gina/battery.hpp"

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

} // namespace gina
