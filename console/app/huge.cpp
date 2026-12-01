#include "huge.hpp"

#include <algorithm>
#include <cstring>

namespace gina
{

namespace
{

// 5x7 glyphs, '#' inked. '.', ':' and the gap are two pixels wide.
struct Glyph
{
    char c;
    const char *rows[HUGE_PIXEL_ROWS];
};

// clang-format off
const Glyph GLYPHS[] = {
    {'0', {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {'1', {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."}},
    {'2', {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"}},
    {'3', {"####.", "....#", "....#", ".###.", "....#", "....#", "####."}},
    {'4', {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."}},
    {'5', {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."}},
    {'6', {"..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###."}},
    {'7', {"#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."}},
    {'8', {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."}},
    {'9', {".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.."}},
    {'-', {".....", ".....", ".....", "#####", ".....", ".....", "....."}},
    {'+', {".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."}},
    {'.', {"..", "..", "..", "..", "..", "##", "##"}},
    {':', {"..", "##", "##", "..", "##", "##", ".."}},
    {'%', {"##..#", "##..#", "...#.", "..#..", ".#...", "#..##", "#..##"}},
    // Capitals, for names in the rolling lists, and the g after a size.
    {'A', {".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {'B', {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."}},
    {'C', {".####", "#....", "#....", "#....", "#....", "#....", ".####"}},
    {'D', {"####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."}},
    {'E', {"#####", "#....", "#....", "####.", "#....", "#....", "#####"}},
    {'F', {"#####", "#....", "#....", "####.", "#....", "#....", "#...."}},
    {'G', {".####", "#....", "#....", "#.###", "#...#", "#...#", ".####"}},
    {'H', {"#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {'I', {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "#####"}},
    {'J', {"..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."}},
    {'K', {"#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"}},
    {'L', {"#....", "#....", "#....", "#....", "#....", "#....", "#####"}},
    {'M', {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"}},
    {'N', {"#...#", "##..#", "#.#.#", "#.#.#", "#..##", "#...#", "#...#"}},
    {'O', {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {'P', {"####.", "#...#", "#...#", "####.", "#....", "#....", "#...."}},
    {'Q', {".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"}},
    {'R', {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"}},
    {'S', {".####", "#....", "#....", ".###.", "....#", "....#", "####."}},
    {'T', {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."}},
    {'U', {"#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {'V', {"#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."}},
    {'W', {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"}},
    {'X', {"#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"}},
    {'Y', {"#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."}},
    {'Z', {"#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"}},
    {'g', {".....", ".....", ".####", "#...#", ".####", "....#", ".###."}},
};
// clang-format on

const char *const GAP[HUGE_PIXEL_ROWS] = {"..", "..", "..", "..", "..", "..", ".."};

const char *const *glyphFor(char _c)
{
    for (const Glyph &g : GLYPHS)
    {
        if (g.c == _c)
        {
            return g.rows;
        }
    }
    return GAP;
}

// Pixel columns of a glyph, without its spacing.
int glyphPixels(char _c)
{
    return static_cast<int>(std::strlen(glyphFor(_c)[0]));
}

} // namespace

int hugeWidth(const std::string &_s, int _scale)
{
    int px = 0;
    for (const char c : _s)
    {
        px += glyphPixels(c) + 1;
    }
    return px * _scale;
}

int hugeRows(int _scale)
{
    return (HUGE_PIXEL_ROWS * _scale + 1) / 2;
}

std::vector<std::string> hugeNumber(const std::string &_s, int _scale)
{
    const int s = std::max(1, _scale);
    // The scaled bitmap, one bool per pixel, row by row.
    const int heightPx = HUGE_PIXEL_ROWS * s;
    std::vector<std::vector<bool>> px(static_cast<std::size_t>(heightPx));
    for (int y = 0; y < heightPx; ++y)
    {
        auto &row = px[static_cast<std::size_t>(y)];
        for (const char c : _s)
        {
            const char *line = glyphFor(c)[y / s];
            for (const char *p = line; *p != '\0'; ++p)
            {
                row.insert(row.end(), static_cast<std::size_t>(s), *p == '#');
            }
            row.insert(row.end(), static_cast<std::size_t>(s), false); // spacing
        }
    }
    // Two pixel rows per cell: full, upper half, lower half or blank.
    std::vector<std::string> out;
    for (int y = 0; y < heightPx; y += 2)
    {
        const auto &top = px[static_cast<std::size_t>(y)];
        const bool hasBottom = y + 1 < heightPx;
        std::string line;
        for (std::size_t x = 0; x < top.size(); ++x)
        {
            const bool t = top[x];
            const bool b = hasBottom && px[static_cast<std::size_t>(y) + 1][x];
            line += t && b ? "\xE2\x96\x88" // █
                    : t    ? "\xE2\x96\x80" // ▀
                    : b    ? "\xE2\x96\x84" // ▄
                           : " ";
        }
        out.push_back(line);
    }
    return out;
}

int hugeScaleFor(const std::string &_widest, int _cols, int _rows)
{
    int best = 0;
    for (int s = 1; s <= 20; ++s)
    {
        if (hugeWidth(_widest, s) <= _cols && hugeRows(s) <= _rows)
        {
            best = s;
        }
    }
    return best;
}

} // namespace gina
