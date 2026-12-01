/*
 * The calibration check, with the numbers from the 2026-11-28 capture: a
 * 209 g object moved the reading by 4530 counts at the Gina's 21728.
 */

#include "check.hpp"
#include "gina/calibration.hpp"

static void testTheFactorThatMakesTheReferenceRightSize()
{
    CHECK(gina::factorFor(4530, 209) == 21675); // 4530 * 1000 / 209 = 21674.6
    CHECK(gina::factorFor(21728, 1000) == 21728);
}

static void testNoFactorFromNothing()
{
    CHECK(gina::factorFor(0, 209) == 0);  // nothing on the scale
    CHECK(gina::factorFor(4530, 0) == 0); // no known weight
    CHECK(gina::factorFor(-4530, 209) == 0);
}

static void testTheErrorIsAPercentOfTheKnownWeight()
{
    NEAR(gina::errorPercent(208.5, 209.0), -0.239, 0.001);
    NEAR(gina::errorPercent(210.0, 200.0), 5.0, 1e-9);
    NEAR(gina::errorPercent(5.0, 0.0), 0.0, 1e-9);
}

static void testTheLog()
{
    CHECK(gina::checksHeader() == "when,known_g,measured_g,counts_per_kg,error_pct,action\n");
    gina::CheckRecord r;
    r.when = "2026-11-28 17:20";
    r.knownG = 209.0;
    r.measuredG = 208.48;
    r.countsPerKg = 21728;
    r.action = "check";
    CHECK(gina::formatCheck(r) == "2026-11-28 17:20,209.0,208.5,21728,-0.25,check\n");
}

// The calibration screen starts from the weight used last time: most
// kitchens have one reference weight.
static void testTheLastKnownWeightComesFromTheLog()
{
    CHECK(gina::lastKnownWeight("") == 0.0);
    CHECK(gina::lastKnownWeight(gina::checksHeader()) == 0.0);
    const std::string log = gina::checksHeader() +
                            "2026-11-28 17:20,209.0,208.5,21728,-0.24,check\n"
                            "2026-11-29 08:02,500.0,498.1,21728,-0.38,calibrate\n";
    NEAR(gina::lastKnownWeight(log), 500.0, 1e-9);
    NEAR(gina::lastKnownWeight(log + "\n"), 500.0, 1e-9);
    CHECK(gina::lastKnownWeight("nonsense\n") == 0.0);
}

// Typing the known weight: digits, one point, one decimal; Backspace erases.
static void testTypingAWeight()
{
    std::string t;
    for (const char c : std::string("209.5"))
    {
        CHECK(gina::editGrams(t, c));
    }
    CHECK(t == "209.5");
    CHECK(!gina::editGrams(t, '7')); // one decimal is what the scale shows
    CHECK(!gina::editGrams(t, '.'));
    CHECK(t == "209.5");
    CHECK(gina::editGrams(t, 0x7f));
    CHECK(gina::editGrams(t, '\b'));
    CHECK(t == "209");
    CHECK(!gina::editGrams(t, '0')); // 2000 g is the most a known weight may be
    CHECK(t == "209");
    CHECK(!gina::editGrams(t, 'x'));
    CHECK(!gina::editGrams(t, ' '));

    std::string empty;
    CHECK(!gina::editGrams(empty, 0x7f)); // nothing to erase
    CHECK(!gina::editGrams(empty, '.'));  // a weight starts with a digit
    CHECK(empty.empty());
}

static void testATypedWeightIsGramsWhenTheScaleCanBeSetFromIt()
{
    CHECK(gina::typedGrams("") == 0.0);
    CHECK(gina::typedGrams("5") == 0.0); // too light to calibrate from
    NEAR(gina::typedGrams("10"), 10.0, 1e-9);
    NEAR(gina::typedGrams("209.5"), 209.5, 1e-9);
    NEAR(gina::typedGrams("2000"), 2000.0, 1e-9);
    CHECK(gina::typedGrams("2001") == 0.0);
}

int main()
{
    testTheLastKnownWeightComesFromTheLog();
    testTypingAWeight();
    testATypedWeightIsGramsWhenTheScaleCanBeSetFromIt();
    testTheFactorThatMakesTheReferenceRightSize();
    testNoFactorFromNothing();
    testTheErrorIsAPercentOfTheKnownWeight();
    testTheLog();
    return ginatest::summary("calibration");
}
