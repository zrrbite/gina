#pragma once

/*
 * New Year is Christmas with fireworks. From the 20th a rocket goes up over
 * the Christmas scene now and then, a few more each day; from 27 December,
 * when Danes may set them off, a trickle by day, more in the evenings. On
 * New Year's Eve more and more through the evening until midnight fills the
 * sky, then fewer and fewer through New Year's Day. And at New Year an arrow
 * that moves a list sets off a show of its own.
 *
 * Pure functions of the time, so they can be tested and every screen agrees.
 */

#include "fireworks.hpp"

#include <vector>

namespace gina
{

constexpr double NY_DAY_S = 86400.0;
constexpr double NY_FAR_S = 1e9;         // from New Year, in any month but December and January
constexpr double NY_EVENING_PER_S = 1.0; // rockets a second on New Year's Eve, late in the evening

// The time as seconds from New Year's midnight, at _dayS seconds into _day
// of _month (1-12): negative through December, counting up to it; from 0 on
// New Year's Day on through January; NY_FAR_S in any other month.
double fromNewYearS(int _month, int _day, double _dayS);

// Whether it is New Year, _s from its midnight: 27 December to New Year's Day.
bool isNewYear(double _s);

// How many rockets go up a second, _s from New Year's midnight.
double rocketsPerS(double _s);

// The rockets _t seconds in (any clock that runs on), _perS of them going up
// a second, in a _cols x _rows sky: trails rising from its bottom row, and
// bursts, never outside it. The same _t is the same sky.
std::vector<Spark> rockets(double _t, double _perS, int _cols, int _rows);

// The show an arrow sets off when it moves a list, _agoS after it, in a
// _cols x _rows sky: three rockets, beside the list on either side and over
// it, a moment apart, a little different for each move (_picks). Over in
// NY_PICK_SHOW_S.
constexpr double NY_PICK_SHOW_S = 2.5;
std::vector<Spark> pickShow(double _agoS, int _picks, int _cols, int _rows);

} // namespace gina
