/*
 * The screensaver's bounce: always on screen, and it does bounce.
 */

#include "../../core/tests/check.hpp"
#include "saver.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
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

// Christmas, from the last week of November (Advent) to New Year's Day: New
// Year is Christmas with fireworks (newyear.hpp).
static void testChristmasRunsFromAdventToNewYearsDay()
{
    using gina::Season;
    using gina::seasonFor;
    CHECK(seasonFor(11, 24) == Season::None);
    CHECK(seasonFor(11, 25) == Season::Christmas);
    CHECK(seasonFor(11, 29) == Season::Christmas);
    CHECK(seasonFor(12, 1) == Season::Christmas);
    CHECK(seasonFor(12, 24) == Season::Christmas);
    CHECK(seasonFor(12, 26) == Season::Christmas);
    CHECK(seasonFor(12, 27) == Season::Christmas);
    CHECK(seasonFor(12, 31) == Season::Christmas);
    CHECK(seasonFor(1, 1) == Season::Christmas);
    CHECK(seasonFor(1, 2) == Season::None);
    CHECK(seasonFor(6, 15) == Season::None);
}

// --date: a day, and a time if one is given, to pretend it is (to see a
// season before it comes). Without a time, the time of day stays.
static void testADateToPretendItIs()
{
    std::tm tm{};
    tm.tm_hour = 9;
    tm.tm_min = 30;
    tm.tm_sec = 12;
    CHECK(gina::parseDate("2026-12-20", tm));
    CHECK(tm.tm_year == 126 && tm.tm_mon == 11 && tm.tm_mday == 20);
    CHECK(tm.tm_hour == 9 && tm.tm_min == 30 && tm.tm_sec == 12);
    CHECK(gina::parseDate("2026-12-31T23:58", tm));
    CHECK(tm.tm_mday == 31 && tm.tm_hour == 23 && tm.tm_min == 58 && tm.tm_sec == 0);
    CHECK(gina::parseDate("2027-01-01 00:05", tm));
    CHECK(tm.tm_year == 127 && tm.tm_mon == 0 && tm.tm_mday == 1 && tm.tm_hour == 0 &&
          tm.tm_min == 5);
    for (const char *bad : {"", "tomorrow", "31-12-2026", "2026-13-01", "2026-12-32",
                            "2026-12-31T24:00", "2026-12-31T23:60", "2026-12-31T23", "2026-12-31x"})
    {
        std::tm untouched = tm;
        CHECK(!gina::parseDate(bad, untouched));
        CHECK(untouched.tm_mday == tm.tm_mday && untouched.tm_hour == tm.tm_hour);
    }
}

static void testSnowFallsAndStaysOnTheScreen()
{
    const auto a = gina::snow(0.0, 100, 30);
    CHECK(a.size() >= 60);  // snowing properly
    CHECK(a.size() <= 100); // and not a blizzard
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

// Now and then a blizzard: calm most of the time, then one in every three
// minutes, coming on and dying down rather than all at once.
static void testNowAndThenABlizzard()
{
    CHECK(gina::blizzard(0.0) == 0.0); // not as the console starts
    int calm = 0;
    int between = 0;
    int samples = 0;
    double before = 0.0;
    std::vector<double> strongest(20, 0.0);
    for (double t = 0.0; t < 3600.0; t += 0.25)
    {
        const double b = gina::blizzard(t);
        CHECK(b >= 0.0 && b <= 1.0);
        CHECK(std::fabs(b - before) < 0.1); // no sudden starts
        before = b;
        ++samples;
        calm += b == 0.0 ? 1 : 0;
        between += b > 0.0 && b < 1.0 ? 1 : 0;
        double &top = strongest[static_cast<std::size_t>(t / 180.0)];
        top = std::max(top, b);
    }
    CHECK(calm * 10 > samples * 7);
    CHECK(between > 0);
    for (double top : strongest)
    {
        CHECK(top == 1.0); // one in every three minutes
    }
}

// In a blizzard the snow comes thick and blows about: three times the
// flakes, carried sideways by the wind as well as falling.
static void testInABlizzardTheSnowBlowsAbout()
{
    double wild = -1.0;
    double still = -1.0;
    for (double t = 60.0; t < 600.0 && (wild < 0.0 || still < 0.0); t += 0.5)
    {
        const double b = gina::blizzard(t);
        if (b == 1.0 && wild < 0.0)
        {
            wild = t + 5.0; // well into it
        }
        if (b == 0.0 && gina::blizzard(t + 60.0) == 0.0 && still < 0.0)
        {
            still = t;
        }
    }
    CHECK(wild > 0.0 && still > 0.0);
    CHECK(gina::snow(wild, 100, 30).size() >= 3 * gina::snow(still, 100, 30).size() - 3);
    // How far the flakes go sideways in a tenth of a second, all told.
    auto sideways = [](double _t)
    {
        const auto a = gina::snow(_t, 100, 30);
        const auto b = gina::snow(_t + 0.1, 100, 30);
        int moved = 0;
        for (std::size_t i = 0; i < a.size() && i < b.size(); ++i)
        {
            const int d = std::abs(a[i].col - b[i].col);
            moved += std::min(d, 100 - d); // round the edge counts as near
        }
        return moved;
    };
    CHECK(sideways(wild) > 3 * sideways(still) + 20);
    for (double t = wild - 20.0; t < wild + 20.0; t += 0.3)
    {
        for (const auto &f : gina::snow(t, 100, 30))
        {
            CHECK(f.col >= 0 && f.col < 100 && f.row >= 0 && f.row < 30);
        }
    }
}

int main()
{
    testTheReindeerWalkAndGraze();
    testChristmasRunsFromAdventToNewYearsDay();
    testADateToPretendItIs();
    testSnowFallsAndStaysOnTheScreen();
    testNowAndThenABlizzard();
    testInABlizzardTheSnowBlowsAbout();
    testItStartsTopLeft();
    testTheBoxNeverLeavesTheScreen();
    testItBouncesAndCountsIt();
    testABoxAsBigAsTheScreenStaysPut();
    return ginatest::summary("saver");
}
