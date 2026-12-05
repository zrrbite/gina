#pragma once

/*
 * New Year's Eve in Copenhagen, over and over, NY_STORY_S at a time. The
 * King's Guard's sentries walk their posts by their sentry boxes at
 * Amalienborg, and now and then a rocket goes up, more and more as midnight
 * nears. The new guard marches in from the left, the band first, and halts
 * as the City Hall clock strikes twelve. Two of it relieve the sentries (the
 * vagtskifte), the sky fills with rockets, Godt nytår, and the old guard
 * marches off to the right. Then the clock goes back to twelve minutes to,
 * to do it all again.
 *
 * A pure function of the time of day, so every screen agrees and it can be
 * tested. The strike falls on every multiple of NY_STORY_S from midnight, so
 * on New Year's Eve one of them is midnight itself.
 */

#include "fireworks.hpp"

#include <vector>

namespace gina
{

constexpr double NY_STORY_S = 120.0; // from one strike to the next; a day is a whole number of them
constexpr int NY_STROKES = 12;       // the bell's, at the strike
constexpr double NY_STROKE_EVERY_S = 1.5; // between them
constexpr double NY_MARCH_S = 24.0;       // the guard's march, in or out
constexpr double NY_HALTED_S = 2.0;       // it halts this long before the strike
constexpr double NY_RELIEF_FROM_S = 4.0;  // the sentries are relieved from this far into the story
constexpr double NY_RELIEF_TO_S = 10.0;   // to this
constexpr double NY_MARCH_OFF_S = 18.0;   // and the old guard marches off at this
constexpr double NY_POST_FROM_S = 20.0;   // from when the sentries walk their posts again
constexpr int NY_STRIDE = 5;              // columns from one marcher's middle to the next's

// Seconds since the last strike began, from the time of day in seconds.
double storyTime(double _dayS);

// The time the clock tower's hands show, _s into the story, in minutes on a
// 12-hour dial, [0, 720): just past twelve after the strike, a quick turn
// back to twelve minutes to once the rockets thin out, then creeping up to
// twelve again.
double clockMinutes(double _s);

// The bell, _s into the story: the stroke it is on (1 to 12) while it
// strikes, 0 when it is quiet, and whether that stroke is ringing out.
struct Bell
{
    int stroke = 0;
    bool ringing = false;
};
Bell bell(double _s);

// "Godt nytår!": from just after the twelfth stroke, while the sky is full.
bool greeting(double _s);

// One of the King's Guard on the square: a guardsman with his rifle, a
// drummer, or the one with the flag. col is his middle.
struct Guardsman
{
    enum Kind
    {
        Rifle,
        Drum,
        Flag
    };
    Kind kind = Rifle;
    double col = 0.0;
    int facing = 0;    // -1 left, 0 out of the screen, 1 right
    bool step = false; // which foot is forward, while he walks
};

// The guard _s into the story on a _cols wide screen: the two sentries,
// standing at columns _postA and _postB and walking their posts away from
// each other; and, from NY_MARCH_S before the strike, the new guard, two
// drummers, the flag and four guardsmen, marching in from the left to halt
// with its middle at _halt. Its last two relieve the sentries, who march
// off to the right with it.
std::vector<Guardsman> kingsGuard(double _s, int _cols, int _postA, int _postB, int _halt);

// How many rockets go up a second, _s into the story: now and then, more as
// midnight nears, a sky full of them after the twelfth stroke.
double rocketsPerS(double _s);

// The rockets at _dayS, in a _cols x _rows sky: trails rising from its
// bottom row and bursts, never outside it.
std::vector<Spark> rockets(double _dayS, int _cols, int _rows);

// The show an arrow sets off when it moves a list, _agoS after it, in a
// _cols x _rows sky: three rockets, beside the list on either side and over
// it, a moment apart, a little different for each move (_picks). Over in
// NY_PICK_SHOW_S.
constexpr double NY_PICK_SHOW_S = 2.5;
std::vector<Spark> pickShow(double _agoS, int _picks, int _cols, int _rows);

} // namespace gina
