#include "gina/zone.hpp"

namespace gina
{

Zone zoneFor(double _water, double _target, double _toleranceG)
{
    // The epsilon keeps a reading exactly on the edge (248.0 at 250 +- 2) on
    // the green side, as the tolerance reads.
    constexpr double EPS = 1e-9;
    if (_water < _target - _toleranceG - EPS)
    {
        return Zone::Under;
    }
    if (_water > _target + _toleranceG + EPS)
    {
        return Zone::Over;
    }
    return Zone::On;
}

} // namespace gina
