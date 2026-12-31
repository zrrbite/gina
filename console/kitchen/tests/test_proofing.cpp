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

// Readings every 20 s from _from to _to; how many times the phone is told.
static int told(kitchen::ColdWatch &_w, double _from, double _to, double _celsius, bool _baking)
{
    int n = 0;
    for (double t = _from; t < _to; t += 20.0)
    {
        n += _w.cold(t, {State::Ok, _celsius, 25.0, 29.0}, _baking) ? 1 : 0;
    }
    return n;
}

static void testAColdBoxIsToldOnce()
{
    kitchen::ColdWatch w;
    CHECK(told(w, 0.0, 600.0, 24.0, true) == 0);
    CHECK(told(w, 600.0, 620.0, 24.0, true) == 1);
    CHECK(told(w, 620.0, 9000.0, 24.0, true) == 0);
    // To and fro around the limit is the same time; right for a while, it isn't.
    CHECK(told(w, 9000.0, 9100.0, 25.0, true) == 0);
    CHECK(told(w, 9100.0, 12000.0, 24.9, true) == 0);
    CHECK(told(w, 12000.0, 12700.0, 27.0, true) == 0);
    CHECK(told(w, 12700.0, 14000.0, 24.9, true) == 1);
}

static void testALidLiftedIsNotCold()
{
    kitchen::ColdWatch w;
    CHECK(told(w, 0.0, 500.0, 23.0, true) == 0);
    CHECK(told(w, 500.0, 520.0, 25.0, true) == 0);
    CHECK(told(w, 520.0, 1100.0, 23.0, true) == 0);
    CHECK(told(w, 1100.0, 1140.0, 23.0, true) == 1);
    CHECK(told(w, 1140.0, 9000.0, 24.96, true) == 0); // shown as 25.0
    kitchen::ColdWatch warm;
    CHECK(told(warm, 0.0, 5000.0, 31.0, true) == 0);
}

// The same, of one that is too warm.
static int toldWarm(kitchen::ColdWatch &_w, double _from, double _to, double _celsius, bool _baking)
{
    int n = 0;
    for (double t = _from; t < _to; t += 20.0)
    {
        n += _w.warm(t, {State::Ok, _celsius, 25.0, 29.0}, _baking) ? 1 : 0;
    }
    return n;
}

static void testABoxReaching27IsToldAtOnce()
{
    using State = kitchen::Proofing::State;
    const auto at = [](kitchen::NearWatch &_w, double _celsius, bool _on = true)
    { return _w.near({State::Ok, _celsius, 25.0, 28.0}, _on); };
    kitchen::NearWatch w;
    CHECK(!at(w, 26.94)); // shown as 26.9
    CHECK(at(w, 26.96));  // shown as 27.0: at once
    CHECK(!at(w, 27.4));
    CHECK(!at(w, 26.8)); // to and fro is the same time
    CHECK(!at(w, 27.1));
    CHECK(!at(w, 26.5)); // half a degree below: the next is a new time
    CHECK(at(w, 27.0));
    CHECK(!w.near({State::Fault, 40.0, 25.0, 28.0}, true));
    kitchen::NearWatch empty;
    CHECK(!at(empty, 27.5, false)); // nothing is in it
    CHECK(at(empty, 27.5));         // and then there is
    CHECK(!at(empty, 27.5, false));
    CHECK(at(empty, 27.5)); // each bake has its own
    kitchen::NearWatch narrow;
    CHECK(!narrow.near({State::Ok, 27.5, 24.0, 27.0}, true)); // too warm says that
}

static void testAWarmBoxIsToldOnce()
{
    kitchen::ColdWatch w;
    CHECK(toldWarm(w, 0.0, 600.0, 31.0, true) == 0); // fresh hot water, for a while
    CHECK(toldWarm(w, 600.0, 620.0, 31.0, true) == 1);
    CHECK(toldWarm(w, 620.0, 9000.0, 31.0, true) == 0);
    CHECK(toldWarm(w, 9000.0, 9100.0, 29.0, true) == 0); // to and fro is the same time
    CHECK(toldWarm(w, 9100.0, 12000.0, 29.1, true) == 0);
    CHECK(toldWarm(w, 12000.0, 12700.0, 27.0, true) == 0);
    CHECK(toldWarm(w, 12700.0, 14000.0, 29.1, true) == 1);
    kitchen::ColdWatch shown;
    CHECK(toldWarm(shown, 0.0, 9000.0, 29.04, true) == 0); // shown as 29.0
    kitchen::ColdWatch cold;
    CHECK(toldWarm(cold, 0.0, 5000.0, 20.0, true) == 0); // that is the other watch's
    kitchen::ColdWatch empty;
    CHECK(toldWarm(empty, 0.0, 9000.0, 35.0, false) == 0); // nothing is in it
    CHECK(kitchen::proofingWarm({State::Ok, 29.1, 25.0, 29.0}));
    CHECK(!kitchen::proofingWarm({State::Ok, 29.0, 25.0, 29.0}));
    CHECK(!kitchen::proofingWarm({State::Fault, 40.0, 25.0, 29.0}));
}

