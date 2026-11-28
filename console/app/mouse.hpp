#pragma once

/*
 * Mouse clicks as taps: xterm's SGR mouse reporting. A terminal with it on
 * sends ESC [ < button ; col ; row M for a press and ...m for a release, with
 * 1-based cells. A touchscreen under a desktop arrives the same way, and on
 * the Mac a click stands in for a tap.
 */

#include <cstddef>
#include <string>

namespace gina
{

constexpr char MOUSE_ON[] = "\x1b[?1000h\x1b[?1006h";
constexpr char MOUSE_OFF[] = "\x1b[?1006l\x1b[?1000l";

struct MouseReport
{
    enum class Kind
    {
        None,  // not a mouse report: _consumed is 0, handle the byte as a key
        Press, // a left-button press, at (col, row), 0-based
        Other  // a release, another button, the wheel, or a cut-off report: skip it
    };
    Kind kind = Kind::None;
    int col = 0;
    int row = 0;
};

// Looks for a report starting at _pos and sets _consumed to its length.
MouseReport parseMouse(const std::string &_keys, std::size_t _pos, std::size_t &_consumed);

} // namespace gina
