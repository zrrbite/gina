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

int main()
{
    testTheFactorThatMakesTheReferenceRightSize();
    testNoFactorFromNothing();
    testTheErrorIsAPercentOfTheKnownWeight();
    testTheLog();
    return ginatest::summary("calibration");
}
