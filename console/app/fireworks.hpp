#pragma once

/*
 * Fireworks, for pouring all the water in on time. Bursts of ASCII sparks
 * (the Pi's console font has little else) over the whole screen for
 * FIREWORKS_S seconds. A pure function of time and a seed, so the show can
 * be tested and replays identically.
 */

#include <vector>

namespace gina
{

constexpr double FIREWORKS_S = 5.0;

struct Spark
{
    int col = 0;
    int row = 0;
    char glyph = '*';
    int colour = 0; // ANSI-256
};

// The sparks _t seconds into the show on a _cols x _rows screen: none before
// it starts or after FIREWORKS_S, and never outside the screen.
std::vector<Spark> fireworks(int _cols, int _rows, double _t, unsigned _seed);

} // namespace gina
