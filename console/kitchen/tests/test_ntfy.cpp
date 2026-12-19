/*
 * A timer's push to a phone, through ntfy.sh: what it says and where it goes.
 */

#include "check.hpp"
#include "kitchen/ntfy.hpp"

using kitchen::NtfyPush;

static void testADoneTimerIsOnePush()
{
    const NtfyPush p =
        kitchen::ntfyDone("https://ntfy.sh", "kitchen-abc", {"FOLD", 1800, 0.0, false}, "14:05");
    CHECK(p.url == "https://ntfy.sh/kitchen-abc");
    CHECK(p.title == "FOLD done");
    CHECK(p.body == "30 min, started 14:05");
    CHECK(p.priority == "high"); // a timer is worth more than a default buzz
    CHECK(p.tags == "bread");    // ntfy shows it as a loaf
}

static void testALateOneSaysSo()
{
    const NtfyPush p =
        kitchen::ntfyDone("https://ntfy.sh", "kitchen-abc", {"BULK", 10800, 0.0, true}, "09:00");
    CHECK(p.title == "BULK done");
    CHECK(p.body == "3 h, started 09:00, ended while the console was off");
}

// A start is said too, quietly, so the phone shows what runs and till when.
// Stopping it gives the total, quietly: the record of the bake.
static void testAStoppedStopwatchSaysItsTotal()
{
    const NtfyPush p =
        kitchen::ntfyStopwatch("https://ntfy.sh", "kitchen-abc", {"DOUGH", 0.0}, 94445.0, "09:12");
    CHECK(p.url == "https://ntfy.sh/kitchen-abc");
    CHECK(p.title == "DOUGH: 26 h 14 min");
    CHECK(p.body == "started 09:12");
    CHECK(p.priority == "low");
    CHECK(p.tags == "stopwatch");
}

static void testAStartIsAQuietPush()
{
    const NtfyPush p =
        kitchen::ntfyStarted("https://ntfy.sh", "kitchen-abc", {"FOLD", 1800, 0.0}, "14:35");
    CHECK(p.url == "https://ntfy.sh/kitchen-abc");
    CHECK(p.title == "FOLD started");
    CHECK(p.body == "30 min, done at 14:35");
    CHECK(p.priority == "low"); // no sound: it was just started at the Pi
    CHECK(p.tags == "hourglass_flowing_sand");
}

static void testATestPush()
{
    const NtfyPush p = kitchen::ntfyTest("https://ntfy.sh", "kitchen-abc");
    CHECK(p.url == "https://ntfy.sh/kitchen-abc");
    CHECK(p.title == "Timer"); // the timer's, not the Gina's
    CHECK(p.body == "a test from the kitchen");
}

static void testTheServerKeepsOneSlash()
{
    CHECK(kitchen::ntfyTest("http://127.0.0.1:8099/", "t").url == "http://127.0.0.1:8099/t");
}

int main()
{
    testADoneTimerIsOnePush();
    testAStoppedStopwatchSaysItsTotal();
    testALateOneSaysSo();
    testAStartIsAQuietPush();
    testATestPush();
    testTheServerKeepsOneSlash();
    return ginatest::summary("ntfy");
}
