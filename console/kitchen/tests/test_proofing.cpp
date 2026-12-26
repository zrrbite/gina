/*
 * The proofing box in the top bar: what tools/proofing.py says, the words for
 * it, and when to ask (docs/superpowers/specs/2026-12-26-proofing-box-design.md).
 */

#include "check.hpp"
#include "kitchen/proofing.hpp"

using State = kitchen::Proofing::State;

static void testTheScriptsLine()
{
    const auto p = kitchen::parseProofing("ok\t26.94\t25\t29\n");
    CHECK(p.has_value() && p->state == State::Ok && p->celsius == 26.94 && p->low == 25.0 &&
          p->high == 29.0);
    const auto fault = kitchen::parseProofing("fault\t-\t25\t29");
    CHECK(fault.has_value() && fault->state == State::Fault);
    const auto silent = kitchen::parseProofing("silent\t-\t25\t29\n");
    CHECK(silent.has_value() && silent->state == State::Silent);
}

static void testAnythingElseIsNoReading()
{
    for (const char *out :
         {"", "\n", "ok", "ok\t26.9", "ok\t26.9\t25", "ok\t-\t25\t29", "ok\tnan\t25\t29",
          "ok\t200\t25\t29", "ok\t26.9\t29\t25", "ok\t26.9\t25\t29\t", "warm\t26.9\t25\t29",
          "fault\t26.9\t25\t29", "26.9\t3\t0\n", "the proofing box at x didn't answer\n"})
    {
        CHECK(!kitchen::parseProofing(out).has_value());
    }
}

static void testTheText()
{
    const auto text = [](double _c) { return kitchen::proofingText({State::Ok, _c, 25.0, 29.0}); };
    CHECK(text(26.94) == "proof 26.9\xC2\xB0");
    CHECK(text(27.0) == "proof 27.0\xC2\xB0");
    CHECK(text(24.2) == "proof 24.2\xC2\xB0 cold");
    CHECK(text(29.6) == "proof 29.6\xC2\xB0 warm");
    CHECK(text(-0.04) == "proof 0.0\xC2\xB0 cold"); // never -0
    CHECK(text(-0.5) == "proof -0.5\xC2\xB0 cold");
    CHECK(kitchen::proofingText({State::Fault, 0.0, 25.0, 29.0}) == "proof sensor fault");
    CHECK(kitchen::proofingText({State::Silent, 0.0, 25.0, 29.0}) == "proof silent");
}

static void testWhatIsWrong()
{
    const auto wrong = [](double _c)
    { return kitchen::proofingWrong({State::Ok, _c, 25.0, 29.0}); };
    CHECK(!wrong(27.0));
    CHECK(!wrong(24.96)); // shown as 25.0
    CHECK(wrong(24.94));
    CHECK(!wrong(29.04));
    CHECK(wrong(29.06));
    CHECK(kitchen::proofingWrong({State::Fault, 0.0, 25.0, 29.0}));
    CHECK(kitchen::proofingWrong({State::Silent, 0.0, 25.0, 29.0}));
}

static void testItAsksThreeTimesAMinute()
{
    kitchen::ProofingSchedule s;
    CHECK(s.due(0.0));
    s.asked(0.0);
    CHECK(!s.due(500.0)); // one at a time
    s.answered(1.0, true);
    CHECK(!s.due(20.0));
    CHECK(s.due(21.0));
    s.asked(21.0);
    s.answered(22.0, false);
    CHECK(!s.due(81.0)); // the Mac is off: less often
    CHECK(s.due(82.0));
    CHECK(s.fresh(120.0));
    CHECK(!s.fresh(121.0)); // an old temperature isn't shown as now's
}

int main()
{
    testTheScriptsLine();
    testAnythingElseIsNoReading();
    testTheText();
    testWhatIsWrong();
    testItAsksThreeTimesAMinute();
    return ginatest::summary("proofing");
}
