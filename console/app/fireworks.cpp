#include "fireworks.hpp"

#include <cmath>

namespace gina
{

namespace
{

constexpr int BURSTS = 6;
constexpr int SMALL_BURSTS = 2;         // the short show
constexpr double LAUNCH_EVERY_S = 0.55; // a new burst this often
constexpr double TRAIL_S = 0.35;        // the rocket going up
constexpr double BURST_S = 1.6;         // the sparks, from bang to gone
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

} // namespace

std::vector<Spark> fireworks(int _cols, int _rows, double _t, unsigned _seed, bool _small)
{
    std::vector<Spark> out;
    if (_t < 0.0 || _t >= (_small ? SMALL_FIREWORKS_S : FIREWORKS_S) || _cols <= 0 || _rows <= 0)
    {
        return out;
    }
    auto put = [&](double _x, double _y, char _g, int _colour)
    {
        const int c = static_cast<int>(std::lround(_x));
        const int r = static_cast<int>(std::lround(_y));
        if (c >= 0 && c < _cols && r >= 0 && r < _rows)
        {
            out.push_back({c, r, _g, _colour});
        }
    };

    Lcg rng{_seed * 2654435761u + 1u};
    for (int b = 0; b < (_small ? SMALL_BURSTS : BURSTS); ++b)
    {
        // Every burst draws its numbers whether or not it is showing, so the
        // others stay put.
        const double cx = _cols * (0.12 + 0.76 * rng.next());
        const double cy = _rows * (0.15 + 0.40 * rng.next());
        const int colour = COLOURS[static_cast<int>(rng.next() * 6) % 6];
        const double bang = TRAIL_S + b * LAUNCH_EVERY_S;
        const double age = _t - bang;

        if (age < 0.0 && age >= -TRAIL_S)
        {
            // The rocket: a trail rising from the bottom to the burst point.
            const double y = cy + (_rows - cy) * (-age / TRAIL_S);
            put(cx, y, '|', 250);
            put(cx, y + 1, '.', 244);
            continue;
        }
        if (age < 0.0 || age >= BURST_S)
        {
            continue;
        }
        const double radius = 1.0 + age * 11.0;
        const double fall = 3.0 * age * age; // gravity
        const char glyph = age < 0.5 ? '*' : age < 1.0 ? '+' : '.';
        for (int k = 0; k < SPARKS; ++k)
        {
            const double a = 2.0 * PI * k / SPARKS;
            // Cells are about twice as tall as wide: halve the vertical reach.
            put(cx + radius * std::cos(a), cy + 0.5 * radius * std::sin(a) + fall, glyph, colour);
        }
        if (age < 0.25)
        {
            put(cx, cy, '@', 231); // the flash
        }
    }
    return out;
}

} // namespace gina
