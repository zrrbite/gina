/*
 * The timers of the timer mode: the steps of a bake, three at a time.
 */

#include "check.hpp"
#include "kitchen/timers.hpp"

using kitchen::Timer;
using kitchen::Timers;
using kitchen::TimerStart;

static void testAStartedTimerCountsDown()
{
    Timers t;
    CHECK(t.start("FOLD", 1800, 1000.0) == TimerStart::Started);
    CHECK(t.all().size() == 1);
    if (!t.all().empty())
    {
        NEAR(t.all()[0].endsAt, 2800.0, 1e-9);
    }
    CHECK(kitchen::formatLeft(2800.0 - 1750.0) == "17:30");
    CHECK(t.any());
}

// Martin: "when we create a new timer let that be the new focus". The list is
// soonest first, so a new one can land anywhere in it: start says where.
static void testAStartSaysWhereTheTimerWent()
{
    Timers t;
    std::size_t at = 99;
    CHECK(t.start("FOLD", 1800, 1000.0, &at) == TimerStart::Started);
    CHECK(at == 0);
    CHECK(t.start("PROOF", 3600, 1000.0, &at) == TimerStart::Started);
    CHECK(at == 1);
    CHECK(t.start("OVEN", 600, 1000.0, &at) == TimerStart::Started); // ends first
    CHECK(at == 0);
    CHECK(t.all()[at].step == "OVEN");
    at = 99;
    CHECK(t.start("FOURTH", 60, 1000.0, &at) == TimerStart::Full);
    CHECK(at == 99); // nowhere
}

static void testTheSameStepCanRunTwice()
{
    Timers t;
    t.start("FOLD", 1800, 0.0);
    CHECK(t.start("FOLD", 1800, 10.0) == TimerStart::Started);
    CHECK(t.all().size() == 2);
}

static void testThreeAtMost()
{
    Timers t;
    CHECK(t.start("FOLD", 1800, 0.0) == TimerStart::Started);
    CHECK(t.start("BULK", 10800, 0.0) == TimerStart::Started);
    CHECK(t.start("PROOF", 3600, 0.0) == TimerStart::Started);
    CHECK(t.start("LEVAIN", 18000, 0.0) == TimerStart::Full);
    CHECK(t.all().size() == 3);
}

static void testStoppingOneOfThem()
{
    Timers t;
    t.start("BULK", 10800, 0.0);
    t.start("FOLD", 1800, 0.0); // soonest: first
    CHECK(t.stop(0));
    CHECK(t.all().size() == 1 && t.all()[0].step == "BULK");
    CHECK(!t.stop(1)); // there is no second
    CHECK(t.stop(0));
    CHECK(!t.any());
}

static void testDueComesOutSoonestFirst()
{
    Timers t;
    t.start("BULK", 10800, 0.0);
    t.start("FOLD", 1800, 0.0);
    t.start("AUTOLYSE", 2700, 0.0);
    CHECK(t.all().size() == 3 && t.all()[0].step == "FOLD");
    CHECK(t.due(1799.0).empty());
    const auto d = t.due(2800.0);
    CHECK(d.size() == 2);
    CHECK(d.size() == 2 && d[0].step == "FOLD" && d[1].step == "AUTOLYSE");
    CHECK(t.all().size() == 1 && t.all()[0].step == "BULK");
}

static void testTheBarIsSoonestFirst()
{
    const std::vector<Timer> t = {{"BULK", 10800, 9660.0}, {"FOLD", 1800, 750.0}};
    CHECK(kitchen::timerBar(t, 0.0, 80) == "FOLD 12:30 · BULK 2:41:00");
    CHECK(kitchen::timerBar(t, 0.0, 12) == "FOLD 12:30");
    CHECK(kitchen::timerBar(t, 0.0, 5).empty());
    CHECK(kitchen::timerBar({}, 0.0, 80).empty());
}

