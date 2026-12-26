#pragma once

/*
 * New Year is Christmas with fireworks. From the 20th a rocket goes up over
 * the Christmas scene now and then, a few more each day; from 27 December,
 * when Danes may set them off, a trickle by day, more in the evenings. On
 * New Year's Eve more and more through the evening until midnight fills the
 * sky, then fewer and fewer through New Year's Day. And at New Year an arrow
 * that moves a list sets off a show of its own.
 *
 * On New Year's Eve and New Year's Day some of them spell HAPPY NEW YEAR: a
 * rocket for each letter, its sparks flying out into the shape of it.
 *
 * Pure functions of the time, so they can be tested and every screen agrees.
 */

#include "fireworks.hpp"

#include <string>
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

// HAPPY NEW YEAR, spelled by rockets: a show of NY_WORDS_S seconds.
constexpr double NY_WORDS_S = 16.0;
constexpr double NY_WORDS_EVERY_S = 60.0; // and with the theme at new-year, all year

// How far into a show it is, _s from New Year's midnight; < 0: none now. Every
// two minutes from four on New Year's Eve and every minute from eleven; at
// midnight one starts on the stroke, and they follow each other until a
// quarter past; every minute until two, then every five through the day.
double wordsT(double _s);

// Whether the screen stays on for it, _s from midnight: from six on New
// Year's Eve until two. It would be dark after sleep-after minutes, and
// nobody would see the New Year in.
bool isNewYearsNight(double _s);

// Where the words may go: on how many lines, and how many columns a pixel of
// the big font takes (a row is one high).
struct WordsLayout
{
    std::vector<std::string> lines;
    int across = 1;

    int cols() const;
    int rows() const; // a blank one between lines
};

// The layouts, the biggest first: the first there is room for is the one.
const std::vector<WordsLayout> &wordsLayouts();

// The show _t seconds in, its words' top left at (_row, _col).
struct WordsShow
{
    // A letter burst open: the sky behind it goes dark, so that it reads.
    struct Dark
    {
        int row = 0;
        int col = 0;
        int rows = 0;
        int cols = 0;
    };
    std::vector<Spark> rockets; // trails, and the ring round each letter as it bursts
    std::vector<Dark> dark;
    std::vector<Spark> letters; // the sparks that spell; the last ones fall
};
WordsShow wordsShow(double _t, const WordsLayout &_layout, int _row, int _col, int _cols,
                    int _rows);

} // namespace gina
