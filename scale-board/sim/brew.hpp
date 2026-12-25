#pragma once

/*
 * A 250 g pour-over as it lands on the platform: the dripper and jug are on
 * from the start, the coffee goes in at 14 s, the first water at 22 s, the
 * last at 1:50 after that.
 */

#include <algorithm>
#include <iterator>
#include <utility>

namespace sim
{

constexpr double JUG_G = 620.0;
constexpr double COFFEE_G = 15.5;
constexpr double FIRST_WATER_S = 22.0;
constexpr double LAST_WATER_S = 132.0;
constexpr double WATER_G = 250.0;

inline double brewG(double _t)
{
    static const std::pair<double, double> LINE[] = {{0, 0},
                                                     {14, 0},
                                                     {16, COFFEE_G},
                                                     {22, COFFEE_G},
                                                     {30, COFFEE_G + 50},
                                                     {62, COFFEE_G + 50},
                                                     {80, COFFEE_G + 130},
                                                     {92, COFFEE_G + 130},
                                                     {108, COFFEE_G + 200},
                                                     {120, COFFEE_G + 200},
                                                     {LAST_WATER_S, COFFEE_G + WATER_G}};
    for (std::size_t i = 1; i < std::size(LINE); ++i)
    {
        if (_t <= LINE[i].first)
        {
            const auto [t0, g0] = LINE[i - 1];
            const auto [t1, g1] = LINE[i];
            return JUG_G + g0 + (g1 - g0) * std::max(0.0, _t - t0) / (t1 - t0);
        }
    }
    return JUG_G + COFFEE_G + WATER_G;
}

inline bool pouring(double _t)
{
    return _t > FIRST_WATER_S && brewG(_t + 0.01) > brewG(_t);
}

// How hard falling water shakes the platform, rms (guess).
constexpr double SPLASH_G = 1.0;

} // namespace sim