static void testTimeLeftRoundsUp()
{
    CHECK(kitchen::formatLeft(0.2) == "0:01");
    CHECK(kitchen::formatLeft(0.0) == "0:00");
    CHECK(kitchen::formatLeft(-5.0) == "0:00");
    CHECK(kitchen::formatLeft(3599.0) == "59:59");
    CHECK(kitchen::formatLeft(3599.5) == "1:00:00");
    CHECK(kitchen::formatLeft(9660.0) == "2:41:00");
}

static void testLengthsReadNaturally()
{
    CHECK(kitchen::formatLength(45) == "45 min");
    CHECK(kitchen::formatLength(180) == "3 h");
    CHECK(kitchen::formatLength(90) == "1 h 30 min");
    CHECK(kitchen::formatLength(720) == "12 h");
}

static void testTheArrowsStepTheTime()
{
    CHECK(kitchen::adjustMinutes(30, +1) == 35);
    CHECK(kitchen::adjustMinutes(60, +1) == 75);
    CHECK(kitchen::adjustMinutes(75, -1) == 60);
    CHECK(kitchen::adjustMinutes(60, -1) == 55);
    // Under 10 minutes a minute at a time: a pizza takes 7 (Martin's own
    // timers start from NEW TIMER).
    CHECK(kitchen::adjustMinutes(5, -1) == 4);
    CHECK(kitchen::adjustMinutes(1, -1) == 1);
    CHECK(kitchen::adjustMinutes(9, +1) == 10);
    CHECK(kitchen::adjustMinutes(10, +1) == 15);
    CHECK(kitchen::adjustMinutes(15, -1) == 10);
    CHECK(kitchen::adjustMinutes(10, -1) == 9);
    CHECK(kitchen::adjustMinutes(1440, +1) == 1440);
    CHECK(kitchen::adjustMinutes(1430, +1) == 1440);
}

static void testTimersSurviveTheFile()
{
    const std::vector<Timer> t = {{"FOLD", 1800, 2800.0}, {"BENCH REST", 1200, 4000.0}};
    const auto back = kitchen::parseTimers(kitchen::formatTimers(t));
    CHECK(back.size() == 2);
    for (std::size_t i = 0; i < 2 && i < back.size(); ++i)
    {
        CHECK(back[i].step == t[i].step);
        CHECK(back[i].lengthS == t[i].lengthS);
        NEAR(back[i].endsAt, t[i].endsAt, 1e-9);
    }
}

static void testABadLineIsSkipped()
{
    const auto t = kitchen::parseTimers("# timers\nx y\n0 50 FOLD\n1800 2800\n1800 2800 FOLD\n");
    CHECK(t.size() == 1);
    CHECK(t.size() == 1 && t[0].step == "FOLD");
}

static void testTheFileKeepsTheThreeSoonest()
{
    Timers t;
    t.set({{"FOLD", 1800, 900.0},
           {"FOLD", 1800, 800.0},
           {"BULK", 10800, 5000.0},
           {"LEVAIN", 18000, 9000.0}});
    CHECK(t.all().size() == 3);
    CHECK(t.all().size() == 3 && t.all()[0].endsAt == 800.0 && t.all()[2].step == "BULK");
}

static void testAnOwnTitleIsCleanedUp()
{
    CHECK(kitchen::timerTitle("oven") == "OVEN");
    CHECK(kitchen::timerTitle("  pizza  oven ") == "PIZZA OVEN");
    CHECK(kitchen::timerTitle("rye #2!") == "RYE 2");
    CHECK(kitchen::timerTitle("a-very-long-title-indeed") == "A-VERY-LONG-TITL"); // 16 at most
    CHECK(kitchen::timerTitle("!!!").empty());
}

using kitchen::RecentTimer;

static void testRecentsComeNewestFirst()
{
    std::vector<RecentTimer> r;
    r = kitchen::addRecent(r, {"FOLD", 30});
    r = kitchen::addRecent(r, {"OVEN", 40});
    CHECK(r.size() == 2 && r[0].title == "OVEN" && r[1].title == "FOLD");
}

