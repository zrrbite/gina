/*
 * New Year's Eve: the clock, the bell, the King's Guard and the rockets, as
 * functions of the time of day.
 */

#include "../../core/tests/check.hpp"
#include "newyear.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

using gina::Guardsman;
using gina::NY_STORY_S;

namespace
{

constexpr int COLS = 100;
constexpr int POST_A = 20;
constexpr int POST_B = 80;
constexpr int HALT = 50;

std::vector<Guardsman> guard(double _s)
{
    return gina::kingsGuard(_s, COLS, POST_A, POST_B, HALT);
}

bool near(double _a, double _b, double _within = 0.01)
{
    return std::fabs(_a - _b) <= _within;
}

// Whether a guardsman stands at _col.
bool someoneAt(const std::vector<Guardsman> &_g, double _col)
{
    return std::any_of(_g.begin(), _g.end(),
                       [&](const Guardsman &_m) { return near(_m.col, _col); });
}

} // namespace

// A day is a whole number of stories, and one strike falls on midnight.
static void testTheClockStrikesTwelveAtMidnight()
{
    CHECK(std::fmod(86400.0, NY_STORY_S) == 0.0);
    CHECK(gina::storyTime(0.0) == 0.0);
    CHECK(near(gina::storyTime(86400.0 - 10.0), NY_STORY_S - 10.0));
    CHECK(near(gina::storyTime(12 * 3600.0 + 5.0), 5.0)); // and noon, for the vagtskifte
    const gina::Bell b = gina::bell(gina::storyTime(0.0));
    CHECK(b.stroke == 1 && b.ringing);
}

// Twelve strokes, one every NY_STROKE_EVERY_S, each ringing out a moment.
static void testTwelveStrokesThenQuiet()
{
    using gina::bell;
    using gina::NY_STROKE_EVERY_S;
    CHECK(bell(0.0).stroke == 1 && bell(0.0).ringing);
    CHECK(bell(0.9).stroke == 1 && !bell(0.9).ringing);
    CHECK(bell(NY_STROKE_EVERY_S).stroke == 2 && bell(NY_STROKE_EVERY_S).ringing);
    const double last = 11 * NY_STROKE_EVERY_S;
    CHECK(bell(last).stroke == 12 && bell(last).ringing);
    CHECK(bell(last + 0.9).stroke == 12 && !bell(last + 0.9).ringing);
    CHECK(bell(last + 3.0).stroke == 0);
    CHECK(bell(60.0).stroke == 0 && bell(NY_STORY_S - 0.1).stroke == 0);
}

// The hands: twelve on the strike, a little after it while the rockets go
// up, then back to twelve minutes to, and creeping up to twelve again.
static void testTheHandsCreepUpToTwelve()
{
    using gina::clockMinutes;
    CHECK(clockMinutes(0.0) == 0.0);
    CHECK(clockMinutes(30.0) > 0.0 && clockMinutes(30.0) < 1.0);
    CHECK(near(clockMinutes(43.5), 720.0 - 12.0, 0.5));
    double was = clockMinutes(43.5);
    for (double s = 44.0; s < NY_STORY_S; s += 1.0)
    {
        const double m = clockMinutes(s);
        CHECK(m > was && m < 720.0);
        was = m;
    }
    CHECK(near(clockMinutes(NY_STORY_S - 0.01), 720.0, 0.01));
    for (double s = 0.0; s < NY_STORY_S; s += 0.25)
    {
        CHECK(clockMinutes(s) >= 0.0 && clockMinutes(s) < 720.0);
    }
}

static void testGodtNytaarAfterTheTwelfthStroke()
{
    using gina::greeting;
    CHECK(!greeting(5.0) && !greeting(16.0));
    CHECK(greeting(18.0) && greeting(30.0));
    CHECK(!greeting(40.0) && !greeting(100.0));
}

