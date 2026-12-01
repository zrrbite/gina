/*
 * A key held down, on a terminal that only says when keys go down.
 */

#include "check.hpp"
#include "gina/hold.hpp"

using gina::HeldKey;

static void testNothingIsHeldAtFirst()
{
    HeldKey k;
    CHECK(!k.held(0.0));
    CHECK(!k.held(100.0));
}

// A keyboard waits before it starts repeating (a quarter of a second on the
// Pi's console, more on a Mac), so one press has to count as held for longer
// than that, or the screen would flicker off before the first repeat.
static void testOnePressHoldsThroughTheWaitBeforeRepeats()
{
    HeldKey k;
    k.press(10.0);
    CHECK(k.held(10.0));
    CHECK(k.held(10.0 + HeldKey::FIRST_S - 0.01));
    CHECK(!k.held(10.0 + HeldKey::FIRST_S + 0.01));
}

// Once it repeats, the key is down for as long as the repeats keep coming,
// and up soon after the last one.
static void testRepeatsKeepItHeldAndTheirEndLetsGo()
{
    HeldKey k;
    k.press(0.0);
    double t = 0.25;
    for (; t < 5.0; t += 0.09)
    {
        k.press(t);
        CHECK(k.held(t + 0.08));
    }
    const double last = t - 0.09;
    CHECK(k.held(last + HeldKey::REPEAT_S - 0.01));
    CHECK(!k.held(last + HeldKey::REPEAT_S + 0.01));
}

// An early repeat doesn't cut the first press's time short.
static void testARepeatNeverShortensTheHold()
{
    HeldKey k;
    k.press(0.0);
    k.press(0.1);
    CHECK(k.held(HeldKey::FIRST_S - 0.01));
}

static void testLetGoAndPressedAgainStartsOver()
{
    HeldKey k;
    k.press(0.0);
    k.release();
    CHECK(!k.held(0.1));
    k.press(20.0);
    CHECK(k.held(20.0 + HeldKey::FIRST_S - 0.01));
}

int main()
{
    testNothingIsHeldAtFirst();
    testOnePressHoldsThroughTheWaitBeforeRepeats();
    testRepeatsKeepItHeldAndTheirEndLetsGo();
    testARepeatNeverShortensTheHold();
    testLetGoAndPressedAgainStartsOver();
    return ginatest::summary("hold");
}
