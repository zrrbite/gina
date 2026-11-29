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

Season seasonFor(int _month, int _day)
{
    const bool advent = _month == 11 && _day >= 25;
    const bool december = _month == 12 && _day <= 26;
    return advent || december ? Season::Christmas : Season::None;
}

std::vector<Flake> snow(double _t, int _cols, int _rows)
{
    std::vector<Flake> out;
    if (_cols <= 0 || _rows <= 0)
    {
        return out;
    }
    const int count = std::clamp(_cols / 3, 1, 60);
    const double t = std::max(0.0, _t);
    for (int i = 0; i < count; ++i)
    {
        // Each flake's own numbers, from its index: a column, a speed, a
        // phase. Nothing random, so the same time is the same snow.
        const unsigned h = static_cast<unsigned>(i) * 2654435761u + 12345u;
        const int home = static_cast<int>((h >> 8) % static_cast<unsigned>(_cols));
        const double speed = 1.2 + static_cast<double>((h >> 16) % 100) / 60.0; // rows a second
        const double start = static_cast<double>((h >> 4) % static_cast<unsigned>(_rows));
        const double sway = std::sin(t * 0.6 + i) * 1.5;
        Flake f;
        f.row = static_cast<int>(std::fmod(start + t * speed, static_cast<double>(_rows)));
        f.col = std::clamp(home + static_cast<int>(std::lround(sway)), 0, _cols - 1);
        f.glyph = i % 3 == 0 ? '*' : '.';
        out.push_back(f);
    }
    return out;
}

} // namespace gina
