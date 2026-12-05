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
constexpr double SMALL_FIREWORKS_S = 2.6; // the short show: on target, not on time

struct Spark
{
    int col = 0;
    int row = 0;
    char glyph = '*';
    int colour = 0; // ANSI-256
};

// The sparks _t seconds into the show on a _cols x _rows screen: none before
// it starts or after FIREWORKS_S, and never outside the screen.
// _small: the short show, two bursts, over by SMALL_FIREWORKS_S.
std::vector<Spark> fireworks(int _cols, int _rows, double _t, unsigned _seed, bool _small = false);

// One rocket, for any show, into _out, kept to a _cols x _rows screen. Its
// trail rises from the bottom row to (_x, _y) for ROCKET_TRAIL_S, ending
// _beforeS before the bang; then it bursts there, _age seconds after the
// bang, for ROCKET_BURST_S: a ring of sparks in _colour, opening and
// falling, with a flash at the start.
constexpr double ROCKET_TRAIL_S = 0.35;
constexpr double ROCKET_BURST_S = 1.6;
void addTrail(std::vector<Spark> &_out, int _cols, int _rows, double _x, double _y,
              double _beforeS);
void addBurst(std::vector<Spark> &_out, int _cols, int _rows, double _x, double _y, double _age,
              int _colour);

} // namespace gina
