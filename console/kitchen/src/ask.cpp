#include "kitchen/ask.hpp"

namespace kitchen
{

bool AskSchedule::due(double _now) const
{
    return !asking_ && _now >= next_;
}

void AskSchedule::asked(double _now)
{
    asking_ = true;
    next_ = _now + everyS_;
}

void AskSchedule::answered(double _now, bool _ok)
{
    asking_ = false;
    if (_ok)
    {
        have_ = true;
        at_ = _now;
        next_ = _now + everyS_;
    }
    else
    {
        next_ = _now + retryS_;
    }
}

bool AskSchedule::fresh(double _now) const
{
    return have_ && _now - at_ < freshS_;
}

void AskSchedule::reset()
{
    asking_ = false;
    next_ = 0.0;
    have_ = false;
}

} // namespace kitchen
