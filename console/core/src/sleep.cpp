#include "gina/sleep.hpp"

namespace gina
{

bool SleepState::asleep() const
{
    return asleep_;
}

bool SleepState::saving() const
{
    return saving_;
}

void SleepState::saver()
{
    if (!asleep_)
    {
        saving_ = true;
    }
}

void SleepState::sleep()
{
    asleep_ = true;
    saving_ = false;
}

void SleepState::wake(double _now)
{
    if (asleep_ || saving_)
    {
        asleep_ = saving_ = false;
        wokeAt_ = _now;
    }
}

bool SleepState::admit(double _now)
{
    if (asleep_ || saving_)
    {
        wake(_now);
        return false;
    }
    return _now - wokeAt_ >= WAKE_SWALLOW_S;
}

} // namespace gina
