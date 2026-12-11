#include "saver.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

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

// A blizzard: one in each BLIZZARD_EVERY_S, BLIZZARD_S long, coming on and
// dying down over BLIZZARD_RAMP_S at either end.
constexpr double BLIZZARD_EVERY_S = 180.0;
constexpr double BLIZZARD_S = 45.0;
constexpr double BLIZZARD_RAMP_S = 8.0;
constexpr double WIND_COLS_PER_S = 12.0; // sideways, at its height
constexpr double BLIZZARD_FALL = 1.0;    // and this much faster down

// Seconds into the k-th three minutes its blizzard starts: somewhere between
// half a minute in and over by half a minute from the end, so a minute or more
// of calm comes between two of them, and the same every time.
double blizzardStart(long _k)
{
    unsigned h = static_cast<unsigned>(_k) * 2654435761u + 0x9E3779B9u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    const double room = BLIZZARD_EVERY_S - BLIZZARD_S - 60.0;
    return 30.0 + static_cast<double>(h % 1000) / 1000.0 * room;
}

// How hard it blows _u seconds after a blizzard starts.
double blizzardAt(double _u)
{
    if (_u <= 0.0 || _u >= BLIZZARD_S)
    {
        return 0.0;
    }
    const double x = std::min(1.0, std::min(_u, BLIZZARD_S - _u) / BLIZZARD_RAMP_S);
    return x * x * (3.0 - 2.0 * x); // smoothly
}

// All a blizzard has blown _u seconds after it starts: blizzardAt summed up
// to there, so what it carries moves smoothly as it comes and goes.
double blizzardBlown(double _u)
{
    const double r = BLIZZARD_RAMP_S;
    auto ramp = [&](double _x) { return r * (_x * _x * _x - _x * _x * _x * _x / 2.0); };
    if (_u <= 0.0)
    {
        return 0.0;
    }
    if (_u < r)
    {
        return ramp(_u / r);
    }
    if (_u < BLIZZARD_S - r)
    {
        return r / 2.0 + (_u - r);
    }
    if (_u < BLIZZARD_S)
    {
        return (BLIZZARD_S - r) - ramp((BLIZZARD_S - _u) / r);
    }
    return BLIZZARD_S - r;
}

// All the blizzards have blown in the first _t seconds.
double blownSoFar(double _t)
{
    const double t = std::max(0.0, _t);
    const auto k = static_cast<long>(t / BLIZZARD_EVERY_S);
    const double into = t - static_cast<double>(k) * BLIZZARD_EVERY_S;
    return static_cast<double>(k) * (BLIZZARD_S - BLIZZARD_RAMP_S) +
           blizzardBlown(into - blizzardStart(k));
}

} // namespace

double blizzard(double _t)
{
    const double t = std::max(0.0, _t);
    const auto k = static_cast<long>(t / BLIZZARD_EVERY_S);
    return blizzardAt(t - static_cast<double>(k) * BLIZZARD_EVERY_S - blizzardStart(k));
}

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
    const bool newYearsDay = _month == 1 && _day == 1;
    return advent || _month == 12 || newYearsDay ? Season::Christmas : Season::None;
}

bool parseDate(const std::string &_text, std::tm &_io)
{
    int year = 0;
    int month = 0;
    int day = 0;
    int used = 0;
    if (std::sscanf(_text.c_str(), "%4d-%2d-%2d%n", &year, &month, &day, &used) != 3 || used != 10)
    {
        return false;
    }
    const std::string time = _text.substr(10);
    auto digit = [&](std::size_t _i) { return std::isdigit(static_cast<unsigned char>(time[_i])); };
    int hour = -1;
    int minute = -1;
    if (!time.empty())
    {
        if (time.size() != 6 || (time[0] != 'T' && time[0] != ' ') || time[3] != ':' || !digit(1) ||
            !digit(2) || !digit(4) || !digit(5))
        {
            return false;
        }
        hour = std::stoi(time.substr(1, 2));
        minute = std::stoi(time.substr(4, 2));
    }
    if (month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59)
    {
        return false;
    }
    _io.tm_year = year - 1900;
    _io.tm_mon = month - 1;
    _io.tm_mday = day;
    if (hour >= 0)
    {
        _io.tm_hour = hour;
        _io.tm_min = minute;
        _io.tm_sec = 0;
    }
    _io.tm_isdst = -1; // as it is on that day
    return true;
}

std::vector<Flake> snow(double _t, int _cols, int _rows)
{
    std::vector<Flake> out;
    if (_cols <= 0 || _rows <= 0)
    {
        return out;
    }
    const double t = std::max(0.0, _t);
    // In a blizzard, three times the flakes, falling faster and carried
    // sideways by the wind (by what it has blown since a flake came round at
    // the top), with a flurry on top.
    const double b = blizzard(t);
    const double blown = blownSoFar(t);
    const int calm = std::clamp(_cols * 2 / 3, 1, 120);
    const int count = calm + static_cast<int>(std::lround(2.0 * calm * b));
    for (int i = 0; i < count; ++i)
    {
        // Each flake's own numbers, from its index: a column, a speed, a
        // phase. Nothing random, so the same time is the same snow.
        const unsigned h = static_cast<unsigned>(i) * 2654435761u + 12345u;
        const int home = static_cast<int>((h >> 8) % static_cast<unsigned>(_cols));
        const double speed = 1.2 + static_cast<double>((h >> 16) % 100) / 60.0; // rows a second
        const double start = static_cast<double>((h >> 4) % static_cast<unsigned>(_rows));
        const double sway = std::sin(t * 0.6 + i) * 1.5;
        const double fallen =
            std::fmod(start + speed * (t + BLIZZARD_FALL * blown), static_cast<double>(_rows));
        const double age = fallen / (speed * (1.0 + BLIZZARD_FALL * b)); // since the top
        const double carried = WIND_COLS_PER_S * (blown - blownSoFar(t - age));
        const double flurry = b * (2.0 * std::sin(t * 3.1 + i * 1.3) + std::sin(t * 7.3 + i * 2.1));
        Flake f;
        f.row = static_cast<int>(fallen);
        if (carried == 0.0 && b == 0.0)
        {
            f.col = std::clamp(home + static_cast<int>(std::lround(sway)), 0, _cols - 1);
        }
        else
        {
            const long x = std::lround(home + sway + carried + flurry);
            f.col = static_cast<int>(((x % _cols) + _cols) % _cols); // round the edge
        }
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
