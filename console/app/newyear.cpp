#include "newyear.hpp"

#include <algorithm>
#include <cmath>

namespace gina
{

namespace
{

constexpr double STRIKE_S = NY_STROKES * NY_STROKE_EVERY_S; // the bell, to its last stroke's end
constexpr double RINGS_S = 0.7;                             // a stroke ringing out
constexpr double TURN_BACK_FROM_S = 40.0;                   // the hands, back to twelve minutes to
constexpr double TURN_BACK_TO_S = 43.0;
constexpr double MINUTES_TO = 12.0;
constexpr double GREETING_TO_S = 34.0;
constexpr double FULL_SKY_TO_S = GREETING_TO_S; // rockets everywhere till then
constexpr double THINNING_TO_S = 46.0;          // and fewer and fewer till then
constexpr double NEARING_S = 30.0;              // more and more, this long before the strike
constexpr double POST_EVERY_S = 10.0;           // a sentry's turn out and back
constexpr double POST_REACH = 6.0;              // columns from his post at the far end of it
constexpr double ROCKET_SLOT_S = 0.1;           // a rocket may go up in each of these
constexpr int COLOURS[] = {196, 226, 46, 51, 201, 208, 231};
constexpr Guardsman::Kind COLUMN[] = {Guardsman::Drum,  Guardsman::Drum,  Guardsman::Flag,
                                      Guardsman::Rifle, Guardsman::Rifle, Guardsman::Rifle,
                                      Guardsman::Rifle};
constexpr int MARCHERS = static_cast<int>(std::size(COLUMN));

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

// Marching in step: the feet change twice a second.
bool stepAt(double _s)
{
    return std::fmod(std::max(0.0, _s) * 2.0, 2.0) < 1.0;
}

// Where a sentry is on his post, _p into his turn: standing, out away from
// the other, a turn, back, standing. _out: the way out, -1 or 1.
Guardsman onPost(double _p, int _post, int _out)
{
    Guardsman g;
    g.col = _post;
    g.step = stepAt(_p);
    if (_p >= 2.0 && _p < 4.5)
    {
        g.col = _post + _out * POST_REACH * (_p - 2.0) / 2.5;
        g.facing = _out;
    }
    else if (_p >= 4.5 && _p < 5.0)
    {
        g.col = _post + _out * POST_REACH;
        g.facing = -_out; // turning back
        g.step = false;
    }
    else if (_p >= 5.0 && _p < 7.5)
    {
        g.col = _post + _out * POST_REACH * (1.0 - (_p - 5.0) / 2.5);
        g.facing = -_out;
    }
    return g;
}

// One on his way from _from to _to, _f of the way there.
Guardsman walking(double _from, double _to, double _f, double _s)
{
    Guardsman g;
    g.col = _from + (_to - _from) * _f;
    g.facing = _to >= _from ? 1 : -1;
    g.step = stepAt(_s);
    return g;
}

} // namespace

double storyTime(double _dayS)
{
    const double s = std::fmod(_dayS, NY_STORY_S);
    return s < 0.0 ? s + NY_STORY_S : s;
}

double clockMinutes(double _s)
{
    double m = 0.0;
    if (_s < TURN_BACK_FROM_S)
    {
        m = _s / 60.0; // just past twelve, and going on as clocks do
    }
    else if (_s < TURN_BACK_TO_S)
    {
        const double was = TURN_BACK_FROM_S / 60.0;
        m = was +
            (-MINUTES_TO - was) * (_s - TURN_BACK_FROM_S) / (TURN_BACK_TO_S - TURN_BACK_FROM_S);
    }
    else
    {
        m = -MINUTES_TO + MINUTES_TO * (_s - TURN_BACK_TO_S) / (NY_STORY_S - TURN_BACK_TO_S);
    }
    return m < 0.0 ? m + 720.0 : m;
}

Bell bell(double _s)
{
    if (_s < 0.0 || _s >= STRIKE_S)
    {
        return {};
    }
    const int k = static_cast<int>(_s / NY_STROKE_EVERY_S);
    return {k + 1, _s - k * NY_STROKE_EVERY_S < RINGS_S};
}

bool greeting(double _s)
{
    return _s >= STRIKE_S - NY_STROKE_EVERY_S + 0.5 && _s < GREETING_TO_S;
}

std::vector<Guardsman> kingsGuard(double _s, int _cols, int _postA, int _postB, int _halt)
{
    // The column, head first: where each is when it stands halted.
    const double haltHead = _halt + (MARCHERS - 1) / 2.0 * NY_STRIDE;
    std::vector<Guardsman> column;
    for (int i = 0; i < MARCHERS; ++i)
    {
        Guardsman g;
        g.kind = COLUMN[i];
        g.col = haltHead - i * NY_STRIDE;
        column.push_back(g);
    }
    const int lastA = MARCHERS - 1; // relieves the sentry at _postA
    const int lastB = MARCHERS - 2; // and at _postB
    const double inFrom = NY_STORY_S - NY_HALTED_S - NY_MARCH_S;
    const double inTo = NY_STORY_S - NY_HALTED_S;
    const double outTo = NY_MARCH_OFF_S + NY_MARCH_S;

    std::vector<Guardsman> out;
    Guardsman a;
    a.col = _postA;
    Guardsman b;
    b.col = _postB;
    bool marching = false;
    if (_s >= NY_POST_FROM_S)
    {
        const double p = std::fmod(_s - NY_POST_FROM_S, POST_EVERY_S);
        a = onPost(p, _postA, -1);
        b = onPost(p, _postB, 1);
    }
    if (_s >= inFrom && _s < inTo)
    {
        // Marching in, from just off the left.
        const double head = -NY_STRIDE + (haltHead + NY_STRIDE) * (_s - inFrom) / NY_MARCH_S;
        for (Guardsman &g : column)
        {
            g.col += head - haltHead;
            g.facing = 1;
            g.step = stepAt(_s);
        }
        marching = true;
    }
    else if (_s >= NY_MARCH_OFF_S && _s < outTo)
    {
        // Marching off, until the last is just off the right.
        const double tail = haltHead - (MARCHERS - 1) * NY_STRIDE;
        const double head =
            haltHead + (_cols + NY_STRIDE - tail) * (_s - NY_MARCH_OFF_S) / NY_MARCH_S;
        for (Guardsman &g : column)
        {
            g.col += head - haltHead;
            g.facing = 1;
            g.step = stepAt(_s);
        }
        marching = true;
    }
    else if (_s >= inTo || _s < NY_MARCH_OFF_S)
    {
        marching = true; // halted, facing out
        if (_s >= NY_RELIEF_FROM_S && _s < NY_RELIEF_TO_S)
        {
            // The vagtskifte: the last two to the posts, the sentries to
            // their places.
            const double f = (_s - NY_RELIEF_FROM_S) / (NY_RELIEF_TO_S - NY_RELIEF_FROM_S);
            const Guardsman toA = walking(column[lastA].col, _postA, f, _s);
            const Guardsman toB = walking(column[lastB].col, _postB, f, _s);
            a = walking(_postA, column[lastA].col, f, _s);
            b = walking(_postB, column[lastB].col, f, _s);
            column[lastA] = toA;
            column[lastB] = toB;
        }
    }
    out.push_back(a);
    out.push_back(b);
    if (marching)
    {
        out.insert(out.end(), column.begin(), column.end());
    }
    // Only those on the screen, or just off it.
    out.erase(std::remove_if(out.begin(), out.end(), [&](const Guardsman &_g)
                             { return _g.col < -NY_STRIDE || _g.col > _cols + NY_STRIDE; }),
              out.end());
    return out;
}

double rocketsPerS(double _s)
{
    constexpr double NOW_AND_THEN = 0.2;
    constexpr double STRIKING = 1.0;
    constexpr double FULL = 4.0;
    if (_s < STRIKE_S)
    {
        return STRIKING;
    }
    if (_s < FULL_SKY_TO_S)
    {
        return FULL;
    }
    if (_s < THINNING_TO_S)
    {
        const double f = (_s - FULL_SKY_TO_S) / (THINNING_TO_S - FULL_SKY_TO_S);
        return FULL + (NOW_AND_THEN - FULL) * f;
    }
    if (_s < NY_STORY_S - NEARING_S)
    {
        return NOW_AND_THEN;
    }
    const double f = (_s - (NY_STORY_S - NEARING_S)) / NEARING_S;
    return NOW_AND_THEN + (STRIKING - NOW_AND_THEN) * f;
}

std::vector<Spark> rockets(double _dayS, int _cols, int _rows)
{
    std::vector<Spark> out;
    if (_cols <= 0 || _rows <= 0)
    {
        return out;
    }
    // Each slot of time, by the clock and not the story, so one goes on
    // bursting from one story into the next.
    const double seen = ROCKET_TRAIL_S + ROCKET_BURST_S;
    const auto first = static_cast<long long>(std::floor((_dayS - seen) / ROCKET_SLOT_S));
    const auto last = static_cast<long long>(std::floor(_dayS / ROCKET_SLOT_S));
    for (long long k = first; k <= last; ++k)
    {
        const double launched = k * ROCKET_SLOT_S;
        const unsigned h = scramble(static_cast<unsigned>(k) * 2u + 1u);
        if (unit(h) >= rocketsPerS(storyTime(launched)) * ROCKET_SLOT_S)
        {
            continue;
        }
        const unsigned g = scramble(h);
        const double x = _cols * (0.05 + 0.9 * unit(g));
        const double y = _rows * (0.1 + 0.45 * unit(scramble(g)));
        const int colour = COLOURS[scramble(g + 1u) % std::size(COLOURS)];
        const double age = _dayS - launched - ROCKET_TRAIL_S;
        if (age < 0.0 && _dayS >= launched)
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
