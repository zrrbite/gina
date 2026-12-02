/*
 * Catch the presents: an arrow brings the reindeer out and Santa over, he
 * throws presents across the screen in three passes, the reindeer catches
 * the ones that come down on its back, and the round ends with the score.
 */

#include "../../core/tests/check.hpp"
#include "catchgame.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

using gina::CatchGame;
using gina::Caught;

// Santa flies over three times, a different way each time, and between the
// passes he is gone.
static void testSantaComesOverThreeTimes()
{
    int passes = 0;
    bool was = false;
    std::vector<bool> ways;
    for (double t = 0.0; t < gina::roundLength(100, 7); t += 0.05)
    {
        const auto s = gina::roundSleigh(t, 100);
        if (s.flying && !was)
        {
            ++passes;
            ways.push_back(s.goingLeft);
        }
        was = s.flying;
    }
    CHECK(passes == gina::CATCH_PASSES);
    CHECK(ways.size() == 3 && ways[0] != ways[1] && ways[1] != ways[2]);
    CHECK(!gina::roundSleigh(-1.0, 100).flying);
    CHECK(!gina::roundSleigh(gina::roundLength(100, 7) + 1.0, 100).flying);
}

// He throws them all along the way, from under the sleigh, and they come down
// spread across the screen, never off it.
static void testHeThrowsPresentsAcrossTheScreen()
{
    const auto gifts = gina::roundGifts(100, 7);
    CHECK(gifts.size() >= 15 && gifts.size() <= 30);
    double lowest = 1e9;
    double highest = -1e9;
    for (std::size_t i = 0; i < gifts.size(); ++i)
    {
        const auto &g = gifts[i];
        const auto s = gina::roundSleigh(g.at, 100);
        CHECK(s.flying);
        CHECK(std::fabs(g.from + gina::GIFT_W / 2.0 - s.x) <= 2.0); // from under the sleigh
        CHECK(g.to >= 0.0 && g.to <= 100 - gina::GIFT_W);
        CHECK(i == 0 || g.at > gifts[i - 1].at);
        CHECK(g.at + gina::CATCH_FALL_S <= gina::roundLength(100, 7));
        lowest = std::min(lowest, g.to);
        highest = std::max(highest, g.to);
    }
    CHECK(highest - lowest > 50.0);
    // Thrown, not dropped: some go forward a way, some back.
    const auto far = std::count_if(gifts.begin(), gifts.end(), [](const gina::Gift &_g)
                                   { return std::fabs(_g.to - _g.from) >= 6.0; });
    CHECK(far >= 5);
    // Another round, other throws.
    const auto other = gina::roundGifts(100, 8);
    CHECK(other.size() != gifts.size() || other.front().to != gifts.front().to ||
          other.back().to != gifts.back().to);
}

// On its back: the present comes down on the reindeer, not beside it.
static void testAPresentOnItsBack()
{
    CHECK(gina::onTheBack(40, 45.0));
    CHECK(gina::onTheBack(40, 40.0));
    CHECK(gina::onTheBack(40, 50.0));
    CHECK(!gina::onTheBack(40, 30.0));
    CHECK(!gina::onTheBack(40, 60.0));
}

// An arrow brings the reindeer out, in the middle; then the arrows move it,
// never off the screen, and it faces the way it goes.
static void testTheArrowsBringTheReindeerOutAndMoveIt()
{
    CatchGame g;
    CHECK(!g.on());
    g.arrow(false, 100, 10.0);
    CHECK(g.on());
    auto v = g.view(10.0);
    CHECK(v.on && v.t == 0.0 && v.cols == 100);
    CHECK(v.deerCol == 50 - gina::CATCHER_W / 2);
    const int middle = v.deerCol;
    g.arrow(true, 100, 10.1);
    v = g.view(10.1);
    CHECK(v.deerCol == middle - gina::DEER_STEP && v.deerLeft);
    g.arrow(false, 100, 10.2);
    v = g.view(10.2);
    CHECK(v.deerCol == middle && !v.deerLeft);
    for (int i = 0; i < 100; ++i)
    {
        g.arrow(false, 100, 10.3);
    }
    CHECK(g.view(10.3).deerCol == 100 - gina::CATCHER_W);
    for (int i = 0; i < 100; ++i)
    {
        g.arrow(true, 100, 10.4);
    }
    CHECK(g.view(10.4).deerCol == 0);
}

