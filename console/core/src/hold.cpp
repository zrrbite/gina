#include "gina/hold.hpp"

#include <algorithm>

namespace gina
{

void HeldKey::press(double _t)
{
    const bool repeat = held(_t);
    until_ = repeat ? std::max(until_, _t + REPEAT_S) : _t + FIRST_S;
}

void HeldKey::release()
{
    until_ = -1.0;
}

bool HeldKey::held(double _now) const
{
    return until_ >= 0.0 && _now <= until_;
}

} // namespace gina