// Between the vagtskifter the two sentries walk their posts: out from it,
// away from each other, and back.
static void testTheSentriesWalkTheirPosts()
{
    const auto quiet = guard(60.0);
    CHECK(quiet.size() == 2);
    double leftmost = POST_A;
    double rightmost = POST_B;
    bool turned = false;
    for (double s = gina::NY_MARCH_OFF_S + gina::NY_MARCH_S; s < NY_STORY_S - 30.0; s += 0.25)
    {
        const auto g = guard(s);
        CHECK(g.size() == 2);
        CHECK(g[0].kind == Guardsman::Rifle && g[1].kind == Guardsman::Rifle);
        CHECK(g[0].col <= POST_A && g[0].col >= POST_A - 8);
        CHECK(g[1].col >= POST_B && g[1].col <= POST_B + 8);
        leftmost = std::min(leftmost, g[0].col);
        rightmost = std::max(rightmost, g[1].col);
        turned = turned || g[0].facing == 1;
    }
    CHECK(leftmost < POST_A - 3 && rightmost > POST_B + 3);
    CHECK(turned); // and back
    // From before the old guard has gone.
    const auto early = guard(gina::NY_POST_FROM_S + 3.0);
    CHECK(early[0].col < POST_A && early[1].col > POST_B);
    // At their posts when the new guard comes.
    CHECK(someoneAt(guard(NY_STORY_S - 0.5), POST_A) && someoneAt(guard(NY_STORY_S - 0.5), POST_B));
}

// The new guard marches in from the left, two drummers first, then the
// flag, then four guardsmen, and halts in the middle before the strike.
static void testTheNewGuardMarchesInAndHalts()
{
    CHECK(guard(NY_STORY_S - gina::NY_MARCH_S - gina::NY_HALTED_S - 1.0).size() == 2);
    const auto early = guard(NY_STORY_S - 12.0);
    const auto later = guard(NY_STORY_S - 6.0);
    CHECK(early.size() == 9 && later.size() == 9);
    std::vector<Guardsman> column(early.begin() + 2, early.end());
    std::sort(column.begin(), column.end(),
              [](const Guardsman &_a, const Guardsman &_b) { return _a.col > _b.col; });
    CHECK(column[0].kind == Guardsman::Drum && column[1].kind == Guardsman::Drum);
    CHECK(column[2].kind == Guardsman::Flag);
    for (std::size_t i = 3; i < column.size(); ++i)
    {
        CHECK(column[i].kind == Guardsman::Rifle);
    }
    for (std::size_t i = 2; i < early.size(); ++i)
    {
        CHECK(early[i].facing == 1);
        CHECK(later[i].col > early[i].col);
        CHECK(early[i].step == early[2].step); // in step
    }
    // Halted, its middle at the halt, facing out.
    const auto halted = guard(0.5);
    CHECK(halted.size() == 9);
    double sum = 0.0;
    for (std::size_t i = 2; i < halted.size(); ++i)
    {
        sum += halted[i].col;
        CHECK(halted[i].facing == 0);
    }
    CHECK(near(sum / 7.0, HALT));
    CHECK(near(guard(0.5)[2].col, guard(3.5)[2].col)); // standing still
}

// The vagtskifte: two of the new guard go to the posts and the sentries
// take their places in it.
static void testTwoOfThemRelieveTheSentries()
{
    const double halfway = (gina::NY_RELIEF_FROM_S + gina::NY_RELIEF_TO_S) / 2.0;
    const auto moving = guard(halfway);
    CHECK(!someoneAt(moving, POST_A) && !someoneAt(moving, POST_B));
    int walking = 0;
    for (const Guardsman &g : moving)
    {
        walking += g.facing != 0 ? 1 : 0;
    }
    CHECK(walking == 4);
    const auto after = guard(gina::NY_RELIEF_TO_S + 1.0);
    CHECK(after.size() == 9);
    CHECK(someoneAt(after, POST_A) && someoneAt(after, POST_B));
    const auto before = guard(1.0);
    for (const Guardsman &g : before)
    {
        CHECK(someoneAt(after, g.col)); // the same places, filled again
    }
}