// Each present is decided as it reaches the reindeer's back: caught if the
// reindeer is under it then, missed if not.
static void testWhatComesDownOnItsBackIsCaught()
{
    CatchGame g;
    g.arrow(false, 100, 0.0);
    const auto v = g.view(0.0);
    const auto gifts = gina::roundGifts(100, v.seed);
    CHECK(v.gifts.size() == gifts.size());
    CHECK(std::all_of(v.gifts.begin(), v.gifts.end(),
                      [](Caught _c) { return _c == Caught::Pending; }));
    // Walk under the first one before it comes down.
    const double first = gifts[0].at + gina::CATCH_FALL_S;
    while (!gina::onTheBack(g.view(0.0).deerCol, gifts[0].to))
    {
        g.arrow(g.view(0.0).deerCol > gifts[0].to, 100, 0.0);
    }
    g.update(first - 0.01);
    CHECK(g.view(first - 0.01).gifts[0] == Caught::Pending);
    g.update(first + 0.01);
    auto now = g.view(first + 0.01);
    CHECK(now.gifts[0] == Caught::Yes);
    CHECK(now.caught == 1);
    CHECK(now.sinceCatch >= 0.0 && now.sinceCatch < 0.05);
    // Then stand still at the edge furthest from the next one: missed.
    const int away = gifts[1].to < 50.0 ? 100 - gina::CATCHER_W : 0;
    while (g.view(0.0).deerCol != away)
    {
        g.arrow(away == 0, 100, first);
    }
    const double second = gifts[1].at + gina::CATCH_FALL_S;
    g.update(second + 0.01);
    now = g.view(second + 0.01);
    CHECK(now.gifts[1] == Caught::Missed);
    CHECK(now.caught == 1);
}

// The round ends when the last present is down; the score shows for a while
// and then the reindeer goes. A new best is kept, and said once to be saved.
static void testTheRoundEndsWithTheScore()
{
    CatchGame g;
    g.setBest(0);
    g.arrow(false, 100, 0.0);
    const auto gifts = gina::roundGifts(100, g.view(0.0).seed);
    const double end = gina::roundLength(100, g.view(0.0).seed);
    // Catch every one: always stand under the next to come down.
    for (double t = 0.0; t < end + 0.1; t += 0.05)
    {
        const auto v = g.view(t);
        const auto next = std::find(v.gifts.begin(), v.gifts.end(), Caught::Pending);
        if (next != v.gifts.end())
        {
            const double to = gifts[static_cast<std::size_t>(next - v.gifts.begin())].to;
            for (int i = 0; i < 3 && !gina::onTheBack(g.view(t).deerCol, to); ++i)
            {
                g.arrow(g.view(t).deerCol > to, 100, t);
            }
        }
        g.update(t);
    }
    auto v = g.view(end + 0.1);
    CHECK(v.on);
    CHECK(v.caught == static_cast<int>(gifts.size()));
    CHECK(v.best == v.caught && v.newBest);
    CHECK(g.takeNewBest());
    CHECK(!g.takeNewBest()); // once
    g.update(end + gina::CATCH_RESULT_S - 0.1);
    CHECK(g.on());
    g.update(end + gina::CATCH_RESULT_S + 0.1);
    CHECK(!g.on());
    CHECK(g.best() == static_cast<int>(gifts.size()));
    // A round with nothing caught keeps the best.
    g.arrow(false, 100, 100.0);
    g.update(100.0 + 60.0);
    CHECK(g.best() == static_cast<int>(gifts.size()));
    CHECK(!g.takeNewBest());
}

// An arrow during the score starts the next round, once the score has been
// up long enough to read; one right at the end doesn't hide it.
static void testAnotherRoundAfterTheScore()
{
    CatchGame g;
    g.arrow(false, 100, 0.0);
    const double end = gina::roundLength(100, g.view(0.0).seed);
    g.update(end + 0.2);
    g.arrow(true, 100, end + 0.3);
    CHECK(g.view(end + 0.3).t > end); // still the same round's score
    g.update(end + 2.0);
    g.arrow(true, 100, end + 2.0);
    const auto v = g.view(end + 2.0);
    CHECK(v.on && v.t == 0.0 && v.caught == 0);
}

// Stopped (Esc, or a brew starting): the reindeer goes at once, and a round
// cut short counts for nothing.
static void testARoundCanBeStopped()
{
    CatchGame g;
    g.arrow(false, 100, 0.0);
    const auto gifts = gina::roundGifts(100, g.view(0.0).seed);
    while (!gina::onTheBack(g.view(0.0).deerCol, gifts[0].to))
    {
        g.arrow(g.view(0.0).deerCol > gifts[0].to, 100, 0.0);
    }
    g.update(gifts[0].at + gina::CATCH_FALL_S + 0.1);
    CHECK(g.view(10.0).caught == 1);
    g.stop();
    CHECK(!g.on());
    CHECK(!g.view(10.0).on);
    CHECK(g.best() == 0);
    CHECK(!g.takeNewBest());
    g.arrow(true, 100, 11.0); // and the next arrow starts afresh
    CHECK(g.on() && g.view(11.0).caught == 0);
}

int main()
{
    testSantaComesOverThreeTimes();
    testHeThrowsPresentsAcrossTheScreen();
    testAPresentOnItsBack();
    testTheArrowsBringTheReindeerOutAndMoveIt();
    testWhatComesDownOnItsBackIsCaught();
    testTheRoundEndsWithTheScore();
    testAnotherRoundAfterTheScore();
    testARoundCanBeStopped();
    return ginatest::summary("catchgame");
}
