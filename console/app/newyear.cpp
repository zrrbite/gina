#include "newyear.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace gina
{

namespace
{

constexpr double HOUR_S = 3600.0;
constexpr int FIRST_DAYS = 7;           // before New Year, from the 20th, a rocket now and then
constexpr double FIRST_EVERY_S = 120.0; // on the 20th, one about this often
constexpr double LAST_EVERY_S = 15.0;   // and on the 26th
constexpr double TRICKLE_PER_S = 0.2;   // by day, from the 27th
constexpr double EVENINGS_PER_S = 0.5;  // and in the evenings
constexpr double FULL_PER_S = 4.0;      // a sky full, at midnight
constexpr double NEW_YEARS_NIGHT_PER_S = 0.1;  // as New Year's Day ends
constexpr double EVENING_FROM_S = 16 * HOUR_S; // more from four
constexpr double EVENING_S = 2 * HOUR_S;       // to as many as there will be by six
constexpr double ROCKET_SLOT_S = 0.1;          // a rocket may go up in each of these
constexpr int COLOURS[] = {196, 226, 46, 51, 201, 208, 231};

// New Year's Eve from four in the afternoon, and New Year's Day: {seconds
// from midnight, rockets a second}, straight lines between.
constexpr double EVE[][2] = {
    {-8 * HOUR_S, TRICKLE_PER_S},      // 16:00, an evening like the others
    {-0.5 * HOUR_S, NY_EVENING_PER_S}, // 23:30
    {-2 * 60.0, FULL_PER_S},           // 23:58, the sky full
    {15 * 60.0, FULL_PER_S},           // 00:15
    {2 * HOUR_S, NY_EVENING_PER_S},    // 02:00
    {NY_DAY_S, NEW_YEARS_NIGHT_PER_S}, // the end of New Year's Day
};

// A number from _n that looks random and is the same every time.
unsigned scramble(unsigned _n)
{
    unsigned h = _n * 2654435761u + 0x9E3779B9u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return h;
}

double unit(unsigned _h) // [0, 1)
{
    return static_cast<double>(_h >> 8) / static_cast<double>(1u << 24);
}

} // namespace

double fromNewYearS(int _month, int _day, double _dayS)
{
    if (_month == 12)
    {
        return (_day - 32) * NY_DAY_S + _dayS;
    }
    if (_month == 1)
    {
        return (_day - 1) * NY_DAY_S + _dayS;
    }
    return NY_FAR_S;
}

bool isNewYear(double _s)
{
    return _s >= -5 * NY_DAY_S && _s < NY_DAY_S;
}

double rocketsPerS(double _s)
{
    if (_s < -5 * NY_DAY_S && _s >= -(5 + FIRST_DAYS) * NY_DAY_S)
    {
        // 20 to 26 December: Christmas, and a rocket now and then, a few
        // more each day.
        const double day = std::floor(_s / NY_DAY_S) + 5 + FIRST_DAYS; // 0 to 6
        const double f = day / (FIRST_DAYS - 1);
        return 1.0 / (FIRST_EVERY_S * std::pow(LAST_EVERY_S / FIRST_EVERY_S, f));
    }
    if (!isNewYear(_s))
    {
        return 0.0;
    }
    if (_s >= EVE[0][0])
    {
        for (std::size_t i = 1; i < std::size(EVE); ++i)
        {
            if (_s < EVE[i][0])
            {
                const double f = (_s - EVE[i - 1][0]) / (EVE[i][0] - EVE[i - 1][0]);
                return EVE[i - 1][1] + (EVE[i][1] - EVE[i - 1][1]) * f;
            }
        }
        return EVE[std::size(EVE) - 1][1];
    }
    // 27 to 31 December: a trickle by day, and from four more, as many as
    // there will be by six.
    const double day = _s - std::floor(_s / NY_DAY_S) * NY_DAY_S; // the time of day
    const double evening = std::clamp((day - EVENING_FROM_S) / EVENING_S, 0.0, 1.0);
    return TRICKLE_PER_S + (EVENINGS_PER_S - TRICKLE_PER_S) * evening;
}

std::vector<Spark> rockets(double _t, double _perS, int _cols, int _rows)
{
    std::vector<Spark> out;
    if (_cols <= 0 || _rows <= 0 || _perS <= 0.0)
    {
        return out;
    }
    // A slot of time each, so one goes on bursting whenever it is drawn.
    const double seen = ROCKET_TRAIL_S + ROCKET_BURST_S;
    const auto first = static_cast<long long>(std::floor((_t - seen) / ROCKET_SLOT_S));
    const auto last = static_cast<long long>(std::floor(_t / ROCKET_SLOT_S));
    for (long long k = first; k <= last; ++k)
    {
        const double launched = k * ROCKET_SLOT_S;
        const unsigned h = scramble(static_cast<unsigned>(k) * 2u + 1u);
        if (unit(h) >= _perS * ROCKET_SLOT_S)
        {
            continue;
        }
        const unsigned g = scramble(h);
        const double x = _cols * (0.05 + 0.9 * unit(g));
        const double y = _rows * (0.1 + 0.45 * unit(scramble(g)));
        const int colour = COLOURS[scramble(g + 1u) % std::size(COLOURS)];
        const double age = _t - launched - ROCKET_TRAIL_S;
        if (age < 0.0 && _t >= launched)
        {
            addTrail(out, _cols, _rows, x, y, -age);
        }
        else if (age >= 0.0 && age < ROCKET_BURST_S)
        {
            addBurst(out, _cols, _rows, x, y, age, colour);
        }
    }
    return out;
}

std::vector<Spark> pickShow(double _agoS, int _picks, int _cols, int _rows)
{
    std::vector<Spark> out;
    if (_agoS < 0.0 || _agoS >= NY_PICK_SHOW_S || _cols <= 0 || _rows <= 0)
    {
        return out;
    }
    constexpr double APART_S = 0.25;
    // Left of the list, right of it, over it.
    constexpr double WHERE[][2] = {{0.15, 0.35}, {0.85, 0.35}, {0.5, 0.12}};
    for (int i = 0; i < 3; ++i)
    {
        const unsigned h = scramble(static_cast<unsigned>(_picks) * 3u + static_cast<unsigned>(i));
        const double x = _cols * (WHERE[i][0] + 0.1 * (unit(h) - 0.5));
        const double y = _rows * (WHERE[i][1] + 0.1 * unit(scramble(h)));
        const int colour = COLOURS[scramble(h + 7u) % std::size(COLOURS)];
        const double age = _agoS - i * APART_S - ROCKET_TRAIL_S;
        if (age < 0.0 && age >= -ROCKET_TRAIL_S)
        {
            addTrail(out, _cols, _rows, x, y, -age);
        }
        else if (age >= 0.0 && age < ROCKET_BURST_S)
        {
            addBurst(out, _cols, _rows, x, y, age, colour);
        }
    }
    return out;
}

} // namespace gina
