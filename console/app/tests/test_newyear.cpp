/*
 * New Year is Christmas with fireworks: how many rockets go up, by the date
 * and the time of day, and where they go.
 */

#include "../../core/tests/check.hpp"
#include "newyear.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

using gina::NY_DAY_S;
using gina::rocketsPerS;

namespace
{

constexpr int COLS = 100;
constexpr double HOUR_S = 3600.0;

// Seconds from New Year's midnight at _hour o'clock on _day of December, or
// of January.
double dec(int _day, double _hour)
{
    return gina::fromNewYearS(12, _day, _hour * HOUR_S);
}

double jan(int _day, double _hour)
{
    return gina::fromNewYearS(1, _day, _hour * HOUR_S);
}

bool near(double _a, double _b, double _within)
{
    return std::fabs(_a - _b) <= _within;
}

// The rockets that burst over _seconds at _perS: each flashes '@' for its
// first quarter second, so a look every quarter second sees each once.
int bursts(double _perS, double _seconds)
{
    int n = 0;
    for (double t = 1000.0; t < 1000.0 + _seconds; t += 0.25)
    {
        for (const gina::Spark &sp : gina::rockets(t, _perS, COLS, 20))
        {
            n += sp.glyph == '@' ? 1 : 0;
        }
    }
    return n;
}

} // namespace

// The time as seconds from New Year's midnight: up to it through December,
// on from it in January, and far off the rest of the year.
static void testTheTimeCountsFromNewYearsMidnight()
{
    CHECK(gina::fromNewYearS(12, 31, NY_DAY_S - 1.0) == -1.0);
    CHECK(gina::fromNewYearS(1, 1, 0.0) == 0.0);
    CHECK(gina::fromNewYearS(12, 27, 0.0) == -5 * NY_DAY_S);
    CHECK(gina::fromNewYearS(1, 2, 30.0) == NY_DAY_S + 30.0);
    CHECK(rocketsPerS(gina::fromNewYearS(6, 15, 12 * HOUR_S)) == 0.0);
    CHECK(rocketsPerS(gina::fromNewYearS(11, 30, 12 * HOUR_S)) == 0.0);
}

// New Year: from 27 December, when Danes may set off fireworks, to New
// Year's Day.
static void testNewYearIsTheTwentySeventhToNewYearsDay()
{
    CHECK(!gina::isNewYear(dec(26, 23.99)));
    CHECK(gina::isNewYear(dec(27, 0.0)));
    CHECK(gina::isNewYear(dec(31, 23.99)));
    CHECK(gina::isNewYear(jan(1, 12.0)));
    CHECK(!gina::isNewYear(jan(2, 0.0)));
    CHECK(!gina::isNewYear(gina::fromNewYearS(7, 1, 0.0)));
}

static void testNoRocketsBeforeTheTwentiethNorAfterNewYear()
{
    CHECK(rocketsPerS(dec(1, 12.0)) == 0.0);
    CHECK(rocketsPerS(dec(19, 23.99)) == 0.0);
    CHECK(rocketsPerS(jan(2, 0.5)) == 0.0);
}

// Christmas sees a rocket now and then from the 20th, one every two minutes
// or so, a few more each day: by the 26th one every fifteen seconds or so,
// still fewer than New Year's trickle.
static void testARocketNowAndThenFromTheTwentieth()
{
    CHECK(near(1.0 / rocketsPerS(dec(20, 0.0)), 120.0, 5.0));
    CHECK(rocketsPerS(dec(20, 23.0)) == rocketsPerS(dec(20, 8.0)));
    for (int d = 21; d <= 26; ++d)
    {
        CHECK(rocketsPerS(dec(d, 12.0)) > rocketsPerS(dec(d - 1, 12.0)));
        CHECK(rocketsPerS(dec(d, 12.0)) < 1.6 * rocketsPerS(dec(d - 1, 12.0)));
    }
    CHECK(near(1.0 / rocketsPerS(dec(26, 12.0)), 15.0, 2.0));
    CHECK(rocketsPerS(dec(26, 23.99)) < rocketsPerS(dec(27, 10.0)));
    CHECK(!gina::isNewYear(dec(24, 18.0))); // still only Christmas
}

// From the 27th a trickle by day, more in the evenings.
static void testATrickleByDayMoreInTheEvenings()
{
    for (int d = 27; d <= 30; ++d)
    {
        CHECK(rocketsPerS(dec(d, 10.0)) > 0.0);
        CHECK(rocketsPerS(dec(d, 21.0)) >= 2 * rocketsPerS(dec(d, 10.0)));
        CHECK(rocketsPerS(dec(d, 17.0)) > rocketsPerS(dec(d, 10.0)));
        CHECK(rocketsPerS(dec(d, 17.0)) < rocketsPerS(dec(d, 21.0)));
    }
    CHECK(rocketsPerS(dec(31, 10.0)) == rocketsPerS(dec(28, 10.0)));
}

