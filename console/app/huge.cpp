#include "huge.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace gina
{

namespace
{

// 5x7 glyphs, '#' inked. '.', ':' and the gap are two pixels wide, the
// cross three.
struct Glyph
{
    const char *c; // the letter, in UTF-8
    const char *rows[HUGE_PIXEL_ROWS];
};

// clang-format off
const Glyph GLYPHS[] = {
    {"0", {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {"1", {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."}},
    {"2", {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"}},
    {"3", {"####.", "....#", "....#", ".###.", "....#", "....#", "####."}},
    {"4", {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."}},
    {"5", {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."}},
    {"6", {"..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###."}},
    {"7", {"#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."}},
    {"8", {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."}},
    {"9", {".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.."}},
    {"-", {".....", ".....", ".....", "#####", ".....", ".....", "....."}},
    {"+", {".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."}},
    {".", {"..", "..", "..", "..", "..", "##", "##"}},
    {":", {"..", "##", "##", "..", "##", "##", ".."}},
    {"%", {"##..#", "##..#", "...#.", "..#..", ".#...", "#..##", "#..##"}},
    // Capitals, for names in the rolling lists, and the g after a size.
    {"A", {".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {"B", {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."}},
    {"C", {".####", "#....", "#....", "#....", "#....", "#....", ".####"}},
    {"D", {"####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."}},
    {"E", {"#####", "#....", "#....", "####.", "#....", "#....", "#####"}},
    {"F", {"#####", "#....", "#....", "####.", "#....", "#....", "#...."}},
    {"G", {".####", "#....", "#....", "#.###", "#...#", "#...#", ".####"}},
    {"H", {"#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {"I", {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "#####"}},
    {"J", {"..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."}},
    {"K", {"#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"}},
    {"L", {"#....", "#....", "#....", "#....", "#....", "#....", "#####"}},
    {"M", {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"}},
    {"N", {"#...#", "##..#", "#.#.#", "#.#.#", "#..##", "#...#", "#...#"}},
    {"O", {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {"P", {"####.", "#...#", "#...#", "####.", "#....", "#....", "#...."}},
    {"Q", {".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"}},
    {"R", {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"}},
    {"S", {".####", "#....", "#....", ".###.", "....#", "....#", "####."}},
    {"T", {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."}},
    {"U", {"#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {"V", {"#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."}},
    {"W", {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"}},
    {"X", {"#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"}},
    {"Y", {"#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."}},
    {"Z", {"#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"}},
    {"g", {".....", ".....", ".####", "#...#", ".####", "....#", ".###."}},
    // Danish, for names: a ring over a shorter A, a slashed O, A and E as one.
    {"Å", {"..#..", ".#.#.", ".###.", "#...#", "#####", "#...#", "#...#"}},
    {"Ø", {".####", "#..##", "#..##", "#.#.#", "##..#", "##..#", "####."}},
    {"Æ", {".####", "#.#..", "#.#..", "#####", "#.#..", "#.#..", "#.###"}},
    // A muted timer's mark: a speaker, and the cross after it.
    {HUGE_SPEAKER, {"....#", "...##", "#####", "#####", "#####", "...##", "....#"}},
    {HUGE_CROSS, {"...", "...", "#.#", ".#.", "#.#", "...", "..."}},
};
// clang-format on

const char *const GAP[HUGE_PIXEL_ROWS] = {"..", "..", "..", "..", "..", "..", ".."};

const char *const *glyphFor(const std::string &_letter)
{
    for (const Glyph &g : GLYPHS)
    {
        if (_letter == g.c)
        {
            return g.rows;
        }
    }
    return GAP;
}

// Pixel columns of a glyph, without its spacing.
int glyphPixels(const std::string &_letter)
{
    return static_cast<int>(std::strlen(glyphFor(_letter)[0]));
}

// The string's letters, a whole UTF-8 one each (Æ is two bytes, one glyph).
std::vector<std::string> lettersOf(const std::string &_s)
{
    std::vector<std::string> out;
    for (std::size_t i = 0; i < _s.size();)
    {
        std::size_t n = 1;
        while (i + n < _s.size() && (static_cast<unsigned char>(_s[i + n]) & 0xC0) == 0x80)
        {
            ++n;
        }
        out.push_back(_s.substr(i, n));
        i += n;
    }
    return out;
}

} // namespace

int hugeWidth(const std::string &_s, int _scale)
{
    int px = 0;
    for (const std::string &l : lettersOf(_s))
    {
        px += glyphPixels(l) + 1;
    }
    return px * _scale;
}

bool hugePixel(const std::string &_letter, int _row, int _col)
{
    return _row >= 0 && _row < HUGE_PIXEL_ROWS && _col >= 0 && _col < glyphPixels(_letter) &&
           glyphFor(_letter)[_row][_col] == '#';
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
    const std::vector<std::string> letters = lettersOf(_s);
    for (int y = 0; y < heightPx; ++y)
    {
        auto &row = px[static_cast<std::size_t>(y)];
        for (const std::string &l : letters)
        {
            const char *line = glyphFor(l)[y / s];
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

std::string hugeText(const std::string &_s)
{
    // Latin-1's letters, from U+00C0: what each is in capitals the font has.
    static const char *const LATIN[64] = {
        "A", "A", "A", "A", "A", "Å", "Æ", "C", "E", "E", "E", "E", "I", "I", "I",  "I",
        "D", "N", "O", "O", "O", "O", "O", " ", "Ø", "U", "U", "U", "U", "Y", "TH", "SS",
        "A", "A", "A", "A", "A", "Å", "Æ", "C", "E", "E", "E", "E", "I", "I", "I",  "I",
        "D", "N", "O", "O", "O", "O", "O", " ", "Ø", "U", "U", "U", "U", "Y", "TH", "Y",
    };
    std::string out;
    auto put = [&](const std::string &_t)
    {
        for (const char c : _t)
        {
            if (c == ' ' && (out.empty() || out.back() == ' '))
            {
                continue;
            }
            out += c;
        }
    };
    for (const std::string &l : lettersOf(_s))
    {
        const auto b = static_cast<unsigned char>(l[0]);
        if (l.size() == 1)
        {
            const char c = static_cast<char>(std::toupper(b));
            if (c == '&')
            {
                put("+");
            }
            else if (c == '\'' || c == '"')
            {
                // left out: "Rock 'n' Roll" reads as ROCK N ROLL
            }
            else if (std::strchr(" 0123456789.-+:%ABCDEFGHIJKLMNOPQRSTUVWXYZ", c) != nullptr &&
                     c != '\0')
            {
                put(std::string(1, c));
            }
            else
            {
                put(" ");
            }
        }
        else if (l.size() == 2 && (b == 0xC3))
        {
            put(LATIN[static_cast<unsigned char>(l[1]) - 0x80]);
        }
        else if (l == "\xE2\x80\x98" || l == "\xE2\x80\x99" || l == "\xE2\x80\x9C" ||
                 l == "\xE2\x80\x9D")
        {
            // curly quotes, left out as the straight ones are
        }
        else
        {
            put(" ");
        }
    }
    while (!out.empty() && out.back() == ' ')
    {
        out.pop_back();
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
