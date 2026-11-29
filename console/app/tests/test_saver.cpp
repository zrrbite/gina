/*
 * The screensaver's bounce: always on screen, and it does bounce.
 */

#include "../../core/tests/check.hpp"
#include "saver.hpp"

#include <vector>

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

static void testChristmasRunsFromAdventToBoxingDay()
{
    using gina::Season;
    using gina::seasonFor;
    CHECK(seasonFor(11, 24) == Season::None);
    CHECK(seasonFor(11, 25) == Season::Christmas);
    CHECK(seasonFor(11, 29) == Season::Christmas);
    CHECK(seasonFor(12, 1) == Season::Christmas);
    CHECK(seasonFor(12, 24) == Season::Christmas);
    CHECK(seasonFor(12, 26) == Season::Christmas);
    CHECK(seasonFor(12, 27) == Season::None);
    CHECK(seasonFor(6, 15) == Season::None);
}

static void testSnowFallsAndStaysOnTheScreen()
{
    const auto a = gina::snow(0.0, 100, 30);
    CHECK(a.size() >= 20); // enough to read as snow
    CHECK(a.size() <= 60); // and not a blizzard
    for (double t : {0.0, 3.3, 47.0, 900.0})
    {
        for (const auto &f : gina::snow(t, 100, 30))
        {
            CHECK(f.col >= 0 && f.col < 100 && f.row >= 0 && f.row < 30);
        }
    }
    const auto b = gina::snow(1.0, 100, 30);
    CHECK(a.size() == b.size());
    int lower = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        lower += b[i].row > a[i].row ? 1 : 0;
    }
    CHECK(lower * 2 > static_cast<int>(a.size())); // most of them have fallen
    CHECK(gina::snow(5.0, 0, 0).empty());
}

static void testTheReindeerWalkAndGraze()
{
    const auto first = gina::herd(0.0, 100);
    CHECK(first.size() == 3);
    std::vector<bool> walked(first.size(), false);
    std::vector<bool> grazed(first.size(), false);
    auto before = first;
    for (double t = 0.25; t < 120.0; t += 0.25)
    {
        const auto now = gina::herd(t, 100);
        CHECK(now.size() == first.size());
        for (std::size_t i = 0; i < now.size() && i < before.size(); ++i)
        {
            CHECK(now[i].col > -gina::DEER_W - 1 && now[i].col <= 100); // on, or just off
            if (now[i].grazing)
            {
                grazed[i] = true;
                if (before[i].grazing)
                {
                    CHECK(now[i].col == before[i].col); // it stands still to eat
                }
            }
            else
            {
                walked[i] = true;
                // Onwards to the right, or round again from the left.
                CHECK(now[i].col >= before[i].col || now[i].col < 0);
            }
        }
        before = now;
    }
    for (std::size_t i = 0; i < first.size(); ++i)
    {
        CHECK(walked[i] && grazed[i]);
    }
    CHECK(gina::herd(5.0, 0).empty());
}

int main()
{
    testTheReindeerWalkAndGraze();
    testChristmasRunsFromAdventToBoxingDay();
    testSnowFallsAndStaysOnTheScreen();
    testItStartsTopLeft();
    testTheBoxNeverLeavesTheScreen();
    testItBouncesAndCountsIt();
    testABoxAsBigAsTheScreenStaysPut();
    return ginatest::summary("saver");
}