static void testARecentIsNotRepeated()
{
    std::vector<RecentTimer> r = {{"OVEN", 40}, {"FOLD", 30}};
    r = kitchen::addRecent(r, {"FOLD", 30}); // again: to the top, not twice
    CHECK(r.size() == 2 && r[0].title == "FOLD" && r[1].title == "OVEN");
    r = kitchen::addRecent(r, {"FOLD", 35}); // another time is another recent
    CHECK(r.size() == 3 && r[0].minutes == 35);
}

static void testFiveRecentsAtMost()
{
    std::vector<RecentTimer> r;
    for (int m = 5; m <= 35; m += 5)
    {
        r = kitchen::addRecent(r, {"FOLD", m});
    }
    CHECK(r.size() == 5);
    CHECK(r.size() == 5 && r[0].minutes == 35 && r[4].minutes == 15);
}

static void testRecentsSurviveTheFile()
{
    const std::vector<RecentTimer> r = {{"PIZZA OVEN", 40}, {"FOLD", 30}};
    const auto back = kitchen::parseRecents(kitchen::formatRecents(r));
    CHECK(back.size() == 2);
    CHECK(back.size() == 2 && back[0].title == "PIZZA OVEN" && back[0].minutes == 40 &&
          back[1].title == "FOLD" && back[1].minutes == 30);
    CHECK(kitchen::parseRecents("# x\n0 FOLD\n30\n30 FOLD\n").size() == 1);
}

// The timer list, top to bottom: what runs, a new one of your own, a
// stopwatch to start, what ran lately, the steps.
// Martin: the steps (BULK and the rest) leave the timer mode for a baking
// mode of their own; the list is the running timers, NEW TIMER, STOPWATCH
// and the recent ones.
static void testTheListIsRunningThenNewThenStopwatchThenRecent()
{
    using kitchen::TimerSlot;
    CHECK(kitchen::timerListSize(2, 1, false) == 5);
    const TimerSlot a = kitchen::timerSlot(1, 2, 1, false);
    CHECK(a.kind == TimerSlot::Running && a.i == 1);
    CHECK(kitchen::timerSlot(2, 2, 1, false).kind == TimerSlot::New);
    CHECK(kitchen::timerSlot(3, 2, 1, false).kind == TimerSlot::StartWatch);
    const TimerSlot b = kitchen::timerSlot(4, 2, 1, false);
    CHECK(b.kind == TimerSlot::Recent && b.i == 0);
    const TimerSlot c = kitchen::timerSlot(9, 2, 1, false); // past the end: the last
    CHECK(c.kind == TimerSlot::Recent && c.i == 0);
    CHECK(kitchen::timerListSize(0, 0, false) == 2); // nothing yet: NEW TIMER, STOPWATCH
    CHECK(kitchen::timerSlot(0, 0, 0, false).kind == TimerSlot::New);
    CHECK(kitchen::timerSlot(1, 0, 0, false).kind == TimerSlot::StartWatch);
    CHECK(kitchen::timerSlot(2, 0, 0, false).kind == TimerSlot::StartWatch);
}

// A running stopwatch is at the very top, and there's no STOPWATCH to start
// a second one: the list keeps its length.
static void testARunningStopwatchIsAtTheTop()
{
    using kitchen::TimerSlot;
    CHECK(kitchen::timerListSize(2, 1, true) == kitchen::timerListSize(2, 1, false));
    CHECK(kitchen::timerSlot(0, 2, 1, true).kind == TimerSlot::Watch);
    const TimerSlot a = kitchen::timerSlot(1, 2, 1, true);
    CHECK(a.kind == TimerSlot::Running && a.i == 0);
    CHECK(kitchen::timerSlot(3, 2, 1, true).kind == TimerSlot::New);
    const TimerSlot b = kitchen::timerSlot(4, 2, 1, true);
    CHECK(b.kind == TimerSlot::Recent && b.i == 0);
    CHECK(kitchen::timerSlot(5, 2, 1, true).kind == TimerSlot::Recent); // the last
    CHECK(kitchen::timerSlot(1, 0, 0, true).kind == TimerSlot::New);
}

