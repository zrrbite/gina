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

static void testNothingUntilTheWindowIsFull()
{
    Deglitch d;
    for (int i = 1; i < Deglitch::WINDOW; ++i)
    {
        CHECK(!d.push(26944).has_value());
    }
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

static void testATwoSampleGlitchIsDropped()
{
    // 2026-11-28 capture, t = 249.4 s: two bogus samples in a row, right after
    // one of the Gina's 0.5 s pauses. A 3-sample median let these through.
    const auto out = run({26946, 26945, 26946, 26945, 35658, 35658, 26945, 26946, 26945, 26946});
    CHECK(!out.empty());
    for (uint32_t v : out)
    {
        CHECK(v < 27000);
    }
}

static void testAStepUpPassesThroughTwoSamplesLate()
{
    // Putting 209 g on: the filtered reading reaches the new level on the
    // third sample at it.
    Deglitch d;
    for (int i = 0; i < Deglitch::WINDOW; ++i)
    {
        d.push(26944);
    }
    CHECK(d.push(31472) == 26944u);
    CHECK(d.push(31474) == 26944u);
    CHECK(d.push(31472) == 31472u);
}

static void testResetForgetsTheWindow()
{
    Deglitch d;
    for (int i = 0; i < Deglitch::WINDOW; ++i)
    {
        d.push(26944);
    }
    d.reset();
    CHECK(!d.push(31472).has_value());
}

int main()
{
    testNothingUntilTheWindowIsFull();
    testASpikeUpIsDropped();
    testASpikeDownIsDropped();
    testATwoSampleGlitchIsDropped();
    testAStepUpPassesThroughTwoSamplesLate();
    testResetForgetsTheWindow();
    return ginatest::summary("deglitch");
}
