#include "fireworks.hpp"

#include <cmath>

namespace gina
{

namespace
{

constexpr int BURSTS = 6;
constexpr int SMALL_BURSTS = 2;         // the short show
constexpr double LAUNCH_EVERY_S = 0.55; // a new burst this often
constexpr int SPARKS = 16;
constexpr double PI = 3.14159265358979323846;

// Red, yellow, green, cyan, magenta, orange: a 16-colour console maps each
// to something bright.
constexpr int COLOURS[] = {196, 226, 46, 51, 201, 208};

// A small deterministic generator, so a seed is a show.
struct Lcg
{
    unsigned state;
    double next() // [0, 1)
    {
        state = state * 1664525u + 1013904223u;
        return static_cast<double>(state >> 8) / static_cast<double>(1u << 24);
    }
};

// A spark at (_x, _y), when that is on the screen.
void put(std::vector<Spark> &_out, int _cols, int _rows, double _x, double _y, char _g, int _colour)
{
    const int c = static_cast<int>(std::lround(_x));
    const int r = static_cast<int>(std::lround(_y));
    if (c >= 0 && c < _cols && r >= 0 && r < _rows)
    {
        _out.push_back({c, r, _g, _colour});
    }
}

} // namespace

void addTrail(std::vector<Spark> &_out, int _cols, int _rows, double _x, double _y, double _beforeS)
{
    const double y = _y + (_rows - _y) * (_beforeS / ROCKET_TRAIL_S);
    put(_out, _cols, _rows, _x, y, '|', 250);
    put(_out, _cols, _rows, _x, y + 1, '.', 244);
}

void addBurst(std::vector<Spark> &_out, int _cols, int _rows, double _x, double _y, double _age,
              int _colour)
{
    const double radius = 1.0 + _age * 11.0;
    const double fall = 3.0 * _age * _age; // gravity
    const char glyph = _age < 0.5 ? '*' : _age < 1.0 ? '+' : '.';
    for (int k = 0; k < SPARKS; ++k)
    {
        const double a = 2.0 * PI * k / SPARKS;
        // Cells are about twice as tall as wide: halve the vertical reach.
        put(_out, _cols, _rows, _x + radius * std::cos(a), _y + 0.5 * radius * std::sin(a) + fall,
            glyph, _colour);
    }
    if (_age < 0.25)
    {
        put(_out, _cols, _rows, _x, _y, '@', 231); // the flash
    }
}

std::vector<Spark> fireworks(int _cols, int _rows, double _t, unsigned _seed, bool _small)
{
    std::vector<Spark> out;
    if (_t < 0.0 || _t >= (_small ? SMALL_FIREWORKS_S : FIREWORKS_S) || _cols <= 0 || _rows <= 0)
    {
        return out;
    }
    Lcg rng{_seed * 2654435761u + 1u};
    for (int b = 0; b < (_small ? SMALL_BURSTS : BURSTS); ++b)
    {
        // Every burst draws its numbers whether or not it is showing, so the
        // others stay put.
        const double cx = _cols * (0.12 + 0.76 * rng.next());
        const double cy = _rows * (0.15 + 0.40 * rng.next());
        const int colour = COLOURS[static_cast<int>(rng.next() * 6) % 6];
        const double bang = ROCKET_TRAIL_S + b * LAUNCH_EVERY_S;
        const double age = _t - bang;
        if (age < 0.0 && age >= -ROCKET_TRAIL_S)
        {
            addTrail(out, _cols, _rows, cx, cy, -age); // the rocket going up
        }
        else if (age >= 0.0 && age < ROCKET_BURST_S)
        {
            addBurst(out, _cols, _rows, cx, cy, age, colour);
        }
    }
    return out;
}

} // namespace gina