// Martin: "a timer that progresses, so i can time the entire dough process".
static void testTheStopwatchCountsUp()
{
    CHECK(kitchen::formatElapsed(0.0) == "0:00");
    CHECK(kitchen::formatElapsed(65.9) == "1:05"); // a second once it has gone
    CHECK(kitchen::formatElapsed(3600.0) == "1:00:00");
    CHECK(kitchen::formatElapsed(94445.0) == "26:14:05"); // past a day the hours go on
    CHECK(kitchen::formatElapsed(-5.0) == "0:00");        // a clock set back
}

// First in the top bar, marked with a + as counting up; a countdown gives
// way before it does.
static void testTheStopwatchComesFirstInTheBar()
{
    const kitchen::Stopwatch sw{"DOUGH", 0.0};
    const std::vector<Timer> t = {{"FOLD", 2700, 8795.0}};
    CHECK(kitchen::timerBar(&sw, t, 8045.0, 80) == "DOUGH +2:14:05 \xC2\xB7 FOLD 12:30");
    CHECK(kitchen::timerBar(&sw, t, 8045.0, 20) == "DOUGH +2:14:05");
    CHECK(kitchen::timerBar(&sw, t, 8045.0, 10).empty());
    CHECK(kitchen::timerBar(nullptr, t, 8045.0, 80) == "FOLD 12:30");
}

// It goes on through a restart, like the timers.
static void testTheStopwatchSurvivesTheFile()
{
    const kitchen::Stopwatch sw{"PIZZA DOUGH", 1797687000.0};
    const auto back = kitchen::parseStopwatch(kitchen::formatStopwatch(&sw));
    CHECK(back.has_value() && back->name == "PIZZA DOUGH" && back->startedAt == 1797687000.0);
    CHECK(!kitchen::parseStopwatch(kitchen::formatStopwatch(nullptr)).has_value());
    CHECK(!kitchen::parseStopwatch("").has_value());
    CHECK(!kitchen::parseStopwatch("x DOUGH\n").has_value());
    CHECK(!kitchen::parseStopwatch("1797687000\n").has_value()); // no name
}

static void testATimeOfYourOwnIsTheOneMeant()
{
    // NEW TIMER writes "/timer 25 " and Martin types 80: that is 80 minutes,
    // not a 25-minute timer called 80.
    using V = std::vector<std::string>;
    kitchen::TimerRequest r = kitchen::timerRequest(V{"25", "80"});
    CHECK(r.minutes == 80);
    CHECK(r.title.empty());
    r = kitchen::timerRequest(V{"25", "80", "bulk"});
    CHECK(r.minutes == 80);
    CHECK(r.title == "bulk");
    r = kitchen::timerRequest(V{"25", "1:20", "bulk"}); // hours:minutes too
    CHECK(r.minutes == 80);
    CHECK(r.title == "bulk");
    r = kitchen::timerRequest(V{"40", "oven"});
    CHECK(r.minutes == 40);
    CHECK(r.title == "oven");
    r = kitchen::timerRequest(V{"1:05"});
    CHECK(r.minutes == 65);
    r = kitchen::timerRequest(V{"25", "pizza", "2"}); // after a word, a number is the title's
    CHECK(r.minutes == 25);
    CHECK(r.title == "pizza 2");
    CHECK(kitchen::timerRequest(V{"oven"}).minutes == 0); // no time: the usage
    CHECK(kitchen::timerRequest(V{"1:75"}).minutes == 0);
    CHECK(kitchen::timerRequest(V{"99999999999"}).minutes > 24 * 60);
    CHECK(kitchen::formatLeft(80 * 60.0) == "1:20:00");
}