static void testOnlyDuringABake()
{
    kitchen::ColdWatch w;
    CHECK(told(w, 0.0, 9000.0, 20.0, false) == 0);
    CHECK(told(w, 9000.0, 9600.0, 20.0, true) == 0); // counted from the bake's start
    CHECK(told(w, 9600.0, 9620.0, 20.0, true) == 1);
    // Rung, and the next step yet to be started: for half an hour.
    kitchen::ColdWatch rung;
    rung.rang(100.0);
    CHECK(told(rung, 100.0, 800.0, 24.0, false) == 1);
    kitchen::ColdWatch over;
    over.rang(100.0);
    CHECK(told(over, 1400.0, 9000.0, 24.0, false) == 0);
}

static void testWithoutReadingsNothingIsKnown()
{
    kitchen::ColdWatch w;
    CHECK(told(w, 0.0, 500.0, 24.0, true) == 0);
    CHECK(!w.cold(510.0, {State::Silent, 0.0, 25.0, 29.0}, true));
    CHECK(told(w, 600.0, 620.0, 24.0, true) == 1); // a short silence changes nothing
    kitchen::ColdWatch away;
    CHECK(told(away, 0.0, 500.0, 24.0, true) == 0);
    CHECK(told(away, 5000.0, 5020.0, 24.0, true) == 0);
}

// Every second from _from to _to; how many times the phone is told.
static int quiet(kitchen::SilentWatch &_w, double _from, double _to, bool _on)
{
    int n = 0;
    for (double t = _from; t < _to; t += 1.0)
    {
        n += _w.silent(t, _on) ? 1 : 0;
    }
    return n;
}

static void heard(kitchen::SilentWatch &_w, double _from, double _to)
{
    for (double t = _from; t < _to; t += 20.0)
    {
        CHECK(!_w.silent(t, true));
        _w.heard(t);
    }
}

static void testReadingsThatStopAreToldOnce()
{
    kitchen::SilentWatch w;
    heard(w, 0.0, 1000.0); // the last at 980
    CHECK(quiet(w, 1000.0, 1580.0, true) == 0);
    CHECK(quiet(w, 1580.0, 1581.0, true) == 1);
    CHECK(quiet(w, 1581.0, 9000.0, true) == 0);
    // One reading, and silent again: the same time. Back for a while, it isn't.
    w.heard(9000.0);
    CHECK(quiet(w, 9000.0, 12000.0, true) == 0);
    heard(w, 12000.0, 12800.0);
    CHECK(quiet(w, 12800.0, 14000.0, true) == 1);
}

static void testSilenceMattersOnlyWithSomethingInTheBox()
{
    kitchen::SilentWatch w;
    CHECK(quiet(w, 0.0, 9000.0, false) == 0);
    // The computer slept all along: counted from the bake's start.
    CHECK(quiet(w, 9000.0, 9600.0, true) == 0);
    CHECK(quiet(w, 9600.0, 9700.0, true) == 1);
    CHECK(quiet(w, 9700.0, 9800.0, false) == 0);
    CHECK(quiet(w, 9800.0, 10500.0, true) == 1); // another bake
}

static void testTheBoxIsOnForAWhileAfterAStep()
{
    kitchen::ColdWatch w;
    CHECK(w.on(0.0, true) && !w.on(0.0, false));
    w.rang(100.0);
    CHECK(w.on(1800.0, false) && !w.on(1900.0, false));
}

int main()
{
    testReadingsThatStopAreToldOnce();
    testSilenceMattersOnlyWithSomethingInTheBox();
    testTheBoxIsOnForAWhileAfterAStep();
    testAColdBoxIsToldOnce();
    testALidLiftedIsNotCold();
    testAWarmBoxIsToldOnce();
    testABoxReaching27IsToldAtOnce();
    testOnlyDuringABake();
    testWithoutReadingsNothingIsKnown();
    testTheScriptsLine();
    testAnythingElseIsNoReading();
    testTheText();
    testWhatIsWrong();
    testItAsksThreeTimesAMinute();
    return ginatest::summary("proofing");
}
