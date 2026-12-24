#include "roll.hpp"

#include <algorithm>
#include <cmath>

namespace gina
{

namespace
{
constexpr double PER_S = 14.0;      // of what is left, a second
constexpr double AS_GOOD_AS = 0.02; // entries: this near is there
} // namespace

void roll(double &_at, double _to, double _dtS)
{
    _at += (_to - _at) * std::min(1.0, _dtS * PER_S);
    if (std::fabs(_to - _at) < AS_GOOD_AS)
    {
        _at = _to;
    }
}

} // namespace gina
