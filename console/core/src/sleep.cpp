#include "gina/sleep.hpp"

namespace gina
{

bool SleepState::asleep() const
{
    return asleep_;
}

void SleepState::sleep()
{
    asleep_ = true;
}

void SleepState::wake(double _now)
{
    if (asleep_)
    {
        asleep_ = false;
        wokeAt_ = _now;
    }
}

bool SleepState::admit(double _now)
{
    if (asleep_)
    {
        wake(_now);
        return false;
    }
    return _now - wokeAt_ >= WAKE_SWALLOW_S;
}

} // namespace gina