// Martin: a timer can carry a message of its own, "/timer 20 skole: Nu
// skal I gå i skole". The name before the colon, the message after it.
static void testATimerCanCarryAMessage()
{
    const kitchen::TimerRequest r =
        kitchen::timerRequest({"20", "skole:", "Nu", "skal", "I", "gå", "i", "skole"});
    CHECK(r.minutes == 20 && r.title == "skole" && r.message == "Nu skal I gå i skole");
    const kitchen::TimerRequest plain = kitchen::timerRequest({"1:20", "bread"});
    CHECK(plain.minutes == 80 && plain.title == "bread" && plain.message.empty());
    const kitchen::TimerRequest bare = kitchen::timerRequest({"5", "te:"});
    CHECK(bare.title == "te" && bare.message.empty());
    const kitchen::TimerRequest spaced =
        kitchen::timerRequest({"5", "te", ":", "Time", "to", "go"});
    CHECK(spaced.title == "te" && spaced.message == "Time to go");
    CHECK(kitchen::timerMessage("  Nu  skal I gå i skole!  ") == "Nu skal I gå i skole!");
    CHECK(kitchen::timerMessage("Tea: now\tplease") == "Tea: now please"); // a colon kept
    std::string longer;
    for (int i = 0; i < 30; ++i)
    {
        longer += "Æble ";
    }
    const std::string cut = kitchen::timerMessage(longer);
    int letters = 0;
    for (const unsigned char c : cut)
    {
        letters += (c & 0xC0) != 0x80 ? 1 : 0;
    }
    CHECK(letters <= static_cast<int>(kitchen::MESSAGE_MAX) && cut.back() != ' ');
    CHECK(cut.rfind("Æble Æble", 0) == 0);
}

// The review: a time in a message lost its colon ("7:45" said as 745). The
// files split a line at its first colon, the title's, so the message's own
// stay.
static void testATimeInTheMessageKeepsItsColon()
{
    CHECK(kitchen::timerMessage("Bussen gaar 7:45") == "Bussen gaar 7:45");
    const kitchen::TimerRequest e = kitchen::timerRequest({"15", "bus:", "Bussen", "gaar", "7:45"});
    CHECK(e.title == "bus" && e.message == "Bussen gaar 7:45");
    kitchen::Timers t;
    t.start("BUS", 900, 100.0, nullptr, "Bussen gaar 7:45: skynd jer");
    const std::vector<kitchen::Timer> back = kitchen::parseTimers(kitchen::formatTimers(t.all()));
    CHECK(back.size() == 1 && back[0].step == "BUS" &&
          back[0].message == "Bussen gaar 7:45: skynd jer");
    const std::vector<kitchen::RecentTimer> r =
        kitchen::parseRecents(kitchen::formatRecents({{"BUS", 15, "Kl. 7:45"}}));
    CHECK(r.size() == 1 && r[0].title == "BUS" && r[0].message == "Kl. 7:45");
}

// "keep your idea": æ, ø and å in names, a letter each.
static void testANameKeepsDanishLetters()
{
    CHECK(kitchen::timerTitle("kød") == "KØD");
    CHECK(kitchen::timerTitle("æblekage med fløde") == "ÆBLEKAGE MED FLØ");
    CHECK(kitchen::timerTitle("a:b") == "AB");
    CHECK(kitchen::timerTitle("pizza 🍕") == "PIZZA");
}

// The message is kept with the timer and its recent; files from before
// have none and read as they did.
static void testTheMessageIsKept()
{
    kitchen::Timers t;
    CHECK(t.start("SKOLE", 1200, 3800.0, nullptr, "Nu skal I gå i skole") ==
          kitchen::TimerStart::Started);
    CHECK(t.all()[0].message == "Nu skal I gå i skole");
    const std::string file = kitchen::formatTimers(t.all());
    CHECK(file.find("\n1200 5000 SKOLE: Nu skal I gå i skole\n") != std::string::npos);
    const std::vector<kitchen::Timer> back = kitchen::parseTimers(file);
    CHECK(back.size() == 1 && back[0].step == "SKOLE" && back[0].message == "Nu skal I gå i skole");
    const std::vector<kitchen::Timer> old = kitchen::parseTimers("# timers\n60 1000 COIL FOLD 2\n");
    CHECK(old.size() == 1 && old[0].step == "COIL FOLD 2" && old[0].message.empty());
    CHECK(t.due(5000.0)[0].message == "Nu skal I gå i skole");

    std::vector<kitchen::RecentTimer> r =
        kitchen::addRecent({}, {"SKOLE", 20, "Nu skal I gå i skole"});
    r = kitchen::addRecent(r, {"SKOLE", 20, "Time to go to school"});
    CHECK(r.size() == 1 && r[0].message == "Time to go to school");
    const std::vector<kitchen::RecentTimer> rb =
        kitchen::parseRecents(kitchen::formatRecents(r) + "45 FOLD\n");
    CHECK(rb.size() == 2 && rb[0].title == "SKOLE" && rb[0].message == "Time to go to school" &&
          rb[1].title == "FOLD" && rb[1].message.empty());
}