// New Year's Eve builds through the evening to a sky full at midnight, and
// it thins out through New Year's Day.
static void testASkyFullAtMidnight()
{
    const double full = rocketsPerS(0.0);
    CHECK(full >= 3 * gina::NY_EVENING_PER_S);
    CHECK(rocketsPerS(dec(31, 18.0)) < rocketsPerS(dec(31, 22.0)));
    CHECK(rocketsPerS(dec(31, 22.0)) < gina::NY_EVENING_PER_S);
    CHECK(near(rocketsPerS(dec(31, 23.5)), gina::NY_EVENING_PER_S, 0.01));
    CHECK(rocketsPerS(dec(31, 23.75)) > gina::NY_EVENING_PER_S);
    for (double s = -60.0; s <= 10 * 60.0; s += 30.0)
    {
        CHECK(rocketsPerS(s) == full);
    }
    CHECK(rocketsPerS(jan(1, 3.0)) < full);
    CHECK(rocketsPerS(jan(1, 3.0)) > rocketsPerS(jan(1, 20.0)));
    CHECK(rocketsPerS(jan(1, 23.9)) > 0.0);
}

// As many go up as the rate says, near enough, and none at a rate of none.
static void testAsManyRocketsAsTheRateSays()
{
    CHECK(bursts(0.0, 120.0) == 0);
    CHECK(near(bursts(1.0, 600.0), 600.0, 90.0));
    CHECK(near(bursts(0.2, 600.0), 120.0, 40.0));
    CHECK(bursts(4.0, 120.0) > 3 * bursts(1.0, 120.0));
}

static void testRocketsStayInTheSky()
{
    for (auto [c, r] : {std::pair{100, 20}, std::pair{40, 6}, std::pair{10, 2}})
    {
        for (double t = 0.0; t < 60.0; t += 0.2)
        {
            for (const gina::Spark &sp : gina::rockets(t, 4.0, c, r))
            {
                CHECK(sp.col >= 0 && sp.col < c && sp.row >= 0 && sp.row < r);
            }
        }
    }
    CHECK(gina::rockets(25.0, 4.0, 0, 20).empty());
}

// The same time is the same sky, whenever it is drawn.
static void testTheSameTimeIsTheSameSky()
{
    const auto a = gina::rockets(500.3, 4.0, COLS, 20);
    const auto b = gina::rockets(500.3, 4.0, COLS, 20);
    CHECK(!a.empty());
    CHECK(a.size() == b.size());
    for (std::size_t i = 0; i < a.size() && i < b.size(); ++i)
    {
        CHECK(a[i].col == b[i].col && a[i].row == b[i].row && a[i].glyph == b[i].glyph);
    }
}

// An arrow that moves a list sets off a short show: rockets beside it and
// over it, a little different each time, gone by NY_PICK_SHOW_S.
static void testAMoveSetsOffAShow()
{
    using gina::pickShow;
    CHECK(pickShow(-0.1, 1, COLS, 20).empty());
    CHECK(pickShow(gina::NY_PICK_SHOW_S, 1, COLS, 20).empty());
    std::size_t most = 0;
    bool left = false;
    bool right = false;
    for (double t = 0.0; t < gina::NY_PICK_SHOW_S; t += 0.1)
    {
        const auto sparks = pickShow(t, 1, COLS, 20);
        most = std::max(most, sparks.size());
        for (const gina::Spark &sp : sparks)
        {
            CHECK(sp.col >= 0 && sp.col < COLS && sp.row >= 0 && sp.row < 20);
            left = left || sp.col < COLS / 4;
            right = right || sp.col > COLS * 3 / 4;
        }
    }
    CHECK(most >= 30);
    CHECK(left && right);
    const auto a = pickShow(1.0, 1, COLS, 20);
    const auto b = pickShow(1.0, 2, COLS, 20);
    bool differ = a.size() != b.size();
    for (std::size_t i = 0; !differ && i < a.size(); ++i)
    {
        differ = a[i].col != b[i].col || a[i].row != b[i].row || a[i].colour != b[i].colour;
    }
    CHECK(differ);
}

int main()
{
    testTheTimeCountsFromNewYearsMidnight();
    testNewYearIsTheTwentySeventhToNewYearsDay();
    testNoRocketsBeforeTheTwentiethNorAfterNewYear();
    testARocketNowAndThenFromTheTwentieth();
    testATrickleByDayMoreInTheEvenings();
    testASkyFullAtMidnight();
    testAsManyRocketsAsTheRateSays();
    testRocketsStayInTheSky();
    testTheSameTimeIsTheSameSky();
    testAMoveSetsOffAShow();
    return ginatest::summary("newyear");
}
