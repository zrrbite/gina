#pragma once

/*
 * The screensaver's movement: a box drifting around the screen and bouncing
 * off the edges, like the old DVD logo. A pure function of time, so it can be
 * tested and needs no state.
 */

#include <vector>

namespace gina
{

// The screensaver dresses for the season. Christmas: from the last week of
// November (Advent) to Boxing Day.
enum class Season
{
    None,
    Christmas
};

// _month 1-12, _day 1-31.
Season seasonFor(int _month, int _day);

// Snow: where the flakes are _t seconds in, on a _cols x _rows screen. A pure
// function of time: each flake falls at its own speed, sways a little, and
// comes round again at the top.
struct Flake
{
    int col = 0;
    int row = 0;
    char glyph = '*';
};
std::vector<Flake> snow(double _t, int _cols, int _rows);

struct Bounce
{
    int col = 0;
    int row = 0;
    int bounces = 0; // edges hit so far: the colour changes on each
};

// Where a _boxW x _boxH box sits _t seconds in, inside _cols x _rows,
// starting at the top left.
Bounce bounce(double _t, int _cols, int _rows, int _boxW, int _boxH);

} // namespace gina