// Martin: "Maybe just add a dk/en thing to the timer text". The last word
// before the colon, or of the name, says the voice: the guess is only for
// a timer without one.
static void testDkOrEnSaysTheVoice()
{
    const kitchen::TimerRequest r =
        kitchen::timerRequest({"20", "skole", "dk:", "Nu", "skal", "I", "gaa", "i", "skole"});
    CHECK(r.title == "skole" && r.voice == kitchen::Voice::Danish &&
          r.message == "Nu skal I gaa i skole");
    const kitchen::TimerRequest en = kitchen::timerRequest({"25", "pizza", "EN"});
    CHECK(en.title == "pizza" && en.voice == kitchen::Voice::English && en.message.empty());
    CHECK(!kitchen::timerRequest({"5", "pizza"}).voice);
    CHECK(!kitchen::timerRequest({"5", "te:", "en", "kop", "te"}).voice);
    const kitchen::TimerRequest alone = kitchen::timerRequest({"5", "dk:", "Hej", "piger"});
    CHECK(alone.title.empty() && alone.voice == kitchen::Voice::Danish &&
          alone.message == "Hej piger");

    // Kept with the timer and its recent, in brackets in their files.
    kitchen::Timers t;
    t.start("SKOLE", 1200, 3800.0, nullptr, "Nu skal I gå i skole", kitchen::Voice::Danish);
    t.start("PIZZA", 60, 940.0, nullptr, "", kitchen::Voice::English);
    const std::string file = kitchen::formatTimers(t.all());
    CHECK(file.find("\n1200 5000 SKOLE [dk]: Nu skal I gå i skole\n") != std::string::npos);
    CHECK(file.find("\n60 1000 PIZZA [en]\n") != std::string::npos);
    const std::vector<kitchen::Timer> back = kitchen::parseTimers(file);
    CHECK(back.size() == 2 && back[0].step == "PIZZA" && back[0].voice == kitchen::Voice::English &&
          back[1].step == "SKOLE" && back[1].voice == kitchen::Voice::Danish &&
          back[1].message == "Nu skal I gå i skole");
    CHECK(!kitchen::parseTimers("60 1000 FOLD\n")[0].voice);
    CHECK(t.due(5000.0)[1].voice == kitchen::Voice::Danish);

    const std::vector<kitchen::RecentTimer> r2 = kitchen::parseRecents(
        kitchen::formatRecents({{"SKOLE", 20, "Nu skal I gå", kitchen::Voice::Danish}}));
    CHECK(r2.size() == 1 && r2[0].title == "SKOLE" && r2[0].voice == kitchen::Voice::Danish &&
          r2[0].message == "Nu skal I gå");
}

// The review: "skole:Nu skal I gaa" lost its message into the title. The
// first colon after the time ends the title, a space after it or not.
static void testTheColonNeedsNoSpace()
{
    const kitchen::TimerRequest a = kitchen::timerRequest({"20", "skole:Nu", "skal", "I", "gaa"});
    CHECK(a.title == "skole" && a.message == "Nu skal I gaa");
    const kitchen::TimerRequest b = kitchen::timerRequest({"5", ":hej"});
    CHECK(b.title.empty() && b.message == "hej");
    const kitchen::TimerRequest c = kitchen::timerRequest({"20", "skole", "dk:Hej", "piger"});
    CHECK(c.title == "skole" && c.voice == kitchen::Voice::Danish && c.message == "Hej piger");
    const kitchen::TimerRequest d = kitchen::timerRequest({"1:20", "bulk"});
    CHECK(d.minutes == 80 && d.title == "bulk" && d.message.empty());
}

