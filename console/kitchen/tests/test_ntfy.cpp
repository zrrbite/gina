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

// A muted timer's start says so: it is the phone alone that will be told.
// Its end is the push any timer's is, at the priority that rings the phone.
static void testAMutedTimersPushes()
{
    kitchen::Timer t{"FOLD", 1800, 0.0};
    t.muted = true;
    const NtfyPush started = kitchen::ntfyStarted("https://ntfy.sh", "kitchen-abc", t, "14:35");
    CHECK(started.body == "30 min, done at 14:35, muted: only this phone is told");
    CHECK(started.priority == "low");
    kitchen::TimerDone d{"FOLD", 1800, 0.0, false};
    d.muted = true;
    const NtfyPush done = kitchen::ntfyDone("https://ntfy.sh", "kitchen-abc", d, "14:05");
    CHECK(done.title == "FOLD done");
    CHECK(done.body == "30 min, started 14:05");
    CHECK(done.priority == "high");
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

static void testAColdBoxsPush()
{
    const NtfyPush p = kitchen::ntfyCold("https://ntfy.sh", "kitchen-abc",
                                         {kitchen::Proofing::State::Ok, 24.58, 25.0, 29.0});
    CHECK(p.url == "https://ntfy.sh/kitchen-abc");
    CHECK(p.title == "PROOFING BOX too cold");
    CHECK(p.body == "24.6\xC2\xB0, below 25\xC2\xB0 for 10 min");
    CHECK(p.priority == "high");
    CHECK(p.tags == "snowflake");
}

static void testAWarmBoxsPush()
{
    const NtfyPush p = kitchen::ntfyWarm("https://ntfy.sh", "kitchen-abc",
                                         {kitchen::Proofing::State::Ok, 29.62, 25.0, 29.0});
    CHECK(p.url == "https://ntfy.sh/kitchen-abc");
    CHECK(p.title == "PROOFING BOX too warm");
    const NtfyPush n = kitchen::ntfyNear("https://ntfy.sh", "kitchen-abc",
                                         {kitchen::Proofing::State::Ok, 27.06, 25.0, 28.0});
    CHECK(n.title == "PROOFING BOX at 27\xC2\xB0");
    CHECK(n.body == "27.1\xC2\xB0 now: above 28\xC2\xB0 is too warm");
    CHECK(n.priority == "high");
    CHECK(p.body == "29.6\xC2\xB0, above 29\xC2\xB0 for 10 min");
    CHECK(p.priority == "high");
    CHECK(p.tags == "thermometer");
}

static void testTheSilentBoxsPush()
{
    using State = kitchen::Proofing::State;
    const auto push = [](const std::optional<kitchen::Proofing> &_last)
    { return kitchen::ntfySilent("https://ntfy.sh", "kitchen-abc", _last); };
    const NtfyPush p = push(std::nullopt);
    CHECK(p.url == "https://ntfy.sh/kitchen-abc");
    CHECK(p.title == "PROOFING BOX no readings");
    CHECK(p.body == "no answer for 10 min: is the computer its sensor is on awake?");
    CHECK(p.priority == "high" && p.tags == "warning");
    CHECK(push(kitchen::Proofing{State::Silent, 0.0, 25.0, 29.0}).body ==
          "nothing from the sensor for 10 min: is its dock plugged in?");
    CHECK(push(kitchen::Proofing{State::Fault, 0.0, 25.0, 29.0}).body ==
          "a sensor fault for 10 min: a wire may be off");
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

// A timer's message is the push's first line.
static void testThePushSaysTheMessage()
{
    kitchen::TimerDone d{"SKOLE", 1200, 0.0, false};
    d.message = "Nu skal I gå i skole";
    const kitchen::NtfyPush p = kitchen::ntfyDone("https://ntfy.sh", "kitchen-abc", d, "07:40");
    CHECK(p.title == "SKOLE done");
    CHECK(p.body.rfind("Nu skal I gå i skole\n", 0) == 0);
    CHECK(p.body.find("20 min, started 07:40") != std::string::npos);
}

// A done push that fails is tried again for about ten minutes.
static void testAFailedPushIsTriedAgain()
{
    CHECK(kitchen::pushRetryAfter(1) == 5.0);
    CHECK(kitchen::pushRetryAfter(2) == 10.0);
    CHECK(kitchen::pushRetryAfter(4) == 40.0);
    CHECK(kitchen::pushRetryAfter(5) == 60.0);
    double total = 0.0;
    int tries = 1;
    while (const auto wait = kitchen::pushRetryAfter(tries))
    {
        total += *wait;
        ++tries;
        if (tries > 100)
        {
            break;
        }
    }
    CHECK(tries == 14);
    CHECK(total >= 540.0 && total <= 660.0);
    CHECK(!kitchen::pushRetryAfter(0));
    CHECK(!kitchen::pushRetryAfter(1000));
}

int main()
{
    testAFailedPushIsTriedAgain();
    testADoneTimerIsOnePush();
    testAStoppedStopwatchSaysItsTotal();
    testALateOneSaysSo();
    testAStartIsAQuietPush();
    testAColdBoxsPush();
    testAWarmBoxsPush();
    testTheSilentBoxsPush();
    testATestPush();
    testTheServerKeepsOneSlash();
    testThePushSaysTheMessage();
    testAMutedTimersPushes();
    return ginatest::summary("ntfy");
}
