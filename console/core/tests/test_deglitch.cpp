/*
 * The weight stream's one-sample glitches, dropped; real changes, kept.
 *
 * The glitch values are from the 2026-11-28 capture.
 */

#include "check.hpp"
#include "gina/deglitch.hpp"

#include <vector>

using gina::Deglitch;

static std::vector<uint32_t> run(const std::vector<uint32_t> &_in)
{
    Deglitch d;
    std::vector<uint32_t> out;
    for (uint32_t v : _in)
    {
        if (auto f = d.push(v))
        {
            out.push_back(*f);
        }
    }
    return out;
}

static void testNothingUntilThreeSamples()
{
    Deglitch d;
    CHECK(!d.push(26944).has_value());
    CHECK(!d.push(26944).has_value());
    CHECK(d.push(26944).has_value());
}

static void testASpikeUpIsDropped()
{
    const auto out = run({26945, 26946, 37767, 26946, 26945});
    for (uint32_t v : out)
    {
        CHECK(v < 27000);
    }
}

static void testASpikeDownIsDropped()
{
    const auto out = run({26945, 26946, 2994, 26945, 26946});
    for (uint32_t v : out)
    {
        CHECK(v > 26900);
    }
}

static void testAStepUpPassesThroughOneSampleLate()
{
    // Putting 209 g on: the filtered reading reaches the new level.
    const auto out = run({26944, 26944, 26944, 31472, 31474, 31472});
    CHECK(out.back() == 31472);
    CHECK(out.front() == 26944);
}

static void testResetForgetsTheWindow()
{
    Deglitch d;
    d.push(26944);
    d.push(26944);
    d.push(26944);
    d.reset();
    CHECK(!d.push(31472).has_value());
}

int main()
{
    testNothingUntilThreeSamples();
    testASpikeUpIsDropped();
    testASpikeDownIsDropped();
    testAStepUpPassesThroughOneSampleLate();
    testResetForgetsTheWindow();
    return ginatest::summary("deglitch");
}