// Martin: "Can we make a one off message that doesnt follow the default?
// like /timer 10 da foccacia". The voice's word may come first or last in
// the name, da as well as dk; never the message's first word.
static void testTheVoiceWordFirstOrLast()
{
    using kitchen::timerRequest;
    using kitchen::Voice;
    const kitchen::TimerRequest a = timerRequest({"10", "da", "foccacia"});
    CHECK(a.title == "foccacia" && a.voice == Voice::Danish);
    CHECK(timerRequest({"10", "DK", "foccacia"}).voice == Voice::Danish);
    CHECK(timerRequest({"10", "foccacia", "da"}).voice == Voice::Danish);
    const kitchen::TimerRequest b = timerRequest({"10", "en", "pizza:", "Time", "to", "eat"});
    CHECK(b.title == "pizza" && b.voice == Voice::English && b.message == "Time to eat");
    const kitchen::TimerRequest c = timerRequest({"10", "da", "skole", "dag:", "Nu", "skal", "I"});
    CHECK(c.title == "skole dag" && c.voice == Voice::Danish && c.message == "Nu skal I");
    const kitchen::TimerRequest d = timerRequest({"5", "da:", "Hej"});
    CHECK(d.title.empty() && d.voice == Voice::Danish && d.message == "Hej");
    CHECK(!timerRequest({"5", "te:", "en", "kop", "te"}).voice);
    CHECK(!timerRequest({"5", "foccacia"}).voice);
}

// Martin: "you can make timers that are muted, e.g. do not play a sound,
// but only notify via ntfy". The word mute, first or last in the name as
// the voice's word is, makes one; it is kept with the timer in its file,
// through to its end, and with a recent one.
static void testAMutedTimer()
{
    using kitchen::timerRequest;
    using kitchen::Voice;
    const kitchen::TimerRequest a = timerRequest({"20", "mute", "pizza"});
    CHECK(a.minutes == 20 && a.title == "pizza" && a.muted);
    CHECK(timerRequest({"20", "pizza", "mute"}).muted);
    CHECK(timerRequest({"20", "pizza", "mute"}).title == "pizza");
    CHECK(timerRequest({"20", "MUTED", "pizza"}).muted);
    // With the voice's word, in either order, at either end.
    const kitchen::TimerRequest b = timerRequest({"20", "mute", "dk", "skole:", "Nu", "skal", "I"});
    CHECK(b.muted && b.voice == Voice::Danish && b.title == "skole" && b.message == "Nu skal I");
    const kitchen::TimerRequest c = timerRequest({"20", "skole", "dk", "mute"});
    CHECK(c.muted && c.voice == Voice::Danish && c.title == "skole");
    const kitchen::TimerRequest d = timerRequest({"20", "en", "pizza", "mute"});
    CHECK(d.muted && d.voice == Voice::English && d.title == "pizza");
    // Alone it is a muted TIMER; in the middle of a name, or in the
    // message, it is a word like any other.
    const kitchen::TimerRequest e = timerRequest({"5", "mute"});
    CHECK(e.muted && e.title.empty());
    const kitchen::TimerRequest f = timerRequest({"5", "the", "mute", "swan"});
    CHECK(!f.muted && f.title == "the mute swan");
    const kitchen::TimerRequest g = timerRequest({"5", "te:", "mute", "the", "tv"});
    CHECK(!g.muted && g.message == "mute the tv");
    CHECK(!timerRequest({"5", "pizza"}).muted);

    // Kept while it runs and when it ends.
    kitchen::Timers t;
    t.start("PIZZA", 1200, 1000.0, nullptr, "", std::nullopt, true);
    t.start("FOLD", 600, 1000.0);
    CHECK(!t.all()[0].muted && t.all()[1].muted); // FOLD first: it ends sooner
    // In the file: after the name, before the voice.
    kitchen::Timer skole{"SKOLE", 1200, 5000.0, "Nu skal I", Voice::Danish};
    skole.muted = true;
    const std::string file = kitchen::formatTimers({t.all()[0], t.all()[1], skole});
    CHECK(file.find("\n600 1600 FOLD\n") != std::string::npos);
    CHECK(file.find("\n1200 2200 PIZZA [mute]\n") != std::string::npos);
    CHECK(file.find("\n1200 5000 SKOLE [mute] [dk]: Nu skal I\n") != std::string::npos);
    const auto back = kitchen::parseTimers(file);
    CHECK(back.size() == 3 && !back[0].muted && back[1].step == "PIZZA" && back[1].muted &&
          back[2].step == "SKOLE" && back[2].muted && back[2].voice == Voice::Danish &&
          back[2].message == "Nu skal I");
    const auto swapped = kitchen::parseTimers("60 1000 FOLD [en] [mute]\n");
    CHECK(swapped.size() == 1 && swapped[0].step == "FOLD" && swapped[0].muted &&
          swapped[0].voice == Voice::English);
    const auto ended = t.due(3000.0);
    CHECK(ended.size() == 2 && !ended[0].muted && ended[1].muted);

    // A recent one starts muted again.
    kitchen::RecentTimer r{"PIZZA", 20};
    r.muted = true;
    const auto recents = kitchen::addRecent({{"FOLD", 45}}, r);
    CHECK(recents[0].muted && !recents[1].muted);
    const std::string rfile = kitchen::formatRecents(recents);
    CHECK(rfile.find("\n20 PIZZA [mute]\n") != std::string::npos);
    const auto rback = kitchen::parseRecents(rfile);
    CHECK(rback.size() == 2 && rback[0].title == "PIZZA" && rback[0].muted && !rback[1].muted);
}

