#pragma once

/*
 * The screensaver's movement: a box drifting around the screen and bouncing
 * off the edges, like the old DVD logo. A pure function of time, so it can be
 * tested and needs no state.
 */

#include <ctime>
#include <string>
#include <vector>

namespace gina
{

// Every screen dresses for the season. Christmas: from the last week of
// November (Advent) to New Year's Day; from 27 December it is New Year too,
// and Christmas has fireworks (newyear.hpp).
enum class Season
{
    None,
    Christmas
};

// _month 1-12, _day 1-31.
Season seasonFor(int _month, int _day);

// A day to pretend it is, to see a season before it comes (--date):
// "YYYY-MM-DD", and maybe a time, "THH:MM" or " HH:MM". Into _io, a local
// time: the date, and the time if there is one, the seconds 0; without
// one the time of day stays. False, and _io as it was, if it isn't one.
bool parseDate(const std::string &_text, std::tm &_io);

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

// How hard a blizzard blows _t seconds in: 0, calm, most of the time; 1 at
// its height. There is one in every three minutes; snow() blows about in it.
double blizzard(double _t);

// The reindeer: each walks left to right across a _cols-wide screen, stops
// now and then to graze, walks on, and comes round again at the left. col is
// the left edge of its DEER_W-wide picture and may be off either side.
constexpr int DEER_W = 20;
struct Deer
{
    int col = 0;
    bool grazing = false;
    bool step = false; // which legs are forward, while walking
};
std::vector<Deer> herd(double _t, int _cols);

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
