#include "saver.hpp"

#include <algorithm>
#include <cmath>

namespace gina
{

namespace
{

// Slow enough to read the time off; cells are about twice as tall as wide.
constexpr double COLS_PER_S = 4.0;
constexpr double ROWS_PER_S = 1.5;

// A position travelling _distance along a back-and-forth track of length
// _range, counting the edges hit into _bounces.
int reflect(double _distance, int _range, int &_bounces)
{
    if (_range <= 0)
    {
        return 0;
    }
    _bounces += static_cast<int>(std::floor(_distance / _range));
    const double period = 2.0 * _range;
    const double p = std::fmod(_distance, period);
    const double pos = p <= _range ? p : period - p;
    return std::clamp(static_cast<int>(std::lround(pos)), 0, _range);
}

} // namespace

Bounce bounce(double _t, int _cols, int _rows, int _boxW, int _boxH)
{
    Bounce b;
    const double t = std::max(0.0, _t);
    b.col = reflect(t * COLS_PER_S, std::max(0, _cols - _boxW), b.bounces);
    b.row = reflect(t * ROWS_PER_S, std::max(0, _rows - _boxH), b.bounces);
    return b;
}

} // namespace gina
