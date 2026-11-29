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

std::vector<Deer> herd(double _t, int _cols)
{
    std::vector<Deer> out;
    if (_cols <= 0)
    {
        return out;
    }
    // Each reindeer's own habits: how long it walks and grazes, how fast it
    // goes, where on the track it starts and how far into its cycle.
    struct Habit
    {
        double walkS;
        double grazeS;
        double colsPerS;
        double startShare;
        double phaseS;
    };
    static const Habit HABITS[] = {
        {9.0, 6.0, 4.0, 0.05, 0.0},
        {7.0, 8.0, 5.0, 0.40, 5.0},
        {11.0, 5.0, 3.0, 0.72, 11.0},
    };
    const double track = _cols + DEER_W; // on from the left edge, off past the right
    for (const Habit &h : HABITS)
    {
        const double t = std::max(0.0, _t) + h.phaseS;
        const double period = h.walkS + h.grazeS;
        const double into = std::fmod(t, period);
        const double walked = std::floor(t / period) * h.walkS + std::min(into, h.walkS);
        Deer d;
        d.grazing = into >= h.walkS;
        d.step = static_cast<int>(t * 3.0) % 2 == 0;
        d.col =
            static_cast<int>(std::fmod(h.startShare * track + walked * h.colsPerS, track)) - DEER_W;
        out.push_back(d);
    }
    return out;
}

} // namespace gina