// Then the old guard marches off to the right, and is gone before the
// sentries walk their posts again.
static void testTheOldGuardMarchesOffToTheRight()
{
    const auto a = guard(gina::NY_MARCH_OFF_S + 2.0);
    const auto b = guard(gina::NY_MARCH_OFF_S + 6.0);
    CHECK(a.size() == 9 && b.size() == 9);
    for (std::size_t i = 2; i < a.size(); ++i)
    {
        CHECK(a[i].facing == 1 && b[i].col > a[i].col);
    }
    CHECK(guard(gina::NY_MARCH_OFF_S + gina::NY_MARCH_S + 0.5).size() == 2);
}

// Only those on the screen, or just off it, at every moment.
static void testNobodyStraysFarOffTheScreen()
{
    for (double s = 0.0; s < NY_STORY_S; s += 0.1)
    {
        for (const Guardsman &g : guard(s))
        {
            CHECK(g.col >= -gina::NY_STRIDE && g.col <= COLS + gina::NY_STRIDE);
        }
    }
}

// A rocket now and then, more and more as midnight nears, a few while the
// bell strikes, and a sky full of them after it.
static void testMoreRocketsAsMidnightNears()
{
    using gina::rocketsPerS;
    CHECK(rocketsPerS(70.0) > 0.0);
    CHECK(rocketsPerS(70.0) < rocketsPerS(NY_STORY_S - 5.0));
    CHECK(rocketsPerS(NY_STORY_S - 5.0) <= rocketsPerS(5.0));
    CHECK(rocketsPerS(5.0) < rocketsPerS(22.0));
    auto sparks = [](double _from, double _to)
    {
        std::size_t n = 0;
        for (double s = _from; s < _to; s += 0.1)
        {
            n += gina::rockets(s, COLS, 20).size();
        }
        return n;
    };
    CHECK(sparks(60.0, 80.0) > 0);
    CHECK(sparks(20.0, 40.0) > 4 * sparks(60.0, 80.0));
}

static void testRocketsStayInTheSky()
{
    for (auto [c, r] : {std::pair{100, 20}, std::pair{40, 6}, std::pair{10, 2}})
    {
        for (double s = 0.0; s < NY_STORY_S; s += 0.2)
        {
            for (const gina::Spark &sp : gina::rockets(s, c, r))
            {
                CHECK(sp.col >= 0 && sp.col < c && sp.row >= 0 && sp.row < r);
            }
        }
    }
    CHECK(gina::rockets(25.0, 0, 20).empty());
}

// The same time of day is the same sky, whenever it is drawn; and a rocket
// goes on bursting across the strike, from one story into the next.
static void testTheSameTimeIsTheSameSky()
{
    const auto a = gina::rockets(86400.0 - 0.3, COLS, 20);
    const auto b = gina::rockets(86400.0 - 0.3, COLS, 20);
    CHECK(a.size() == b.size());
    for (std::size_t i = 0; i < a.size() && i < b.size(); ++i)
    {
        CHECK(a[i].col == b[i].col && a[i].row == b[i].row && a[i].glyph == b[i].glyph);
    }
    std::size_t across = 0;
    for (double t = 86400.0 * 3 - 0.05; t < 86400.0 * 3 + 0.5; t += 0.05)
    {
        across += gina::rockets(t, COLS, 20).size();
    }
    CHECK(across > 0);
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
    testTheClockStrikesTwelveAtMidnight();
    testTwelveStrokesThenQuiet();
    testTheHandsCreepUpToTwelve();
    testGodtNytaarAfterTheTwelfthStroke();
    testTheSentriesWalkTheirPosts();
    testTheNewGuardMarchesInAndHalts();
    testTwoOfThemRelieveTheSentries();
    testTheOldGuardMarchesOffToTheRight();
    testNobodyStraysFarOffTheScreen();
    testMoreRocketsAsMidnightNears();
    testRocketsStayInTheSky();
    testTheSameTimeIsTheSameSky();
    testAMoveSetsOffAShow();
    return ginatest::summary("newyear");
}
