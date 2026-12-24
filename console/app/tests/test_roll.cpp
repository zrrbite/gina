#include "../../core/tests/check.hpp"
#include "roll.hpp"

#include <cmath>

using gina::roll;

static void testItRollsTowardsTheChosenOne()
{
    double at = 0.0;
    roll(at, 1.0, 0.05);
    CHECK(std::fabs(at - 0.7) < 1e-9); // 14 a second of what is left
    roll(at, 1.0, 0.05);
    CHECK(std::fabs(at - 0.91) < 1e-9);
    // Up a list as down it.
    at = 3.0;
    roll(at, 2.0, 0.05);
    CHECK(std::fabs(at - 2.3) < 1e-9);
}

static void testItComesToRestExactly()
{
    double at = 0.0;
    int frames = 0;
    while (at != 5.0 && frames < 100)
    {
        const double before = at;
        roll(at, 5.0, 0.02);
        CHECK(at > before && at <= 5.0); // never past it
        ++frames;
    }
    CHECK(at == 5.0);
    CHECK(frames < 25); // half a second
    roll(at, 5.0, 0.02);
    CHECK(at == 5.0);
}

static void testALongFrameLandsOnIt()
{
    double at = 0.0;
    roll(at, 4.0, 0.5); // a slow frame doesn't throw it past
    CHECK(at == 4.0);
}

static void testNoTimeNoMove()
{
    double at = 1.5;
    roll(at, 4.0, 0.0);
    CHECK(at == 1.5);
}

int main()
{
    testItRollsTowardsTheChosenOne();
    testItComesToRestExactly();
    testALongFrameLandsOnIt();
    testNoTimeNoMove();
    return ginatest::summary("roll");
}
