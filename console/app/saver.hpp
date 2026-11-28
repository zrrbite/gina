#pragma once

/*
 * The screensaver's movement: a box drifting around the screen and bouncing
 * off the edges, like the old DVD logo. A pure function of time, so it can be
 * tested and needs no state.
 */

namespace gina
{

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
