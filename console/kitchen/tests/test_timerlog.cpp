/*
 * The timers that are over (docs/superpowers/specs/2026-12-26-timer-log-design.md).
 */

#include "check.hpp"
#include "kitchen/timerlog.hpp"

using kitchen::Timer;
using kitchen::TimerLog;

static const Timer FOLD{"COIL FOLD 1", 3600, 13600.0}; // started at 10000
static const Timer OVEN{"OVEN", 1200, 12000.0};        // at 10800

static void testOneThatRangIsKept()
{
    TimerLog log;
    CHECK(!log.note({FOLD}, 10000.0));
    CHECK(!log.note({OVEN, FOLD}, 10800.0));
    CHECK(log.note({FOLD}, 12000.3));
    CHECK(log.all().size() == 1);
    CHECK(log.all()[0].step == "OVEN" && log.all()[0].startedAt == 10800.0);
    CHECK(log.all()[0].endedAt == 12000.0); // when it rang, not when it was seen
    CHECK(!log.note({FOLD}, 12001.0));      // once
}

static void testOneRemovedEndsThen()
{
    TimerLog log;
    log.note({FOLD}, 10000.0);
    CHECK(log.note({}, 11500.0));
    CHECK(log.all().size() == 1 && log.all()[0].endedAt == 11500.0);

    TimerLog slip;
    slip.note({FOLD}, 10000.0);
    CHECK(!slip.note({}, 10030.0)); // a wrong press
    CHECK(slip.all().empty());
}

static void testMutingIsNotAnEnd()
{
    TimerLog log;
    log.note({FOLD}, 10000.0);
    Timer muted = FOLD;
    muted.muted = true;
    CHECK(!log.note({muted}, 11000.0));
}

static void testTwoAlikeAreTwo()
{
    TimerLog log;
    log.note({FOLD, FOLD}, 10000.0);
    CHECK(log.note({FOLD}, 11500.0));
    CHECK(log.all().size() == 1);
    CHECK(log.note({}, 13600.0));
    CHECK(log.all().size() == 2);
}

// The console was off when it rang.
static void testARestartLosesNothing()
{
    TimerLog log;
    log.load({FOLD}, {{"OVEN", 10800.0, 12000.0}});
    CHECK(log.note({}, 20000.0));
    CHECK(log.all().size() == 2);
    CHECK(log.all()[1].step == "COIL FOLD 1" && log.all()[1].endedAt == 13600.0);
}

static void testOldOnesGo()
{
    TimerLog log;
    log.load({FOLD}, {{"OLD", 1000.0, 2000.0}, {"OVEN", 10800.0, 12000.0}});
    log.note({}, 2000.0 + TimerLog::KEEP_S + 5000.0);
    CHECK(log.all().size() == 2 && log.all()[0].step == "OVEN");
}

static void testTheFile()
{
    const std::string text = kitchen::formatTimerLog({{"COIL FOLD 1", 10000.4, 13600.0},
                                                      {"R\xC3\x98"
                                                       "D",
                                                       1.0, 2.0}});
    CHECK(text == "# timer log: started_at ended_at step\n10000 13600 COIL FOLD 1\n1 2 R\xC3\x98"
                  "D\n");
    const auto back = kitchen::parseTimerLog(text);
    CHECK(back.size() == 2 && back[0].step == "COIL FOLD 1" && back[0].endedAt == 13600.0);
    CHECK(kitchen::parseTimerLog("\nx 2 A\n5 4 BACKWARDS\n5 6\n5 6 OK\n").size() == 1);
}

int main()
{
    testOneThatRangIsKept();
    testOneRemovedEndsThen();
    testMutingIsNotAnEnd();
    testTwoAlikeAreTwo();
    testARestartLosesNothing();
    testOldOnesGo();
    testTheFile();
    return ginatest::summary("timerlog");
}
