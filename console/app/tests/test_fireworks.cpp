/*
 * The fireworks: on screen, in time, and the same every time.
 */

#include "../../core/tests/check.hpp"
#include "fireworks.hpp"

using gina::fireworks;
using gina::FIREWORKS_S;

static void testNothingBeforeOrAfterTheShow()
{
    CHECK(fireworks(100, 30, -0.1, 7).empty());
    CHECK(fireworks(100, 30, FIREWORKS_S, 7).empty());
    CHECK(fireworks(100, 30, FIREWORKS_S + 3, 7).empty());
}

static void testThereIsAShowInTheMiddle()
{
    int most = 0;
    for (double t = 0.0; t < FIREWORKS_S; t += 0.25)
    {
        const int n = static_cast<int>(fireworks(100, 30, t, 7).size());
        most = n > most ? n : most;
    }
    CHECK(most >= 20);
}

static void testEverySparkIsOnTheScreen()
{
    for (auto [c, r] : {std::pair{100, 30}, std::pair{80, 24}, std::pair{20, 6}})
    {
        for (double t = 0.0; t < FIREWORKS_S; t += 0.1)
        {
            for (const auto &s : fireworks(c, r, t, 3))
            {
                CHECK(s.col >= 0 && s.col < c && s.row >= 0 && s.row < r);
            }
        }
    }
}

static void testTheSameSeedIsTheSameShow()
{
    const auto a = fireworks(100, 30, 1.3, 42);
    const auto b = fireworks(100, 30, 1.3, 42);
    CHECK(a.size() == b.size());
    for (std::size_t i = 0; i < a.size() && i < b.size(); ++i)
    {
        CHECK(a[i].col == b[i].col && a[i].row == b[i].row && a[i].glyph == b[i].glyph);
    }
}

// On target but not on time: a short show, two bursts and done.
static void testTheSmallShowIsShortAndSparse()
{
    int small = 0;
    int full = 0;
    for (double t = 0.0; t < gina::FIREWORKS_S; t += 0.1)
    {
        small += static_cast<int>(fireworks(100, 30, t, 7, true).size());
        full += static_cast<int>(fireworks(100, 30, t, 7).size());
    }
    CHECK(small > 0);
    CHECK(small * 2 < full);
    CHECK(!fireworks(100, 30, 1.0, 7, true).empty());
    CHECK(fireworks(100, 30, gina::SMALL_FIREWORKS_S, 7, true).empty()); // over early
    CHECK(!fireworks(100, 30, gina::SMALL_FIREWORKS_S, 7).empty());      // the full one isn't
}

int main()
{
    testTheSmallShowIsShortAndSparse();
    testNothingBeforeOrAfterTheShow();
    testThereIsAShowInTheMiddle();
    testEverySparkIsOnTheScreen();
    testTheSameSeedIsTheSameShow();
    return ginatest::summary("fireworks");
}
