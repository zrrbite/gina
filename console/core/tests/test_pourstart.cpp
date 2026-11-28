/*
 * Telling a kettle pour from everything else that lands on the scale.
 *
 * Readings are built at the real calibration (21728 counts/kg) on top of the
 * empty Gina's 26944 counts, as in the session tests.
 */

#include "check.hpp"
#include "gina/pourstart.hpp"

#include <cmath>
#include <optional>

using gina::PourDetector;
using gina::PourStart;

static uint32_t raw(double _grams)
{
    return static_cast<uint32_t>(std::lround(26944 + _grams * 21.728));
}

// Feeds _grams(t) every 0.1 s from _from to _to inclusive; the first pour
// reported, if any.
template <typename F>
static std::optional<PourStart> feed(PourDetector &_d, F _grams, double _from, double _to)
{
    std::optional<PourStart> first;
    for (double t = _from; t <= _to + 1e-9; t += 0.1)
    {
        const double g = _grams(t);
        const auto p = _d.update(t, g, raw(g));
        if (p && !first)
        {
            first = p;
        }
    }
    return first;
}

static PourDetector atZero()
{
    PourDetector d;
    d.reset(0.0, 0.0, raw(0.0));
    return d;
}

static void testAPourIsCaughtAndDatedFromItsFirstWater()
{
    PourDetector d = atZero();
    CHECK(!feed(d, [](double) { return 0.0; }, 0.1, 3.0));
    // 6 g/s from 3.0 s: 2.4 g at 3.4 s is the first water over 2 g, and
    // 20.4 g at 6.4 s makes it a pour.
    const auto pour = [](double _t) { return 6.0 * (_t - 3.0); };
    CHECK(!feed(d, pour, 3.1, 6.3));
    const auto p = d.update(6.4, pour(6.4), raw(pour(6.4)));
    CHECK(p.has_value());
    if (p)
    {
        NEAR(p->t, 3.4, 1e-6);
        NEAR(p->levelG, 0.0, 1e-9);
        CHECK(p->levelRaw == raw(0.0));
    }
}

static void testCoffeeStopsShortAndBecomesTheLevel()
{
    PourDetector d = atZero();
    // 15.4 g of coffee in half a second, then still.
    const auto coffee = [](double _t)
    {
        return _t < 1.0 ? 0.0 : _t < 1.5 ? 30.8 * (_t - 1.0) : 15.4;
    };
    CHECK(!feed(d, coffee, 0.1, 4.0));
    // Then water at 6 g/s from 4.0 s, on top of it.
    const auto water = [](double _t) { return 15.4 + 6.0 * (_t - 4.0); };
    const auto p = feed(d, water, 4.1, 10.0);
    CHECK(p.has_value());
    if (p)
    {
        NEAR(p->t, 4.4, 1e-6); // 17.8 g: the first over 2 g above the coffee
        NEAR(p->levelG, 15.4, 1e-9);
        CHECK(p->levelRaw == raw(15.4));
    }
}

static void testACupSetDownIsNotAPour()
{
    PourDetector d = atZero();
    // The carafe, 300 g, all at once.
    const auto cup = [](double _t) { return _t < 1.0 ? 0.0 : 300.0; };
    CHECK(!feed(d, cup, 0.1, 6.0));
    // Once it has sat still, a pour on top of it is caught from there.
    const auto water = [](double _t) { return 300.0 + 6.0 * (_t - 6.0); };
    const auto p = feed(d, water, 6.1, 12.0);
    CHECK(p.has_value());
    if (p)
    {
        NEAR(p->levelG, 300.0, 1e-9);
    }
}

static void testARiseThatFallsBackIsNotAPour()
{
    PourDetector d = atZero();
    // A hand leaning on it: up to 15 g and back, slowly.
    const auto lean = [](double _t)
    { return _t < 3.0 ? 5.0 * _t : std::max(0.0, 15.0 - 5.0 * (_t - 3.0)); };
    CHECK(!feed(d, lean, 0.1, 10.0));
}

static void testWeightTakenOffSetsALowerLevel()
{
    PourDetector d;
    d.reset(0.0, 300.0, raw(300.0)); // the carafe was on at the reset
    const auto off = [](double _t) { return _t < 1.0 ? 300.0 : 50.0; };
    CHECK(!feed(d, off, 0.1, 4.0));
    const auto water = [](double _t) { return 50.0 + 6.0 * (_t - 4.0); };
    const auto p = feed(d, water, 4.1, 10.0);
    CHECK(p.has_value());
    if (p)
    {
        NEAR(p->levelG, 50.0, 1e-9);
    }
}

static void testAPourIsReportedOnceUntilTheNextReset()
{
    PourDetector d = atZero();
    const auto pour = [](double _t) { return 6.0 * _t; };
    CHECK(feed(d, pour, 0.1, 5.0).has_value());
    CHECK(!feed(d, pour, 5.1, 20.0)); // still pouring: already reported
    d.reset(20.0, pour(20.0), raw(pour(20.0)));
    const auto more = [](double _t) { return 120.0 + 6.0 * (_t - 20.0); };
    CHECK(feed(d, more, 20.1, 25.0).has_value());
}

int main()
{
    testAPourIsCaughtAndDatedFromItsFirstWater();
    testCoffeeStopsShortAndBecomesTheLevel();
    testACupSetDownIsNotAPour();
    testARiseThatFallsBackIsNotAPour();
    testWeightTakenOffSetsALowerLevel();
    testAPourIsReportedOnceUntilTheNextReset();
    return ginatest::summary("pourstart");
}
