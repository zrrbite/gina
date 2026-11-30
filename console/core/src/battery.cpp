#include "gina/battery.hpp"

namespace gina
{

void BatteryLevel::read(int _percent)
{
    if (!measured_)
    {
        percent_ = _percent;
    }
}

void BatteryLevel::notified(int _percent)
{
    percent_ = _percent;
    measured_ = true;
}

int BatteryLevel::percent() const
{
    return percent_;
}

} // namespace gina
