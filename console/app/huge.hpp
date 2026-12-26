#pragma once

/*
 * Numbers as big as the screen allows: a 5x7 bitmap font, scaled by a whole
 * number and drawn in half blocks, so each character cell holds two pixel rows.
 * textkit's digits are three rows tall; on the office Pi's 800x480 panel the
 * weight should fill the screen.
 *
 * Only the block glyphs (full, upper half, lower half), which the Pi's
 * 256-glyph console font has.
 */

#include <string>
#include <vector>

namespace gina
{

// Characters it draws: 0-9, '.', '-', '+', ':', '%', the capitals A-Z, Æ, Ø,
// Å, and g. Anything else (a space) is a gap.
constexpr int HUGE_PIXEL_ROWS = 7;

// Two marks it draws too, for a muted timer: a speaker, and the cross that
// goes after it (the multiplication sign, three pixels wide). A name can't
// hold either: hugeText() leaves both out.
constexpr const char *HUGE_SPEAKER = "\xF0\x9F\x94\x88";
constexpr const char *HUGE_CROSS = "\xC3\x97";

// Display columns _s takes at _scale (each glyph plus one pixel of spacing).
int hugeWidth(const std::string &_s, int _scale);

// Whether the font's letter _letter is inked at pixel (_row, _col) of it: for
// drawing it in something other than blocks. False outside it.
bool hugePixel(const std::string &_letter, int _row, int _col);

// Terminal rows a number takes at _scale.
int hugeRows(int _scale);

// The rows, each exactly hugeWidth(_s, _scale) columns wide.
std::vector<std::string> hugeNumber(const std::string &_s, int _scale);

// What the font can draw of a name: upper case, æ, ø and å as Æ, Ø and Å,
// other accents dropped (é as E, ü as U, ß as SS), & as +, quotes left
// out, and anything else it has no glyph for (emoji, !, ?) a space; the
// spaces closed up. MUSIC's favorites, whatever Sonos calls them.
std::string hugeText(const std::string &_s);

// The largest scale at which _widest fits _cols by _rows, or 0 if not even 1 does.
int hugeScaleFor(const std::string &_widest, int _cols, int _rows);

} // namespace gina