// Martin: "if you change your mind, you can then press m to mute/unmute
// ongoing timers". A running timer is muted or unmuted where it stands.
static void testARunningTimerIsMutedAndUnmuted()
{
    kitchen::Timers t;
    t.start("FOLD", 600, 1000.0);
    t.start("PIZZA", 1200, 1000.0);
    CHECK(t.mute(1, true));
    CHECK(!t.all()[0].muted && t.all()[1].muted && t.all()[1].step == "PIZZA");
    CHECK(t.all()[1].endsAt == 2200.0); // nothing else about it changed
    CHECK(t.mute(1, false));
    CHECK(!t.all()[1].muted);
    CHECK(!t.mute(2, true)); // there's no third
    CHECK(t.mute(0, true));
    CHECK(t.due(1700.0)[0].muted); // and it ends as it was left
}

int main()
{
    testATimeOfYourOwnIsTheOneMeant();
    testTheListIsRunningThenNewThenStopwatchThenRecent();
    testARunningStopwatchIsAtTheTop();
    testTheStopwatchCountsUp();
    testTheStopwatchComesFirstInTheBar();
    testTheStopwatchSurvivesTheFile();
    testAStartedTimerCountsDown();
    testAStartSaysWhereTheTimerWent();
    testTheSameStepCanRunTwice();
    testThreeAtMost();
    testStoppingOneOfThem();
    testDueComesOutSoonestFirst();
    testTheBarIsSoonestFirst();
    testTimeLeftRoundsUp();
    testLengthsReadNaturally();
    testTheArrowsStepTheTime();
    testTimersSurviveTheFile();
    testABadLineIsSkipped();
    testTheFileKeepsTheThreeSoonest();
    testAnOwnTitleIsCleanedUp();
    testRecentsComeNewestFirst();
    testARecentIsNotRepeated();
    testFiveRecentsAtMost();
    testRecentsSurviveTheFile();
    testATimerCanCarryAMessage();
    testATimeInTheMessageKeepsItsColon();
    testANameKeepsDanishLetters();
    testTheMessageIsKept();
    testDkOrEnSaysTheVoice();
    testTheColonNeedsNoSpace();
    testTheVoiceWordFirstOrLast();
    testAMutedTimer();
    testARunningTimerIsMutedAndUnmuted();
    return ginatest::summary("timers");
}
