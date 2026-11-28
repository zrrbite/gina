/*
 * SGR mouse reports, as xterm-compatible terminals send them.
 */

#include "../../core/tests/check.hpp"
#include "mouse.hpp"

using gina::MouseReport;
using gina::parseMouse;
using Kind = MouseReport::Kind;

static void testALeftPressIsATapAtItsCell()
{
    std::size_t used = 0;
    const auto m = parseMouse("\x1b[<0;10;5M", 0, used);
    CHECK(m.kind == Kind::Press && m.col == 9 && m.row == 4); // 1-based on the wire
    CHECK(used == 10);
}

static void testReleasesAndOtherButtonsAreSkipped()
{
    std::size_t used = 0;
    CHECK(parseMouse("\x1b[<0;10;5m", 0, used).kind == Kind::Other); // release
    CHECK(used == 10);
    CHECK(parseMouse("\x1b[<2;1;1M", 0, used).kind == Kind::Other);  // right button
    CHECK(parseMouse("\x1b[<64;3;3M", 0, used).kind == Kind::Other); // wheel
    CHECK(parseMouse("\x1b[<32;3;3M", 0, used).kind == Kind::Other); // drag
}

static void testAReportInsideOtherKeys()
{
    const std::string keys = "t\x1b[<0;1;2Mq";
    std::size_t used = 0;
    CHECK(parseMouse(keys, 0, used).kind == Kind::None && used == 0);
    const auto m = parseMouse(keys, 1, used);
    CHECK(m.kind == Kind::Press && m.col == 0 && m.row == 1 && used == 9);
}

static void testOtherEscapesAreNotMouse()
{
    std::size_t used = 0;
    CHECK(parseMouse("\x1b[A", 0, used).kind == Kind::None && used == 0); // an arrow
    CHECK(parseMouse("\x1b", 0, used).kind == Kind::None && used == 0);   // Esc alone
}

static void testACutOffReportIsSkippedWhole()
{
    // Its tail would otherwise be read as keys: '0' picks a profile, 'q' quits.
    std::size_t used = 0;
    CHECK(parseMouse("\x1b[<0;10", 0, used).kind == Kind::Other);
    CHECK(used == 7);
}

int main()
{
    testALeftPressIsATapAtItsCell();
    testReleasesAndOtherButtonsAreSkipped();
    testAReportInsideOtherKeys();
    testOtherEscapesAreNotMouse();
    testACutOffReportIsSkippedWhole();
    return ginatest::summary("mouse");
}
