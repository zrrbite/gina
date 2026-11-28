/*
 * Yellow under the target, green within the tolerance, red over.
 */

#include "check.hpp"
#include "gina/zone.hpp"

using gina::Zone;
using gina::zoneFor;

static void testUnderTheToleranceIsUnder()
{
    CHECK(zoneFor(200.0, 250.0, 2.0) == Zone::Under);
    CHECK(zoneFor(247.9, 250.0, 2.0) == Zone::Under);
}

static void testWithinTheToleranceIsOnEitherSide()
{
    CHECK(zoneFor(248.0, 250.0, 2.0) == Zone::On);
    CHECK(zoneFor(250.0, 250.0, 2.0) == Zone::On);
    CHECK(zoneFor(252.0, 250.0, 2.0) == Zone::On);
}

static void testPastTheToleranceIsOver()
{
    CHECK(zoneFor(252.1, 250.0, 2.0) == Zone::Over);
}

int main()
{
    testUnderTheToleranceIsUnder();
    testWithinTheToleranceIsOnEitherSide();
    testPastTheToleranceIsOver();
    return ginatest::summary("zone");
}
