/*
 * The screensaver's bounce: always on screen, and it does bounce.
 */

#include "../../core/tests/check.hpp"
#include "saver.hpp"

using gina::bounce;

static void testItStartsTopLeft()
{
    const auto b = bounce(0.0, 100, 30, 40, 8);
    CHECK(b.col == 0 && b.row == 0 && b.bounces == 0);
}

static void testTheBoxNeverLeavesTheScreen()
{
    for (double t = 0.0; t < 600.0; t += 0.37)
    {
        const auto b = bounce(t, 100, 30, 40, 8);
        CHECK(b.col >= 0 && b.col <= 60 && b.row >= 0 && b.row <= 22);
    }
}

static void testItBouncesAndCountsIt()
{
    // Somewhere in the first minutes it reaches the far edge and comes back.
    bool reachedRight = false;
    int bounces = 0;
    for (double t = 0.0; t < 120.0; t += 0.25)
    {
        const auto b = bounce(t, 100, 30, 40, 8);
        reachedRight = reachedRight || b.col == 60;
        bounces = b.bounces;
    }
    CHECK(reachedRight);
    CHECK(bounces >= 2);
}

static void testABoxAsBigAsTheScreenStaysPut()
{
    const auto b = bounce(50.0, 40, 8, 40, 8);
    CHECK(b.col == 0 && b.row == 0);
    const auto bigger = bounce(50.0, 30, 5, 40, 8); // too big: pinned, not negative
    CHECK(bigger.col == 0 && bigger.row == 0);
}

int main()
{
    testItStartsTopLeft();
    testTheBoxNeverLeavesTheScreen();
    testItBouncesAndCountsIt();
    testABoxAsBigAsTheScreenStaysPut();
    return ginatest::summary("saver");
}
