/*
 * The screens: always exactly the terminal's size, and saying what matters.
 *
 * The size contract is the one termio's frames depend on -- a row one column
 * too wide wraps and scrolls the frame -- so it is checked at several sizes,
 * including ones too small to fit everything.
 */

#include "../../core/tests/check.hpp"
#include "huge.hpp"
#include "kitchen/timers.hpp"
#include "newyear.hpp"
#include "screen.hpp"
#include "textkit/figures.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <utility>
#include <vector>

using gina::Overlay;
using gina::Phase;
using gina::View;

static bool contains(const std::vector<std::string> &_rows, const std::string &_s)
{
    for (const std::string &r : _rows)
    {
        if (r.find(_s) != std::string::npos)
        {
            return true;
        }
    }
    return false;
}

// The full screen, v: every word. Most of the tests below are of it.
static View brewing()
{
    View v;
    v.verbose = true;
    v.cols = 100;
    v.rows = 30;
    v.connected = true;
    v.scaleName = "GINA1379";
    v.battery = 97;
    v.countsPerKg = 21728;
    v.calibrationFrom = "device";
    v.phase = Phase::Brewing;
    v.hasReading = true;
    v.dose = 15.4;
    v.doseInRange = true;
    v.net = 15.4 + 120.0;
    v.water = 120.0;
    v.elapsed = 65.0;
    v.target = 150.0;
    v.profile = gina::findProfile("Pour-over");
    v.stepIndex = 3;
    return v;
}

// The quiet screen, the default: a free brew, mid-pour, just numbers.
static View quiet()
{
    View v = brewing();
    v.verbose = false;
    v.profile = nullptr;
    v.stepIndex = 0;
    return v;
}

static void checkSize(const View &_v)
{
    for (Overlay o :
         {Overlay::None, Overlay::Help, Overlay::Settings, Overlay::Profiles, Overlay::Calibrate})
    {
        View v = _v;
        v.overlay = o;
        const auto rows = gina::render(v);
        CHECK(static_cast<int>(rows.size()) == v.rows);
        for (const std::string &r : rows)
        {
            CHECK(textkit::displayWidth(r) == v.cols);
        }
    }
}

// The top list: coffee or the timer.
static View activities()
{
    View v = quiet();
    v.choosingActivity = true;
    v.firstScreen = true;
    return v;
}

// The timer's list: running, NEW TIMER, STOPWATCH, recent.
static View timerList()
{
    View v = quiet();
    v.timerMode = true;
    v.timerList = true;
    return v;
}

// SOURDOUGH: the recipe, its amounts and its steps.
static View sourdough()
{
    View v = quiet();
    v.timerMode = true;
    v.kitchenTitle = "BAKING";
    v.sourdough = true;
    return v;
}

// PIZZA: the recipe and the lines that set it (four balls, the hybrid).
static View pizza()
{
    View v = quiet();
    v.timerMode = true;
    v.kitchenTitle = "BAKING";
    v.pizza = true;
    v.pizzaDough = {4, 265, 62, kitchen::Rising::Hybrid};
    return v;
}

// A timer that has ended, over whatever was open, with two more running.
static View doneScreen()
{
    View v = timerList();
    v.showDone = true;
    v.done = {"FOLD", 1800, 0.0, false};
    v.doneStarted = "14:05";
    v.timers = {{"FOLD", 1800, 750.0}, {"BULK", 10800, 9660.0}};
    return v;
}

static void testEveryScreenIsExactlyTheTerminalsSize()
{
    for (const View &base : {brewing(), quiet(), activities(), timerList(), doneScreen()})
    {
        View v = base;
        checkSize(v);
        for (auto [c, r] :
             {std::pair{80, 24}, std::pair{40, 12}, std::pair{200, 50}, std::pair{20, 5}})
        {
            v.cols = c;
            v.rows = r;
            checkSize(v);
        }
        v = base;
        v.mode = textkit::Mode::ANSI256; // escapes must not count as width
        checkSize(v);
        v.phase = Phase::WaitingForDose;
        checkSize(v);
    }
}

static void testTheHeaderNamesTheLink()
{
    const auto rows = gina::render(brewing());
    CHECK(rows[0].find("GINA") != std::string::npos);
    // Connected is a mark beside the name, not a word, and the name is there once.
    CHECK(rows[0].find("\xE2\x96\xA0 GINA1379") != std::string::npos);
    CHECK(rows[0].find("connected") == std::string::npos);
    CHECK(rows[0].find("GINA", rows[0].find("GINA") + 1) == std::string::npos);
    CHECK(rows[0].find("counts/kg") == std::string::npos); // that is on the telemetry screen
    // The battery is a bar, lit in proportion: five cells, all but one at 97 %.
    CHECK(rows[0].find(" \xE2\x96\x88\xE2\x96\x88\xE2\x96\x88\xE2\x96\x88\xE2\x96\x91 ") !=
          std::string::npos);
    CHECK(rows[0].find("97 %") == std::string::npos);
    CHECK(rows[0].find("Pour-over") != std::string::npos);
}

static void testTheZoneIsSpelledOut()
{
    View v = brewing();
    v.water = 120.0;
    CHECK(contains(gina::render(v), "UNDER"));
    v.water = 150.5;
    CHECK(contains(gina::render(v), "ON TARGET"));
    v.water = 160.0;
    CHECK(contains(gina::render(v), "OVER by 10 g"));
}

static void testTheStepsShowWhereYouAre()
{
    const auto rows = gina::render(brewing());
    CHECK(contains(rows, "Pour to 150 g by 1:15"));
    CHECK(contains(rows, "> 4")); // the current step, numbered from 1
    CHECK(contains(rows, "Wait until 0:40"));
}

static void testTheDoseIsChecked()
{
    View v = brewing();
    CHECK(contains(gina::render(v), "coffee 15.4 g ok"));
    v.doseInRange = false;
    v.dose = 17.1;
    CHECK(contains(gina::render(v), "coffee 17.1 g, outside 15-16 g"));
}

static void testWhileDosingTheScreenAsksForCoffee()
{
    View v = brewing();
    v.phase = Phase::WaitingForDose;
    v.dose.reset();
    v.net = 0.0;
    v.water = 0.0;
    v.elapsed = 0.0;
    v.stepIndex = 0;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "COFFEE"));
    CHECK(contains(rows, "Add the coffee"));
    v.net = 8.0; // a first scoop: nothing locks by itself below the range
    CHECK(contains(gina::render(v), "8.0 g: add more, to 15-16 g"));
    v.net = 42.0; // e.g. the filter, put on after the tare
    CHECK(contains(gina::render(v), "t tares if not coffee; Space locks it."));
}

static int inkedRows(const std::vector<std::string> &_rows, int _from, int _to)
{
    int n = 0;
    for (int i = std::max(0, _from); i < _to && i < static_cast<int>(_rows.size()); ++i)
    {
        const std::string &r = _rows[static_cast<std::size_t>(i)];
        if (r.find("\xE2\x96\x88") != std::string::npos ||
            r.find("\xE2\x96\x80") != std::string::npos)
        {
            ++n;
        }
    }
    return n;
}

static void testTheWeightFillsTheScreen()
{
    // The office Pi's console: 100x30 now, 80x24 with the planned font.
    View v = brewing();
    CHECK(inkedRows(gina::render(v), 1, 16) >= 10);
    v.cols = 80;
    v.rows = 24;
    CHECK(inkedRows(gina::render(v), 1, 12) >= 7);
    CHECK(!contains(gina::render(v), "G I N A")); // numbers, not the mascot
}

static void testTheTimerIsStillThere()
{
    View v = brewing(); // 1:05 on the clock
    const auto rows = gina::render(v);
    CHECK(contains(rows, "brew time"));
    v.cols = 40; // too narrow for big digits: it still says the time
    v.rows = 12;
    CHECK(contains(gina::render(v), "1:05"));
}

static void testOverlays()
{
    View v = brewing();
    v.overlay = Overlay::Settings;
    v.settingsPath = "~/.config/gina/settings";
    auto rows = gina::render(v);
    CHECK(contains(rows, "auto-start"));
    CHECK(contains(rows, "/set"));
    v.overlay = Overlay::Profiles;
    rows = gina::render(v);
    CHECK(contains(rows, "WHICH BREW?"));
    v.overlay = Overlay::Help;
    rows = gina::render(v);
    CHECK(contains(rows, "/tare"));
}

static void testAsleepTheScreenIsBlank()
{
    View v = brewing();
    v.mode = textkit::Mode::ANSI256;
    v.asleep = true;
    const auto rows = gina::render(v);
    CHECK(static_cast<int>(rows.size()) == v.rows);
    for (const std::string &r : rows)
    {
        CHECK(r == std::string(static_cast<std::size_t>(v.cols), ' '));
    }
}

static void testTheFooterSaysWhatAKeyDoes()
{
    View v = brewing();
    v.hint = "Coffee already in? Space brews";
    const auto rows = gina::render(v);
    CHECK(rows.back().find("Coffee already in? Space brews") != std::string::npos);
    // No key needed now: the keys themselves, Space first, and no q to quit
    // by accident on the Pi's keyboard.
    v.hint.clear();
    const std::string footer = gina::render(v).back();
    CHECK(footer.find("Space") != std::string::npos);
    CHECK(footer.find("Enter") == std::string::npos); // one name for the one key
    CHECK(footer.find("c config") != std::string::npos);
    CHECK(footer.find("quit") == std::string::npos);
}

static void testHelpHasSpaceAndNoQToQuit()
{
    View v = brewing();
    v.overlay = Overlay::Help;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "Space"));
    CHECK(contains(rows, std::string("c") + std::string(11, ' ') + "config"));
    CHECK(contains(rows, "/quit"));
    CHECK(!contains(rows, std::string("q") + std::string(11, ' ') + "quit"));
}

static void testAnAbandonedBrewSaysSo()
{
    View v = brewing();
    v.phase = Phase::Done;
    v.abandoned = true;
    CHECK(contains(gina::render(v), "Nobody finished that brew"));
}

static void testTheNewSettingsAreDescribed()
{
    View v = brewing();
    v.overlay = Overlay::Settings;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "sleep-after"));
    CHECK(contains(rows, "screen off after"));
    CHECK(contains(rows, "backlight"));
    CHECK(contains(rows, "sonos"));
    CHECK(contains(rows, "speakers that chime when a timer ends"));
    CHECK(contains(rows, "weather"));
    CHECK(contains(rows, "the town the top bar's weather is for"));
    CHECK(contains(rows, "Saved to")); // the last hints still on the kitchen's 30 rows
}

static void testTheBrewCountIsKept()
{
    View v = brewing();
    v.brews = 12;
    CHECK(gina::render(v)[0].find("12 brews") != std::string::npos);
    v.phase = Phase::Done;
    CHECK(contains(gina::render(v), "Brew #12, done in 1:05"));
    v.brews = 1;
    CHECK(gina::render(v)[0].find("1 brew ") != std::string::npos); // not "1 brews"
}

static void testThePourGoalIsOnScreen()
{
    View v = brewing();
    v.pour = {105.0, 120.0};
    CHECK(contains(gina::render(v), "all water in at 1:45-2:00"));
    v.pouredAt = 113.0;
    CHECK(contains(gina::render(v), "all water in 1:53, on time"));
    v.pouredAt = 125.0;
    CHECK(contains(gina::render(v), "all water in 2:05 (goal 1:45-2:00)"));
    checkSize(v);
}

static void testFireworksAreDrawnOverTheScreen()
{
    View v = brewing();
    const auto plain = gina::render(v);
    v.fireworksT = 1.0;
    const auto show = gina::render(v);
    CHECK(show != plain);
    for (const std::string &r : show)
    {
        CHECK(textkit::displayWidth(r) == v.cols); // still exactly the screen
    }
    v.fireworksT = 9.0; // over
    CHECK(gina::render(v) == plain);
    v.fireworksSmall = false;
    v.fireworksT = 2.0;
    const auto full = gina::render(v);
    v.fireworksSmall = true; // the short show, for on target but not on time
    CHECK(gina::render(v) != plain);
    CHECK(gina::render(v) != full); // fewer bursts in the air
    v.fireworksT = 3.5;             // it is over while the full one would still run
    CHECK(gina::render(v) == plain);
}

static void testTheGameShowsTheStreak()
{
    View v = brewing();
    v.brews = 12;
    v.streak = 3;
    v.bestStreak = 5;
    v.closestS = 105.0;
    v.pour = {105.0, 120.0}; // "closest" is against the goal
    CHECK(gina::render(v)[0].find("3 in a row") != std::string::npos);
    v.phase = Phase::Done;
    CHECK(contains(gina::render(v), "On time 3 in a row (best 5); closest 1:45"));
    v.streak = 0;
    CHECK(gina::render(v)[0].find("in a row") == std::string::npos);
    CHECK(contains(gina::render(v), "Best run 5; closest 1:45"));
}

static void testTheFinishWindowIsJudged()
{
    View v = brewing();
    v.finishFromS = 180;
    v.finishToS = 195;
    CHECK(contains(gina::render(v), "brew time, aim 3:00-3:15"));
    v.phase = Phase::Done;
    v.brews = 4;
    v.elapsed = 188;
    CHECK(contains(gina::render(v), "Brew #4, done in 3:08, in your 3:00-3:15 window"));
    v.elapsed = 207;
    CHECK(contains(gina::render(v), "done in 3:27, 0:12 over your 3:15"));
    v.elapsed = 150;
    CHECK(contains(gina::render(v), "done in 2:30, 0:30 under your 3:00"));
}

static void testTheScreensaverIsABouncingClock()
{
    View v = brewing();
    v.phase = Phase::Done;
    v.saver = true;
    v.saverClock = "14:05";
    v.brews = 12;
    v.streak = 3;
    for (double t : {0.0, 7.0, 33.0})
    {
        v.saverT = t;
        const auto rows = gina::render(v);
        CHECK(static_cast<int>(rows.size()) == v.rows);
        for (const auto &r : rows)
        {
            CHECK(textkit::displayWidth(r) == v.cols);
        }
        CHECK(inkedRows(rows, 0, v.rows) >= 4); // the clock, in big digits
        CHECK(contains(rows, "12 brews"));
        CHECK(!contains(rows, "WATER")); // not the brew screen
    }
    v.saverT = 0.0;
    const auto a = gina::render(v);
    v.saverT = 20.0;
    CHECK(gina::render(v) != a); // it moves
}

static void testTheSaverSaysWhatWakesIt()
{
    View v = brewing();
    v.phase = Phase::Done;
    v.saver = true;
    v.saverClock = "14:05";
    CHECK(contains(gina::render(v), "put a cup on or press a key"));
    v.saverConnected = false; // no weight arrives: a cup can't wake it
    CHECK(contains(gina::render(v), "press a key to brew"));
    CHECK(!contains(gina::render(v), "cup"));
    v.touch = true; // a working touchscreen wakes it too
    CHECK(contains(gina::render(v), "tap or press a key to brew"));
}

static void testEverySettingIsDescribed()
{
    View v = brewing();
    v.overlay = Overlay::Settings;
    const auto rows = gina::render(v);
    for (const auto &r : rows)
    {
        if (r.find("saver-after") != std::string::npos)
        {
            CHECK(r.find("screensaver") != std::string::npos);
        }
        if (r.find("sleep-after") != std::string::npos)
        {
            CHECK(r.find("screen off") != std::string::npos); // not shifted by one
        }
    }
    // The last key, ntfy, still fits at 100x30, and says what it's for.
    bool ntfy = false;
    for (const auto &r : rows)
    {
        ntfy = ntfy || (r.find("ntfy") != std::string::npos && r.find("push") != std::string::npos);
    }
    CHECK(ntfy);
}

static void testAnUnfinishedButFullyPouredBrewCounts()
{
    View v = brewing();
    v.phase = Phase::Done;
    v.abandoned = true;
    v.pouredAt = 104.0;
    v.brews = 5;
    CHECK(contains(gina::render(v), "Brew #5: all the water went in, so it counts"));
    v.pouredAt.reset(); // never got all its water: not counted
    CHECK(contains(gina::render(v), "Nobody finished that brew"));
}

static void testTheCommandLineShowsWhatIsTyped()
{
    View v = brewing();
    v.commandActive = true;
    v.command = "/set auto-start off";
    CHECK(contains(gina::render(v), "/set auto-start off"));
    v.commandActive = false;
    v.message = "auto-start is off";
    CHECK(contains(gina::render(v), "auto-start is off"));
}

static void testTheQuietScreenIsTheDefault()
{
    CHECK(!View().verbose);
}

static void testTheQuietScreenIsJustNumbers()
{
    const auto rows = gina::render(quiet());
    CHECK(inkedRows(rows, 1, 16) >= 10); // the weight, big
    for (const char *words :
         {"WATER", "Pour to", "brew time", "target", "coffee 15.4 g ok", "Free brew", "c config"})
    {
        CHECK(!contains(rows, words));
    }
}

static void testTheQuietScreenShowsTheDoseUnderTheClock()
{
    View v = quiet();
    CHECK(contains(gina::render(v), "15.4 g"));
    v.dose.reset(); // zeroed with the coffee in: nothing to show
    CHECK(!contains(gina::render(v), "15.4"));
}

static void testTheQuietScreenKeepsTheProfileStep()
{
    View v = quiet();
    v.profile = gina::findProfile("Pour-over");
    v.stepIndex = 3;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "Pour to 150 g by 1:15")); // what to do now
    CHECK(!contains(rows, "Wait until 0:40"));      // not the steps around it
}

static void testTheQuietFooterIsTheNextKey()
{
    View v = quiet();
    v.cue = {"Enter", "stop"};
    std::string footer = gina::render(v).back();
    CHECK(footer.find("Enter stop") != std::string::npos);
    CHECK(footer.find("h help") != std::string::npos);
    CHECK(footer.find("c config") == std::string::npos);
    v.cue = {};
    footer = gina::render(v).back();
    CHECK(footer.find("h help") != std::string::npos);
    CHECK(footer.find("Enter") == std::string::npos);
    v.commandActive = true; // typing a command: the line being typed
    v.command = "/set water 300";
    CHECK(gina::render(v).back().find("/set water 300") != std::string::npos);
}

static void testTheQuietScreenOnlyAnswersCommands()
{
    View v = quiet();
    v.message = "Coffee locked at 15.4 g.";
    CHECK(!contains(gina::render(v), "Coffee locked"));
    v.message = "auto-start is off";
    v.messageAnswersCommand = true; // typed: the answer shows
    CHECK(contains(gina::render(v), "auto-start is off"));
    v = brewing(); // the full screen shows every message
    v.message = "Coffee locked at 15.4 g.";
    CHECK(contains(gina::render(v), "Coffee locked"));
}

static void testTheQuietScreenSaysNothingAtTheEnd()
{
    View v = quiet();
    v.phase = Phase::Done;
    v.brews = 4;
    CHECK(!contains(gina::render(v), "Brew #4"));
    v.abandoned = true;
    CHECK(!contains(gina::render(v), "Nobody finished"));
}

static std::string colour(int _slot)
{
    return "\x1b[38;5;" + std::to_string(_slot) + "m";
}

// Through tmux to the Pi's 8-colour console, 220 came out red, the same as
// over; 226 stays yellow. 101 comes out as the console's brown.
static void testTheColoursSurviveThePisConsole()
{
    View v = quiet();
    v.mode = textkit::Mode::ANSI256;
    const auto rows = gina::render(v); // under
    CHECK(contains(rows, colour(226)));
    CHECK(!contains(rows, colour(220)));
    CHECK(contains(rows, colour(101))); // the dose
    v.phase = Phase::WaitingForDose;
    v.dose.reset();
    v.net = 15.4;
    CHECK(contains(gina::render(v), colour(101))); // the coffee, as it's weighed
    v.verbose = true;
    CHECK(contains(gina::render(v), colour(101))); // the same on the full screen
}

static void testTheClockIsGreenInTheFinishWindow()
{
    View v = quiet();
    v.mode = textkit::Mode::ANSI256;
    v.phase = Phase::Done;
    v.finishFromS = 180;
    v.finishToS = 195;
    v.battery = -1;      // its bar in the title would be green too
    v.connected = false; // and so would the mark beside the name
    v.elapsed = 188;     // 120 of 150 g: the band is yellow, so green is the clock
    CHECK(contains(gina::render(v), colour(46)));
    v.elapsed = 207;
    CHECK(!contains(gina::render(v), colour(46)));
}

static void testHelpNamesTheFullScreen()
{
    View v = quiet();
    v.overlay = Overlay::Help;
    const auto rows = gina::render(v);
    CHECK(contains(rows, std::string("v") + std::string(11, ' ') + "verbose"));
    CHECK(contains(rows, "/set")); // and the commands, as before
}

static int count(const std::string &_row, const std::string &_glyph)
{
    int n = 0;
    for (std::size_t at = _row.find(_glyph); at != std::string::npos;
         at = _row.find(_glyph, at + _glyph.size()))
    {
        ++n;
    }
    return n;
}

// The band: the row that is band from one side of the screen to the other.
static std::string bandOf(const View &_v)
{
    for (const std::string &r : gina::render(_v))
    {
        if (count(r, "\xE2\x96\x88") + count(r, "\xE2\x96\x91") >= _v.cols - 2)
        {
            return r;
        }
    }
    return std::string();
}

// The band is a gauge: solid for what's left to go, a dotted track for the
// rest, so it shrinks as the target comes closer.
static void testTheQuietBandShrinksWithWhatIsLeft()
{
    const std::string solid = "\xE2\x96\x88";
    const std::string track = "\xE2\x96\x91";
    View v = quiet(); // 120 of 150 g: a fifth left
    const std::string far = bandOf(v);
    CHECK(count(far, solid) > 0 && count(far, track) > 0);
    CHECK(count(far, track) > 3 * count(far, solid));
    v.water = 30.0; // most of it left
    const std::string near = bandOf(v);
    CHECK(count(near, solid) > count(far, solid));
    v.water = 150.5; // on target: the whole band, for across the room
    CHECK(count(bandOf(v), track) == 0);
    v.water = 160.0;
    CHECK(count(bandOf(v), track) == 0);
}

static void testTheCoffeeHasItsGaugeToo()
{
    View v = quiet();
    v.phase = Phase::WaitingForDose;
    v.dose.reset();
    v.net = 12.0;
    const std::string band = bandOf(v);
    CHECK(count(band, "\xE2\x96\x88") > 0 && count(band, "\xE2\x96\x91") > 0);
    v.net = 15.4;
    CHECK(contains(gina::render(v), "on target"));
    v.net = 17.0;
    CHECK(contains(gina::render(v), "over"));
}

// While the clock runs the quiet screen moves: a sheen across the digits and
// a swirl behind them.
static void testTheSheenSweepsWhileTheClockRuns()
{
    View v = quiet();
    v.mode = textkit::Mode::ANSI256;
    v.animate = true;
    v.animT = 0.6; // mid-sweep
    CHECK(contains(gina::render(v), colour(231)));
    v.animT = 2.0; // between sweeps
    CHECK(!contains(gina::render(v), colour(231)));
    v.animT = 0.6;
    v.phase = Phase::Done; // the clock has stopped: still
    CHECK(!contains(gina::render(v), colour(231)));
}

static void testTheSwirlTurnsBehindTheNumbers()
{
    View v = quiet();
    v.animate = true;
    const auto a = gina::render(v);
    v.swirl = 1.0;
    const auto b = gina::render(v);
    CHECK(a != b);                               // it turns
    CHECK(a[0] == b[0] && a.back() == b.back()); // not the title or the footer
    v.swirl = 0.0;
    const std::string band = bandOf(v);
    v.swirl = 1.0;
    CHECK(!band.empty() && bandOf(v) == band); // the band is left whole
    for (const auto &r : b)
    {
        CHECK(textkit::displayWidth(r) == v.cols);
    }
    v.animate = false; // off: the still screen
    const auto still = gina::render(v);
    v.swirl = 2.0;
    CHECK(gina::render(v) == still);
    v.animate = true;
    v.verbose = true; // the full screen has words there instead
    const auto wordy = gina::render(v);
    v.swirl = 3.0;
    CHECK(gina::render(v) == wordy);
}

// At Christmas it snows behind the numbers while the clock runs, as it does
// on the screensaver.
static void testItSnowsOnTheBrewAtChristmas()
{
    View v = quiet();
    v.animate = true;
    v.animT = 3.0;
    const auto plain = gina::render(v);
    v.season = gina::Season::Christmas;
    const auto snowy = gina::render(v);
    CHECK(snowy != plain);
    int flakes = 0;
    for (const auto &r : snowy)
    {
        flakes += static_cast<int>(std::count(r.begin(), r.end(), '*'));
        CHECK(textkit::displayWidth(r) == v.cols);
    }
    CHECK(flakes >= 5);
    CHECK(snowy.back() == plain.back()); // not on the footer (the title has its garland)
    CHECK(bandOf(v) ==
          [&]
          {
              View p = v;
              p.season = gina::Season::None;
              return bandOf(p);
          }());
    v.animT = 4.0;
    CHECK(gina::render(v) != snowy); // it falls
    v.phase = Phase::Done;           // the clock has stopped: it still snows
    v.season = gina::Season::None;
    const auto still = gina::render(v);
    v.season = gina::Season::Christmas;
    const auto stopped = gina::render(v);
    CHECK(!std::equal(stopped.begin() + 1, stopped.end(), still.begin() + 1));
}

static void testTheAnimatedScreenIsExactlyTheTerminalsSize()
{
    View v = quiet();
    v.animate = true;
    v.animT = 0.6;
    v.swirl = 4.2;
    checkSize(v);
    for (auto [c, r] : {std::pair{80, 24}, std::pair{40, 12}, std::pair{200, 50}, std::pair{20, 5}})
    {
        v.cols = c;
        v.rows = r;
        checkSize(v);
    }
}

// Before each brew: 250, 375 or 500 g, a rolling list, the arrows choose.
static View choosing()
{
    View v = quiet();
    v.phase = Phase::WaitingForDose;
    v.dose.reset();
    v.net = 0.0;
    v.water = 0.0;
    v.elapsed = 0.0;
    v.choosingSize = true;
    v.sizes = {{250.0, 15.0, 16.0}, {375.0, 22.5, 24.0}, {500.0, 30.0, 32.0}};
    return v;
}

static void testTheSizeScreenOffersBothSizes()
{
    View v = choosing();
    v.sizeIndex = 1; // the middle one: its neighbours show above and below
    const auto rows = gina::render(v);
    CHECK(inkedRows(rows, 1, v.rows - 1) >= 7); // the numbers, big
    CHECK(contains(rows, "15-16 g"));           // and the coffee each takes
    CHECK(contains(rows, "22.5-24 g"));
    CHECK(contains(rows, "30-32 g"));
    CHECK(!contains(rows, "g to go")); // not the brew screen yet
    CHECK(rows.back().find("choose") != std::string::npos);
    CHECK(rows.back().find("Space") != std::string::npos);
    CHECK(rows[0].find("GINA") != std::string::npos); // the top bar stays
    CHECK(rows.back().find("Esc back") != std::string::npos);
    // The weight is in the top bar here, and t zeroes it.
    CHECK(rows.back().find("t tare") != std::string::npos);
    v.firstScreen = true; // nothing before it: Esc puts the screen to sleep
    CHECK(gina::render(v).back().find("Esc sleep") != std::string::npos);
    CHECK(gina::render(v).back().find("Esc back") == std::string::npos);
}

static void testTheChosenSizeStandsOut()
{
    View v = choosing();
    const auto first = gina::render(v);
    v.sizeIndex = 1;
    const auto second = gina::render(v);
    CHECK(first != second); // without colour too: a marker under the chosen one
    v.mode = textkit::Mode::ANSI256;
    checkSize(v);
    for (auto [c, r] : {std::pair{80, 24}, std::pair{40, 12}, std::pair{20, 5}})
    {
        v.cols = c;
        v.rows = r;
        checkSize(v);
    }
}

static int rowOf(const std::vector<std::string> &_rows, const std::string &_s)
{
    for (std::size_t i = 0; i < _rows.size(); ++i)
    {
        if (_rows[i].find(_s) != std::string::npos)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// The chase: the row of half blocks across the screen, under the band.
static std::string chaseOf(const View &_v)
{
    for (const std::string &r : gina::render(_v))
    {
        if (count(r, "\xE2\x96\x84") == _v.cols - 2)
        {
            return r;
        }
    }
    return std::string();
}

// The time left to pour, a band that shrinks beside the weight's.
static void testTheChaseRacesTheWater()
{
    View v = quiet();
    CHECK(chaseOf(v).empty()); // no goal, no chase
    v.pour = {105.0, 120.0};
    v.target = 750.0; // the same time for any size
    v.elapsed = 57.0;
    v.water = 300.0;
    CHECK(!chaseOf(v).empty());
    CHECK(contains(gina::render(v), "to go, 1:03 left"));
    v.elapsed = 125.0;
    CHECK(contains(gina::render(v), "to go, 0:05 late"));
    v.water = 750.0;
    CHECK(!contains(gina::render(v), "on target at")); // not held yet
    v.pouredAt = 112.0;
    CHECK(contains(gina::render(v), "on target at 1:52"));
    CHECK(!contains(gina::render(v), "late"));
    v.pouredAt = 92.0;
    CHECK(contains(gina::render(v), "on target at 1:32, 0:13 early"));
    v.pouredAt = 127.4;
    CHECK(contains(gina::render(v), "on target at 2:07, 0:07 late"));
    v.animate = true;
    v.animT = 0.6;
    CHECK(!chaseOf(v).empty());
    checkSize(v);
    v.profile = gina::findProfile("Pour-over");
    CHECK(!chaseOf(v).empty());
    v.profile = gina::findProfile("Full immersion"); // all in at once: nothing to race
    CHECK(chaseOf(v).empty() && !contains(gina::render(v), "late"));
}

static void testTheChaseKeepsTheScreenStill()
{
    View v = quiet();
    v.pour = {105.0, 120.0};
    v.water = 0.0;
    v.elapsed = 0.0;
    v.phase = Phase::Ready;
    const int at = rowOf(gina::render(v), bandOf(v));
    v.phase = Phase::WaitingForDose; // the coffee going in: no time yet
    v.dose.reset();
    v.net = 12.0;
    CHECK(chaseOf(v).empty());
    CHECK(rowOf(gina::render(v), bandOf(v)) == at);
}

// A rolling list: the chosen size sits in the middle of the screen, bigger
// than the ones above and below it, and the list rolls to bring it there.
static void testTheChosenSizeRollsToTheMiddle()
{
    View v = choosing();
    const int middle = v.rows / 2;
    auto rows = gina::render(v);                           // 250, the first: the others below it
    CHECK(std::abs(rowOf(rows, "15-16 g") - middle) <= 5); // the label, under its number
    CHECK(rowOf(rows, "22.5-24 g") > rowOf(rows, "15-16 g"));
    v.sizeIndex = 1;
    rows = gina::render(v); // 375: one above, one below
    CHECK(std::abs(rowOf(rows, "22.5-24 g") - middle) <= 5);
    CHECK(rowOf(rows, "15-16 g") < middle && rowOf(rows, "30-32 g") > middle);
    v.sizeIndex = 2;
    rows = gina::render(v);
    CHECK(std::abs(rowOf(rows, "30-32 g") - middle) <= 5);
    // The one in the middle is drawn bigger than its neighbours.
    v.sizeIndex = 1;
    rows = gina::render(v);
    const int mid = rowOf(rows, "22.5-24 g");
    const int above = rowOf(rows, "15-16 g");
    CHECK(inkedRows(rows, mid - 8, mid) > inkedRows(rows, above - 8, above));
    // On the way from one to the next it is in between.
    const auto settled = rows;
    v.sizeScroll = 0.5;
    const auto rolling = gina::render(v);
    CHECK(rolling != settled);
    checkSize(v);
}

static void testTheSizeScreenMovesToo()
{
    View v = choosing();
    v.mode = textkit::Mode::ANSI256;
    v.animate = true;
    v.animT = 0.6; // mid-sweep: the sheen is on the chosen number, a shade
    const auto a = gina::render(v);
    CHECK(contains(a, colour(242)));
    v.swirl = 1.0;
    CHECK(gina::render(v) != a); // and the swirl turns
    checkSize(v);
}

// On a list the chosen entry is white, and through tmux to the Pi's
// 16-colour console so is the white stripe: white on white, it never showed
// there. Martin, of the four colours it then got: "the moving sheen seems
// to be blueish? Maybe it would be better if it was a shade color, like
// grey". A list's sheen is a shade: light grey, dark grey, light grey,
// each of them a grey of the Pi's console.
static void testAListsSheenIsAShadeOfGrey()
{
    const int light = 248; // the Pi's light grey
    const int dark = 242;  // and its dark one
    View v = choosing();
    v.mode = textkit::Mode::ANSI256;
    v.animate = true;
    v.animT = 0.6; // mid-sweep
    const auto lit = gina::render(v);
    // Dark in the middle, light on both sides of it.
    int whole = 0;
    for (const std::string &r : lit)
    {
        const std::size_t first = r.find(colour(light));
        const std::size_t middle = r.find(colour(dark));
        const std::size_t last = r.rfind(colour(light));
        if (first != std::string::npos && middle != std::string::npos)
        {
            whole += first < middle && middle < last ? 1 : 0;
        }
    }
    CHECK(whole > 0);
    for (const int c : {229, 219, 159, 153}) // no colours
    {
        CHECK(!contains(lit, colour(c)));
    }
    CHECK(!contains(lit, colour(231))); // and no white stripe: it wouldn't show
    const std::vector<int> band = {light, dark};
    v.animT = 2.0; // between sweeps: plain white again
    const auto dull = gina::render(v);
    for (const int c : band)
    {
        CHECK(!contains(dull, colour(c)));
    }
    // The brew's digits have a colour of their own, and white shows on it:
    // theirs stays the one white stripe.
    View q = quiet();
    q.mode = textkit::Mode::ANSI256;
    q.animate = true;
    q.animT = 0.6;
    const auto brew = gina::render(q);
    CHECK(contains(brew, colour(231)));
    for (const int c : band)
    {
        CHECK(!contains(brew, colour(c)));
    }
}

static void testHelpAndTheSaverComeBeforeTheSizeScreen()
{
    View v = choosing();
    v.overlay = Overlay::Help;
    CHECK(contains(gina::render(v), "/tare"));
    v.overlay = Overlay::None;
    v.saver = true;
    v.saverClock = "14:05";
    CHECK(!contains(gina::render(v), "30-32 g"));
}

// First of all: who is brewing. Two names in big letters, a rolling list.
static View choosingMode()
{
    View v = choosing();
    v.choosingSize = false;
    v.choosingMode = true;
    return v;
}

static void testTheFirstScreenAsksWhoIsBrewing()
{
    View v = choosingMode();
    const auto rows = gina::render(v);
    CHECK(contains(rows, "WHO"));
    CHECK(contains(rows, "just the numbers"));
    CHECK(contains(rows, "step by step"));
    CHECK(inkedRows(rows, 1, v.rows - 1) >= 7); // the names, in big letters
    CHECK(!contains(rows, "15-16 g"));          // not the sizes yet
    CHECK(rows.back().find("choose") != std::string::npos);
    v.modeIndex = 1;
    CHECK(gina::render(v) != rows);
    v.animate = true;
    v.mode = textkit::Mode::ANSI256;
    checkSize(v);
    for (auto [c, r] : {std::pair{80, 24}, std::pair{40, 12}, std::pair{20, 5}})
    {
        v.cols = c;
        v.rows = r;
        checkSize(v);
    }
}

// In the guide the size screen asks its question out loud and says what
// each size amounts to.
static void testTheGuidesSizeScreenSpellsItOut()
{
    View v = choosing();
    v.sizes = {{250.0, 15.0, 16.0, "one big mug"},
               {375.0, 22.5, 24.0, "a mug and a half"},
               {500.0, 30.0, 32.0, "two big mugs"}};
    CHECK(!contains(gina::render(v), "HOW MUCH")); // the barista needs no asking
    CHECK(!contains(gina::render(v), "one big mug"));
    v.wife = true;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "HOW MUCH"));
    CHECK(contains(rows, "one big mug"));
    checkSize(v);
}

static void testAGuideCardSaysOneThing()
{
    View v = choosing();
    v.choosingSize = false;
    v.wife = true;
    v.card = "Grind the beans. Medium, like coarse sand.";
    v.cardNumber = 3;
    v.cardCount = 5;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "STEP 3 OF 5"));
    CHECK(contains(rows, "Grind the beans."));
    CHECK(contains(rows, "Medium, like coarse sand."));
    CHECK(rowOf(rows, "Grind the beans.") != rowOf(rows, "Medium, like")); // a line each
    CHECK(inkedRows(rows, 1, v.rows - 1) >= 4);                            // the step's number, big
    CHECK(rows.back().find("Space next") != std::string::npos);
    CHECK(rows.back().find("Esc back") != std::string::npos);
    v.animate = true;
    checkSize(v);
    v.cols = 40;
    v.rows = 12;
    checkSize(v);
}

static void testTheGuideSpeaksOnTheBrewScreen()
{
    View v = quiet();
    CHECK(!contains(gina::render(v), "Pour slowly"));
    v.guide = "Pour slowly in circles, up to 150 g.";
    CHECK(contains(gina::render(v), "Pour slowly in circles, up to 150 g."));
    v.animate = true; // and while the screen moves
    CHECK(contains(gina::render(v), "Pour slowly in circles, up to 150 g."));
    checkSize(v);
}

// At Christmas the screensaver has snow, trees along the bottom and a
// reindeer walking past, and the clock still bounces above them.
static void testTheChristmasScreensaver()
{
    View v = brewing();
    v.phase = Phase::Done;
    v.saver = true;
    v.saverClock = "14:05";
    v.saverT = 3.0;
    const auto plain = gina::render(v);
    CHECK(!contains(plain, "/^\\"));
    v.season = gina::Season::Christmas;
    const auto xmas = gina::render(v);
    CHECK(contains(xmas, "/^^^\\"));         // a tree
    CHECK(contains(xmas, "(o o)"));          // a reindeer
    CHECK(contains(xmas, "*"));              // snow
    for (int scale = 1; scale <= 3; ++scale) // and no clock: the scene is the show
    {
        bool clock = true;
        for (const std::string &g : gina::hugeNumber("14:05", scale))
        {
            clock = clock && contains(xmas, g);
        }
        CHECK(!clock);
    }
    CHECK(inkedRows(plain, 0, v.rows) >= 4); // the clock screensaver is still the other one
    CHECK(contains(xmas, "press a key") || contains(xmas, "put a cup on"));
    v.saverT = 9.0;
    CHECK(gina::render(v) != xmas); // it all moves
    for (auto [c, r] : {std::pair{100, 30}, std::pair{80, 24}, std::pair{40, 12}, std::pair{20, 5}})
    {
        v.cols = c;
        v.rows = r;
        v.mode = textkit::Mode::ANSI256;
        for (double t : {0.0, 7.7, 31.0})
        {
            v.saverT = t;
            const auto rows = gina::render(v);
            CHECK(static_cast<int>(rows.size()) == r);
            for (const auto &row : rows)
            {
                CHECK(textkit::displayWidth(row) == c);
            }
        }
    }
}

// The profiles menu is a rolling list like the sizes: every name in big
// letters, the one the marker is on bright in the middle with a bar under
// it, the others dim above and below. Nothing in small print.
static void testTheProfilesMenuIsARollingList()
{
    View v = brewing(); // Pour-over is the profile in use
    v.overlay = Overlay::Profiles;
    auto rows = gina::render(v);
    CHECK(contains(rows, "WHICH BREW?"));
    CHECK(inkedRows(rows, 1, v.rows - 1) >= 12); // several names, all in big letters
    for (const char *small : {"94 C", "medium", "Free brew", "Hybrid:", "no steps"})
    {
        CHECK(!contains(rows, small));
    }
    CHECK(rows.back().find("choose") != std::string::npos);
    CHECK(rows.back().find("Esc") != std::string::npos);
    const auto onPourOver = rows;
    v.profileCursor = 2;
    rows = gina::render(v);
    CHECK(rows != onPourOver); // the marker moved, and the list with it
    v.profileScroll = 1.5;     // on its way there
    CHECK(gina::render(v) != rows);
    v.profileScroll = -1.0;
    v.mode = textkit::Mode::ANSI256;
    rows = gina::render(v);
    CHECK(contains(rows, colour(252))); // the chosen one, bright
    CHECK(contains(rows, colour(244))); // the others, dim
    v.animate = true;
    checkSize(v);
    for (int cursor : {0, 4})
    {
        v.profileCursor = cursor;
        checkSize(v);
    }
}

// "Which scale?": the compatible scales in range, a rolling list like the
// profiles; and something to read while there are none.
static void testTheScaleScreenListsWhatIsInRange()
{
    View v = brewing();
    v.overlay = Overlay::Devices;
    v.devices = {{"GINA1379"}, {"GINA0042"}};
    v.deviceCursor = 0;
    auto rows = gina::render(v);
    CHECK(contains(rows, "WHICH SCALE?"));
    CHECK(inkedRows(rows, 1, v.rows - 1) >= 8); // the names, in big letters
    CHECK(!contains(rows, "Looking"));
    CHECK(rows.back().find("choose") != std::string::npos);
    CHECK(rows.back().find("pick") != std::string::npos);
    CHECK(rows.back().find("Esc") != std::string::npos);
    const auto first = rows;
    v.deviceCursor = 1;
    rows = gina::render(v);
    CHECK(rows != first); // the marker moved
    v.animate = true;
    checkSize(v);
}

static void testTheScaleScreenSaysItIsLooking()
{
    View v = brewing();
    v.overlay = Overlay::Devices;
    auto rows = gina::render(v);
    CHECK(contains(rows, "WHICH SCALE?"));
    CHECK(contains(rows, "Looking for scales"));
    CHECK(rows.back().find("pick") == std::string::npos); // nothing to pick
    CHECK(rows.back().find("Esc") != std::string::npos);
    checkSize(v);
    // Where it can't look, it says why instead.
    v.deviceProblem = "This console may not scan: see console/pi/README.md";
    rows = gina::render(v);
    CHECK(contains(rows, "may not scan"));
    CHECK(!contains(rows, "Looking for scales"));
    checkSize(v);
}

// The scale in use stays connected while the list is up. It isn't on the
// list, so it can't be picked again: the screen names it, and Esc keeps it.
static void testTheScaleScreenNamesTheConnectedScaleApartFromTheList()
{
    View v = brewing();
    v.overlay = Overlay::Devices;
    v.deviceConnected = "GINA1379";
    auto rows = gina::render(v);
    CHECK(contains(rows, "GINA1379 is connected"));
    CHECK(contains(rows, "Looking for other scales"));
    CHECK(rows.back().find("pick") == std::string::npos); // nothing to pick
    CHECK(rows.back().find("Esc keeps GINA1379") != std::string::npos);
    checkSize(v);
    v.devices = {{"GINA0042"}};
    rows = gina::render(v);
    CHECK(!contains(rows, "is connected")); // the list has the screen
    CHECK(rows.back().find("pick") != std::string::npos);
    CHECK(rows.back().find("Esc keeps GINA1379") != std::string::npos);
    checkSize(v);
}

static void testSettingsSayHowToChooseAScale()
{
    View v = brewing();
    v.overlay = Overlay::Settings;
    v.settings.scaleName = "GINA1379";
    const auto rows = gina::render(v);
    CHECK(contains(rows, "GINA1379"));
    CHECK(contains(rows, "d scale"));
    checkSize(v);
}

static std::string times(const std::string &_s, int _n)
{
    std::string out;
    for (int i = 0; i < _n; ++i)
    {
        out += _s;
    }
    return out;
}

// b, held: the battery and nothing else, whatever was on the screen.
static void testTheBatteryScreenIsABarAcrossTheScreen()
{
    View v = quiet();
    v.battery = 72;
    v.batteryScreen = true;
    for (Overlay o : {Overlay::None, Overlay::Settings, Overlay::Calibrate})
    {
        v.overlay = o;
        const auto rows = gina::render(v);
        CHECK(contains(rows, "BATTERY"));
        CHECK(!contains(rows, "GINA ")); // no title row: it has the whole screen
        CHECK(!contains(rows, "SETTINGS"));
        // 92 columns of bar at 100 wide, 66 of them lit at 72 %.
        CHECK(contains(rows, " " + times("\xE2\x96\x88", 66) + times("\xE2\x96\x91", 26) + " "));
        CHECK(!contains(rows, "72 %")); // the figure is in big letters
    }
    checkSize(v);
    // Too small for big letters: the figure in plain ones.
    v.overlay = Overlay::None;
    v.cols = 30;
    v.rows = 6;
    CHECK(contains(gina::render(v), "72 %"));
    v.cols = 100;
    v.rows = 30;
    for (int cols : {20, 47, 80})
    {
        for (int rws : {1, 3, 8, 24})
        {
            v.cols = cols;
            v.rows = rws;
            checkSize(v);
        }
    }
}

static void testTheBatteryScreenSaysWhenNothingIsKnown()
{
    View v = quiet();
    v.battery = -1;
    v.batteryScreen = true;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "BATTERY"));
    CHECK(contains(rows, "The scale hasn't said yet"));
    CHECK(!contains(rows, "\xE2\x96\x91"));
    checkSize(v);
}

static void testTheBatteryScreenStaysOffTheDarkScreen()
{
    View v = quiet();
    v.batteryScreen = true;
    v.asleep = true;
    CHECK(!contains(gina::render(v), "BATTERY"));
}

// The row that has _s in it, or nothing.
static std::string rowWith(const std::vector<std::string> &_rows, const std::string &_s)
{
    for (const std::string &r : _rows)
    {
        if (r.find(_s) != std::string::npos)
        {
            return r;
        }
    }
    return std::string();
}

static gina::HeardPods heard(uint16_t _model, int _left, int _right, int _box, bool _charging,
                             double _t)
{
    gina::HeardPods h;
    h.pods.model = _model;
    h.pods.left = _left;
    h.pods.right = _right;
    h.pods.box = _box;
    h.pods.leftCharging = h.pods.rightCharging = _charging;
    h.t = _t;
    return h;
}

// A level from an earlier connection is grey, and says how old it is; a low
// one stays red.
static void testAnOldBatteryLevelLooksOld()
{
    View v = brewing();
    v.mode = textkit::Mode::ANSI256;
    v.connected = false;
    v.battery = 43;
    const std::string yellow = gina::render(v)[0];
    v.batteryOld = true;
    v.batteryAgeS = 11 * 3600.0 + 59.0;
    const std::string grey = gina::render(v)[0];
    CHECK(yellow != grey);
    v.battery = 29;
    const std::string red = gina::render(v)[0];
    v.batteryOld = false;
    CHECK(red == gina::render(v)[0]);

    v.mode = textkit::Mode::NONE;
    v.batteryScreen = true;
    CHECK(!contains(gina::render(v), "h ago"));
    v.batteryOld = true;
    CHECK(contains(gina::render(v), "She said so 11 h ago. She may have less left now."));
    checkSize(v);
    v.connected = true;
    CHECK(contains(gina::render(v), "The new level comes in a minute."));
    v.heardNow = 1000.0;
    v.heard = {heard(0x2027, 100, 100, 40, true, 995.0)};
    CHECK(contains(gina::render(v), "She said so 11 h ago"));
    for (int cols : {20, 47, 80, 100})
    {
        for (int rws : {1, 3, 8, 24})
        {
            v.cols = cols;
            v.rows = rws;
            checkSize(v);
        }
    }
}

// The battery screen, with AirPods heard: the scale's battery on one row,
// then a row for each pair, newest first.
static View batteriesHeard()
{
    View v = quiet();
    v.cols = 80;
    v.rows = 24;
    v.battery = 82;
    v.batteryScreen = true;
    v.heardNow = 1000.0;
    v.heard = {heard(0x2027, 100, 100, 40, true, 995.0), heard(0x2019, 60, 70, -1, false, 750.0)};
    return v;
}

static void testTheBatteryScreenListsTheAirPodsHeard()
{
    const View v = batteriesHeard();
    const auto rows = gina::render(v);
    CHECK(contains(rows, "BATTERIES"));
    const std::string scale = rowWith(rows, "GINA1379");
    CHECK(scale.find("82 %") != std::string::npos);
    CHECK(scale.find("\xE2\x96\x88") != std::string::npos); // a bar
    const std::string pro = rowWith(rows, "AirPods Pro 3");
    CHECK(pro.find("left 100 %") != std::string::npos);
    CHECK(pro.find("right 100 %") != std::string::npos);
    CHECK(pro.find("case  40 %") != std::string::npos);
    CHECK(pro.find("charging") != std::string::npos);
    CHECK(pro.find("just now") != std::string::npos);
    const std::string four = rowWith(rows, "AirPods 4");
    CHECK(four.find("left  60 %") != std::string::npos);
    CHECK(four.find("right  70 %") != std::string::npos);
    CHECK(four.find("case") == std::string::npos); // no case known
    CHECK(four.find("charging") == std::string::npos);
    CHECK(four.find("4 min ago") != std::string::npos);
    // Newest first, under the scale.
    std::size_t at[3] = {0, 0, 0};
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        at[0] = rows[i].find("GINA1379") != std::string::npos ? i : at[0];
        at[1] = rows[i].find("AirPods Pro 3") != std::string::npos ? i : at[1];
        at[2] = rows[i].find("AirPods 4") != std::string::npos ? i : at[2];
    }
    CHECK(at[0] < at[1] && at[1] < at[2]);
    // The colours aren't in a plain render; the figures are.
    checkSize(v);
    for (int cols : {20, 47, 80, 100})
    {
        for (int rws : {1, 3, 8, 24})
        {
            View small = v;
            small.cols = cols;
            small.rows = rws;
            checkSize(small);
        }
    }
}

static void testASingleBatteryRow()
{
    View v = batteriesHeard();
    v.heard = {heard(0x200A, 80, -1, -1, true, 990.0)};
    v.heard[0].pods.single = true;
    const std::string max = rowWith(gina::render(v), "AirPods Max");
    CHECK(max.find(" 80 %") != std::string::npos);
    CHECK(max.find("left") == std::string::npos);
    CHECK(max.find("charging") != std::string::npos);
}

// Nothing heard: the scale's battery as before, and how to hear some.
static void testNothingHeardSaysHowToHearSome()
{
    View v = quiet();
    v.battery = 72;
    v.batteryScreen = true;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "No AirPods heard in the last 10 minutes: open a case nearby."));
    CHECK(!contains(rows, "BATTERIES"));
    CHECK(!contains(rows, "72 %")); // still the figure in big letters
    v.battery = -1;
    CHECK(contains(gina::render(v), "No AirPods heard"));
}

static void testANameUnknownSaysScale()
{
    View v = batteriesHeard();
    v.scaleName.clear();
    v.battery = -1;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "The scale hasn't said yet"));
    CHECK(contains(rows, "AirPods Pro 3"));
}

static View calibrating(int _step)
{
    View v = quiet();
    v.phase = Phase::WaitingForDose;
    v.overlay = Overlay::Calibrate;
    v.calibrate.step = _step;
    v.net = 208.5;
    return v;
}

static void testCalibratingStartsWithAnEmptyScale()
{
    View v = calibrating(0);
    v.net = 0.3;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "CALIBRATE"));
    CHECK(contains(rows, "Take everything off the scale"));
    CHECK(rows.back().find("Space") != std::string::npos);
    CHECK(rows.back().find("zero") != std::string::npos);
    CHECK(rows.back().find("Esc") != std::string::npos);
    checkSize(v);
}

static void testCalibratingShowsTheKnownWeightAgainstTheReading()
{
    View v = calibrating(1);
    auto rows = gina::render(v);
    CHECK(contains(rows, "KNOWN WEIGHT"));
    CHECK(contains(rows, "THE SCALE READS"));
    CHECK(contains(rows, "Type what it weighs"));
    CHECK(!contains(rows, "off by"));
    CHECK(rows.back().find("0-9") != std::string::npos);
    checkSize(v);

    v.calibrate.known = "209";
    rows = gina::render(v);
    CHECK(!contains(rows, "Type what it weighs"));
    CHECK(contains(rows, "off by -0.5 g (-0.24 %)"));
    CHECK(rows.back().find("calibrate") != std::string::npos);
    checkSize(v);

    v.calibrate.problem = "Nothing is on the scale.";
    CHECK(contains(gina::render(v), "Nothing is on the scale."));
    checkSize(v);
}

static void testCalibratingSaysWhatChanged()
{
    View v = calibrating(2);
    v.calibrate.known = "209";
    v.calibrate.wasG = 208.5;
    v.calibrate.before = 21728;
    v.countsPerKg = 21780;
    v.net = 209.0;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "CALIBRATED"));
    CHECK(contains(rows, "It read 208.5 g for 209.0 g: off by -0.5 g (-0.24 %)"));
    CHECK(contains(rows, "21728 -> 21780 counts/kg"));
    CHECK(rows.back().find("done") != std::string::npos);
    checkSize(v);
}

// A scale that sends grams, or a brew in progress: the screen says why not.
static void testCalibratingSaysWhenItCannot()
{
    View v = calibrating(0);
    v.calibrate.blocked = true;
    v.calibrate.problem = "This scale sends grams: there is nothing to calibrate.";
    const auto rows = gina::render(v);
    CHECK(contains(rows, "This scale sends grams"));
    CHECK(!contains(rows, "Take everything off"));
    CHECK(rows.back().find("zero") == std::string::npos);
    checkSize(v);
}

// The scale's own factor is one key away once a local one is in use.
static void testCalibratingOffersTheScalesOwnFactorBack()
{
    View v = calibrating(1);
    CHECK(gina::render(v).back().find("scale's own") == std::string::npos);
    v.calibrationFrom = "local";
    CHECK(gina::render(v).back().find("scale's own") != std::string::npos);
    checkSize(v);
}

static void testCalibratingFitsSmallScreens()
{
    for (int step : {0, 1, 2})
    {
        View v = calibrating(step);
        v.calibrate.known = "209.5";
        for (int cols : {20, 47, 80})
        {
            for (int rws : {1, 3, 8, 24})
            {
                v.cols = cols;
                v.rows = rws;
                checkSize(v);
            }
        }
    }
}

static void testSettingsAndHelpSayHowToCalibrateAndSeeTheBattery()
{
    View v = brewing();
    v.overlay = Overlay::Settings;
    CHECK(contains(gina::render(v), "k calibrate"));
    CHECK(contains(gina::render(v), "i telemetry"));
    v.overlay = Overlay::Help;
    CHECK(contains(gina::render(v), "hold: batteries: the scale's, and AirPods nearby"));
    CHECK(contains(gina::render(v), "calibrate: the scale against a known weight"));
    CHECK(contains(gina::render(v), "telemetry"));
}

// Not connected: another mark, the same name in the same place, and what the
// link is doing after everything that must not move.
static void testTheBannerDoesNotShiftWhenTheScaleConnects()
{
    View v = brewing();
    const std::string on = gina::render(v)[0];
    v.connected = false;
    v.link = "looking for GINA1379";
    v.battery = -1;
    const std::string off = gina::render(v)[0];
    CHECK(off.find("\xC2\xB7 GINA1379") != std::string::npos);
    CHECK(off.find("\xE2\x96\xA0") == std::string::npos);
    CHECK(off.find("looking for GINA1379") != std::string::npos);
    CHECK(on.find("looking") == std::string::npos);
    // Display columns, not bytes: the marks are different lengths in UTF-8.
    auto column = [](const std::string &_row, const std::string &_what)
    { return textkit::displayWidth(_row.substr(0, _row.find(_what))); };
    CHECK(column(on, "GINA1379") == column(off, "GINA1379"));
    // The battery's place is kept before it is known, and left empty: an
    // unlit bar there read as a dead battery.
    CHECK(off.find("\xE2\x96\x91") == std::string::npos);
    CHECK(column(off, "looking") == column(on, "\xE2\x96\x88") + 7);
    // With no scale named yet it is still called something.
    v.scaleName.clear();
    CHECK(gina::render(v)[0].find("\xC2\xB7 GINA ") != std::string::npos);
    checkSize(v);
}

// i: what the banner used to carry, and more of it.
static void testTelemetryHasTheFiguresTheBannerDropped()
{
    View v = brewing();
    v.overlay = Overlay::Telemetry;
    v.battery = 72;
    v.readingsPerS = 10.0;
    auto rows = gina::render(v);
    CHECK(contains(rows, "TELEMETRY"));
    CHECK(contains(rows, "GINA1379"));
    CHECK(contains(rows, "connected"));
    CHECK(contains(rows, "72 %"));
    CHECK(contains(rows, "21728 counts/kg (device)"));
    CHECK(contains(rows, "135.4 g"));
    CHECK(contains(rows, "10 a second"));
    v.connected = false;
    v.link = "looking for GINA1379";
    v.battery = -1;
    rows = gina::render(v);
    CHECK(contains(rows, "looking for GINA1379"));
    CHECK(contains(rows, "not known yet"));
    v.cols = 30;
    v.rows = 6;
    const auto small = gina::render(v);
    CHECK(static_cast<int>(small.size()) == 6);
    for (const std::string &r : small)
    {
        CHECK(textkit::displayWidth(r) == 30);
    }
}

// _text in the big font at _scale: every one of its rows is on the screen.
static bool containsBig(const std::vector<std::string> &_rows, const std::string &_text, int _scale)
{
    for (const std::string &g : gina::hugeNumber(_text, _scale))
    {
        if (!contains(_rows, g))
        {
            return false;
        }
    }
    return true;
}

// After the four amounts of water, the last size is RATIO, in big letters
// like them, and under it what it means: the water follows the coffee.
static void testRatioIsTheLastSize()
{
    View v = choosing();
    v.sizes.push_back({750.0, 45.0, 48.0, "", false});
    v.sizes.push_back({250.0, 15.0, 16.0, "", true});
    v.sizeIndex = 4;
    const auto rows = gina::render(v);
    bool big = false;
    for (int scale = 1; scale <= 3; ++scale)
    {
        big = big || containsBig(rows, "RATIO", scale);
    }
    CHECK(big);
    CHECK(contains(rows, "7.5 g to 125 g"));
    CHECK(contains(rows, "45-48 g"));  // 750 g, the size before it, above it
    CHECK(!contains(rows, "15-16 g")); // its own coffee isn't a size's
}

// Under the band, big: the clock on the left and what's left to go on the
// right, each with a line under it.
static void testWhatIsLeftIsBigUnderTheBand()
{
    View v = quiet(); // 120 of 150 g, at 1:05
    auto rows = gina::render(v);
    CHECK(containsBig(rows, "120.0", 3)); // the weight, still the biggest
    CHECK(containsBig(rows, "30g", 1));
    CHECK(contains(rows, "to go"));
    CHECK(!contains(rows, "30 g to go")); // not in small print on the band
    CHECK(containsBig(rows, "1:05", 1));
    CHECK(contains(rows, "15.4 g coffee"));
    CHECK(!contains(rows, "UNDER"));
    // Side by side: the clock against the left edge, the grams against the right.
    const int at = rowOf(rows, gina::hugeNumber("30g", 1).back());
    CHECK(at >= 0 && at == rowOf(rows, gina::hugeNumber("1:05", 1).back()));
    const std::string &r = rows[static_cast<std::size_t>(at)];
    CHECK(r.rfind(gina::hugeNumber("30g", 1).back()) + gina::hugeNumber("30g", 1).back().size() >=
          r.find_last_not_of(' ') + 1);
    CHECK(r.find(gina::hugeNumber("1:05", 1).back()) == 1);
    v.water = 150.5;
    rows = gina::render(v);
    CHECK(containsBig(rows, "OK", 1));
    CHECK(contains(rows, "on target"));
    v.water = 160.0;
    rows = gina::render(v);
    CHECK(containsBig(rows, "+10g", 1));
    CHECK(contains(rows, "over"));
    v.phase = Phase::WaitingForDose; // the coffee's range, while it's weighed
    v.dose.reset();
    v.net = 8.0;
    rows = gina::render(v);
    CHECK(containsBig(rows, "7.0g", 1)); // to the 15 g the dose starts at
    CHECK(contains(rows, "to go"));
    CHECK(!contains(rows, "add more"));
    CHECK(!contains(rows, "coffee")); // none locked yet
}

// The figures are one size from the empty scale to the last of the water,
// over or not: sized for "+88.8g" of coffee too much, the widest a brew
// shows, so a "+" never shrinks them mid-brew. At the Pi's 100 columns that
// is the size under the big one.
static void testTheBigFiguresKeepOneSizeThroughABrew()
{
    View v = quiet();
    v.phase = Phase::WaitingForDose;
    v.dose.reset();
    v.elapsed = 0.0;
    for (const auto &[net, figure] :
         {std::pair{0.0, "15.0g"}, std::pair{8.0, "7.0g"}, std::pair{15.4, "OK"},
          std::pair{17.0, "+1.0g"}, std::pair{28.0, "+12.0g"}})
    {
        v.net = net;
        CHECK(containsBig(gina::render(v), figure, 1));
    }
    v = quiet();
    for (const auto &[water, figure] : {std::pair{0.0, "150g"}, std::pair{120.0, "30g"},
                                        std::pair{150.0, "OK"}, std::pair{250.0, "+100g"}})
    {
        v.water = water;
        CHECK(containsBig(gina::render(v), figure, 1));
    }
    v.elapsed = 599.0; // 9:59
    CHECK(containsBig(gina::render(v), "9:59", 1));
    // Wider, there is room for the bigger size, "+88.8g" and all.
    v.cols = 130;
    v.water = 120.0;
    CHECK(containsBig(gina::render(v), "30g", 2));
}

// The same while the clock runs, with the swirl and the snow around them.
static void testTheBigFiguresMoveWithTheScreen()
{
    View v = quiet();
    v.animate = true;
    v.animT = 0.6;
    v.swirl = 2.0;
    v.season = gina::Season::Christmas;
    const auto rows = gina::render(v);
    CHECK(containsBig(rows, "30g", 1));
    CHECK(contains(rows, "to go"));
    CHECK(contains(rows, "15.4 g coffee"));
    CHECK(!bandOf(v).empty());
    checkSize(v);
}

// The band is the whole width: no words at its end.
static void testTheBandRunsTheWholeWidth()
{
    View v = quiet();
    const std::string band = bandOf(v);
    CHECK(!band.empty());
    CHECK(textkit::displayWidth(band) == v.cols);
    CHECK(count(band, "\xE2\x96\x88") + count(band, "\xE2\x96\x91") == v.cols - 2);
}

// Narrow or short, the figures shrink, and then are plain text, before the
// weight gives way.
static void testTheBigFiguresGiveWayOnASmallScreen()
{
    View v = quiet();
    v.cols = 40;
    v.rows = 12;
    auto rows = gina::render(v);
    CHECK(contains(rows, "to go"));
    CHECK(inkedRows(rows, 1, 6) >= 3); // the weight is still big
    v.cols = 24;
    v.rows = 8;
    rows = gina::render(v);
    CHECK(contains(rows, "30 g"));
    checkSize(v);
}

// At Christmas the banner's empty middle is a garland: baubles on a string,
// changing colour. Nothing else on the banner moves for it.
static void testTheBannerWearsAGarlandAtChristmas()
{
    View v = quiet();
    v.mode = textkit::Mode::ANSI256;
    const std::string plain = gina::render(v)[0];
    v.season = gina::Season::Christmas;
    const std::string xmas = gina::render(v)[0];
    CHECK(xmas != plain);
    CHECK(textkit::displayWidth(xmas) == v.cols);
    CHECK(count(xmas, "o") >= 4);
    CHECK(count(xmas, "~") >= 10);
    CHECK(count(plain, "~") == 0);
    auto column = [](const std::string &_row, const std::string &_what)
    { return textkit::displayWidth(_row.substr(0, _row.find(_what))); };
    CHECK(column(xmas, "GINA1379") == column(plain, "GINA1379"));
    CHECK(column(xmas, "free brew") == column(plain, "free brew"));
    // It twinkles; without the season the banner stays as it is.
    v.animT = 1.0;
    CHECK(gina::render(v)[0] != xmas);
    v.season = gina::Season::None;
    CHECK(gina::render(v)[0] == plain);
    // Not connected: the status still has its place, the garland what's left.
    v.season = gina::Season::Christmas;
    v.connected = false;
    v.link = "disconnected, looking again";
    const std::string looking = gina::render(v)[0];
    CHECK(looking.find("disconnected, looking again") != std::string::npos);
    CHECK(count(looking, "~") >= 5);
    // No room, no garland.
    v.cols = 50;
    CHECK(count(gina::render(v)[0], "~") == 0);
    checkSize(v);
}

// Up to 26 December the garland says Merry Christmas in its middle, red
// and green, with garland either side of it; narrower, the garland alone,
// then nothing; from the 27th, the garland alone.
static void testTheGarlandSaysMerryChristmas()
{
    View v = quiet();
    v.season = gina::Season::Christmas;
    const std::string top = gina::render(v)[0];
    const auto at = top.find(" Merry Christmas ");
    CHECK(at != std::string::npos);
    CHECK(count(top.substr(0, at == std::string::npos ? 0 : at), "~") >= 2);
    CHECK(at != std::string::npos && count(top.substr(at), "~") >= 2);
    View coloured = v;
    coloured.mode = textkit::Mode::ANSI256;
    const std::string painted = gina::render(coloured)[0];
    CHECK(painted.find("\x1b[38;5;196mM") != std::string::npos);
    CHECK(painted.find("\x1b[38;5;46me") != std::string::npos);
    CHECK(painted.find("\x1b[38;5;196mC") != std::string::npos); // each word starts red
    bool alone = false;
    for (int cols = 100; cols >= 40; --cols)
    {
        View n = v;
        n.cols = cols;
        const std::string row = gina::render(n)[0];
        CHECK(textkit::displayWidth(row) == cols);
        const auto w = row.find(" Merry Christmas ");
        if (w != std::string::npos)
        {
            CHECK(count(row.substr(0, w), "~") >= 2);
            CHECK(count(row.substr(w), "~") >= 2);
        }
        else
        {
            alone = alone || count(row, "~") > 0;
        }
    }
    CHECK(alone);
    View later = v;
    later.newYear = true;
    const std::string newYear = gina::render(later)[0];
    CHECK(newYear.find("Merry Christmas") == std::string::npos);
    CHECK(count(newYear, "~") >= 10);
}

static int flakes(const std::vector<std::string> &_rows, std::size_t _from, std::size_t _to)
{
    int n = 0;
    for (std::size_t i = _from; i < _to && i < _rows.size(); ++i)
    {
        n += count(_rows[i], "*");
    }
    return n;
}

// At Christmas it snows on every screen, behind whatever is on it: in the
// blank cells only, so every word stays readable.
static void testItSnowsOnEveryScreenAtChristmas()
{
    std::vector<std::pair<const char *, View>> screens;
    screens.emplace_back("the sizes", choosing());
    for (Overlay o : {Overlay::Help, Overlay::Settings, Overlay::Telemetry, Overlay::Devices,
                      Overlay::Profiles, Overlay::Calibrate})
    {
        View v = quiet();
        v.overlay = o;
        screens.emplace_back("an overlay", v);
    }
    View done = quiet();
    done.phase = Phase::Done;
    screens.emplace_back("a finished brew", done);
    View battery = quiet();
    battery.batteryScreen = true;
    screens.emplace_back("the battery", battery);
    for (auto &[what, v] : screens)
    {
        // Over a few seconds, as flakes come and go behind what's there.
        int more = 0;
        for (double t = 30.0; t < 35.0; t += 0.5)
        {
            v.animT = t;
            v.season = gina::Season::None;
            const auto none = gina::render(v);
            v.season = gina::Season::Christmas;
            const auto some = gina::render(v);
            more += flakes(some, 1, some.size() - 1) - flakes(none, 1, none.size() - 1);
        }
        v.animT = 3.0;
        v.season = gina::Season::None;
        const auto plain = gina::render(v);
        v.season = gina::Season::Christmas;
        const auto snowy = gina::render(v);
        if (more < 20)
        {
            std::printf("no snow on %s\n", what);
            CHECK(false);
        }
        CHECK(snowy.back() == plain.back()); // the footer is left alone
        for (std::size_t i = 0; i < snowy.size(); ++i)
        {
            CHECK(textkit::displayWidth(snowy[i]) == v.cols);
        }
        v.animT = 4.0;
        CHECK(gina::render(v) != snowy); // it falls
    }
    // Behind the words: help's still says what Space does.
    View v = quiet();
    v.overlay = Overlay::Help;
    v.season = gina::Season::Christmas;
    for (double t = 0.0; t < 20.0; t += 0.5)
    {
        v.animT = t;
        CHECK(contains(gina::render(v), "the next thing: the coffee is in, start"));
    }
    v.mode = textkit::Mode::ANSI256;
    checkSize(v);
    v.cols = 20;
    v.rows = 5;
    checkSize(v);
}

// A row's display cells, for a screen drawn without colour.
static std::vector<std::string> cellsOf(const std::string &_row)
{
    std::vector<std::string> out;
    for (std::size_t i = 0; i < _row.size();)
    {
        const auto ch = static_cast<unsigned char>(_row[i]);
        const std::size_t n = ch < 0x80 ? 1 : ch < 0xE0 ? 2 : ch < 0xF0 ? 3 : 4;
        out.push_back(_row.substr(i, n));
        i += n;
    }
    return out;
}

// Christmas keeps to the open space: every character of the screen's own is
// still there, and nothing of Christmas is within two columns of one on its
// row, nor in a gap with one on both sides within twelve. _v is drawn
// still (no swirl), so all it shows is its own.
static bool christmasKeepsClear(View _v)
{
    _v.animate = false;
    _v.season = gina::Season::None;
    const auto own = gina::render(_v);
    _v.season = gina::Season::Christmas;
    const auto xmas = gina::render(_v);
    bool ok = own.size() == xmas.size() && own.back() == xmas.back();
    for (std::size_t r = 1; ok && r + 1 < own.size(); ++r) // the title has its garland
    {
        const auto a = cellsOf(own[r]);
        const auto b = cellsOf(xmas[r]);
        ok = a.size() == b.size();
        for (std::size_t c = 0; ok && c < a.size(); ++c)
        {
            if (a[c] != " ")
            {
                ok = b[c] == a[c];
                continue;
            }
            if (b[c] == " ")
            {
                continue;
            }
            for (std::size_t d = c >= 2 ? c - 2 : 0; ok && d <= c + 2 && d < a.size(); ++d)
            {
                ok = a[d] == " ";
            }
            // Nor in a gap between two words: shut in on both sides.
            bool left = false;
            bool right = false;
            for (std::size_t d = 1; d <= 12; ++d)
            {
                left = left || (c >= d && a[c - d] != " ");
                right = right || (c + d < a.size() && a[c + d] != " ");
            }
            ok = ok && !(left && right);
        }
        if (!ok)
        {
            std::printf("  own: |%s|\n xmas: |%s|\n", own[r].c_str(), xmas[r].c_str());
        }
    }
    return ok;
}

static void testChristmasNeverCoversAWord()
{
    std::vector<View> screens;
    screens.push_back(quiet());
    View dosing = quiet();
    dosing.phase = Phase::WaitingForDose;
    dosing.dose.reset();
    dosing.net = 8.0;
    screens.push_back(dosing);
    View done = quiet();
    done.phase = Phase::Done;
    screens.push_back(done);
    screens.push_back(brewing()); // v: every word
    for (int i = 0; i < 3; ++i)
    {
        View v = choosing();
        v.sizeIndex = i;
        screens.push_back(v);
        v.sizeStillS = 300.0; // snow lying on the sizes
        screens.push_back(v);
        v.sizeStillS = 0.0;
        v.sizeScroll = i - 0.3;
        v.shakenIndex = std::max(0, i - 1);
        v.shakenStoodS = 300.0;
        v.shakenAgoS = 0.2; // and falling off
        screens.push_back(v);
    }
    for (Overlay o : {Overlay::Help, Overlay::Settings, Overlay::Telemetry, Overlay::Devices,
                      Overlay::Profiles})
    {
        View v = quiet();
        v.overlay = o;
        screens.push_back(v);
    }
    View devices = quiet();
    devices.overlay = Overlay::Devices;
    devices.devices = {{"GINA1379"}, {"Decent Scale"}};
    screens.push_back(devices);
    for (int step : {0, 1, 2})
    {
        View v = calibrating(step);
        v.calibrate.known = "500";
        v.calibrate.wasG = 498.1;
        v.calibrate.before = 21728;
        screens.push_back(v);
    }
    View battery = quiet();
    battery.batteryScreen = true;
    screens.push_back(battery);
    View card = quiet();
    card.phase = Phase::WaitingForDose;
    card.card = "Rinse the filter with hot water, then empty the cup.";
    card.cardNumber = 1;
    card.cardCount = 3;
    screens.push_back(card);
    View mode = choosing();
    mode.choosingSize = false;
    mode.choosingMode = true;
    screens.push_back(mode);
    // The timer's screens (the plan's Task 5; the final review ran these).
    View what = activities();
    screens.push_back(what);
    what.activityIndex = 1;
    what.activityScroll = 1;
    screens.push_back(what);
    what.sizeStillS = 300.0; // snow
    screens.push_back(what);
    for (const int i : {0, 1, 3, 6})
    {
        View t = timerList();
        t.timers = {{"FOLD", 1800, 750.0}, {"BULK", 10800, 9660.0}};
        t.recents = {{"OVEN", 40}};
        t.timerIndex = i;
        t.timerScroll = i;
        screens.push_back(t);
        t.sizeStillS = 300.0;
        screens.push_back(t);
    }
    screens.push_back(doneScreen());
    View late = doneScreen();
    late.done.late = true;
    late.done.step = "COLD RETARD";
    screens.push_back(late);
    int checked = 0;
    for (const View &screen : screens)
    {
        for (auto [c, r] :
             {std::pair{100, 30}, std::pair{80, 24}, std::pair{47, 16}, std::pair{30, 10}})
        {
            // Santa: not now, on his way across, and with presents under the trees.
            for (double t : {60.0, 2.0, 6.0, 10.0, 420.0})
            {
                View v = screen;
                v.cols = c;
                v.rows = r;
                v.animT = t;
                CHECK(christmasKeepsClear(v));
                ++checked;
            }
        }
    }
    CHECK(checked > 300);
}

// The brew screen moves while the clock runs: the scene goes over the swirl,
// never over the numbers.
static void testChristmasGoesOverTheSwirlNotTheNumbers()
{
    View v = quiet();
    v.animate = true;
    v.swirl = 1.3;
    for (double t : {60.0, 6.0})
    {
        v.animT = t;
        View still = v;
        still.animate = false;
        const auto own = gina::render(still);
        v.season = gina::Season::Christmas;
        const auto xmas = gina::render(v);
        v.season = gina::Season::None;
        for (std::size_t r = 1; r + 1 < own.size(); ++r)
        {
            const auto a = cellsOf(own[r]);
            const auto b = cellsOf(xmas[r]);
            for (std::size_t c = 0; c < a.size() && c < b.size(); ++c)
            {
                if (a[c] != " ")
                {
                    CHECK(b[c] == a[c]);
                }
            }
        }
    }
}

// Snow-covered pines along the bottom of the screen, standing on snow.
static void testAForestOfSnowyPinesAlongTheBottom()
{
    View v = quiet();
    v.animT = 60.0; // Santa isn't flying
    const auto plain = gina::render(v);
    v.season = gina::Season::Christmas;
    const auto xmas = gina::render(v);
    const std::size_t ground = static_cast<std::size_t>(v.rows - 3); // the body's last row
    CHECK(count(xmas[ground], "|") >= 6);                            // trunks
    CHECK(count(xmas[ground], "_") >= 60);                           // and snow between them
    CHECK(count(xmas[ground - 1], "^") >= 20);
    CHECK(count(xmas[ground - 1], "/") >= 6);
    CHECK(count(xmas[ground - 2], "/^") >= 3); // some taller
    CHECK(!contains(plain, "/^\\"));
    // It stands still while the snow falls: here with Santa away and his
    // present lying still in front of it, its toy out.
    v.animT = 35.0;
    const auto still = gina::render(v);
    v.animT = 36.0;
    const auto later = gina::render(v);
    for (std::size_t r = ground - 3; r <= ground; ++r)
    {
        CHECK(cellsOf(later[r]).size() == cellsOf(still[r]).size());
        CHECK(count(later[r], "^") == count(still[r], "^"));
    }
    // Green, with snow on it, on brown trunks.
    v.mode = textkit::Mode::ANSI256;
    const auto painted = gina::render(v);
    std::string forest;
    for (std::size_t r = ground - 3; r <= ground; ++r)
    {
        forest += painted[r];
    }
    CHECK(forest.find(colour(64)) != std::string::npos);
    CHECK(forest.find(colour(231)) != std::string::npos);
    CHECK(forest.find(colour(101)) != std::string::npos);
    // The numbers above it are untouched: their strokes, that is. Snow may
    // fall in the blank end of one of their rows, as anywhere that's open.
    v.mode = textkit::Mode::NONE;
    for (std::string g : gina::hugeNumber("30g", 1))
    {
        g.erase(0, g.find_first_not_of(' '));
        g.erase(g.find_last_not_of(' ') + 1);
        CHECK(contains(xmas, g));
    }
    CHECK(contains(xmas, "15.4 g coffee"));
}

// Santa's column on the screen, or -1 when he isn't on it.
static int santaAt(const std::vector<std::string> &_rows)
{
    for (const std::string &r : _rows)
    {
        const auto at = r.find("(\")");
        if (at != std::string::npos)
        {
            return textkit::displayWidth(r.substr(0, at));
        }
    }
    return -1;
}

// The middle of Santa's sack of presents in the sleigh, or -1.
static int sackAt(const std::vector<std::string> &_rows)
{
    for (const std::string &r : _rows)
    {
        for (const char *sack : {"#&%", "%&#"})
        {
            const auto at = r.find(sack);
            if (at != std::string::npos)
            {
                return textkit::displayWidth(r.substr(0, at)) + 1;
            }
        }
    }
    return -1;
}

// Every 45 seconds Santa crosses the sky, left to right, in his sleigh,
// with three reindeer and Rudolph out in front, his nose red.
static void testSantaFliesOverOnceInAWhile()
{
    View v = quiet();
    v.season = gina::Season::Christmas;
    v.animT = 60.0;
    CHECK(santaAt(gina::render(v)) < 0);
    v.animT = 6.0;
    const auto rows = gina::render(v);
    const int at = santaAt(rows);
    CHECK(at >= 0);
    CHECK(rowOf(rows, "(\")") >= 1 && rowOf(rows, "(\")") <= 3); // in the sky, up top
    int deer = 0;
    for (const std::string &r : rows)
    {
        deer += count(r, "/'>");
    }
    CHECK(deer == 3);
    CHECK(contains(rows, "/'@")); // Rudolph
    v.animT = 7.0;
    CHECK(santaAt(gina::render(v)) > at); // on his way
    v.mode = textkit::Mode::ANSI256;
    v.animT = 6.0;
    const auto painted = gina::render(v);
    const std::string nose = colour(196) + "@";
    CHECK(contains(painted, nose));
    // And he's back: six to eight times in five minutes.
    v.mode = textkit::Mode::NONE;
    int crossings = 0;
    bool was = false;
    for (double t = 0.0; t < 300.0; t += 0.5)
    {
        v.animT = t;
        const bool over = santaAt(gina::render(v)) >= 0;
        crossings += over && !was ? 1 : 0;
        was = over;
    }
    CHECK(crossings >= 6 && crossings <= 8);
    v.season = gina::Season::None;
    CHECK(santaAt(gina::render(v)) < 0);
}

// The screensaver has its own Christmas: Santa flies over that too.
static void testSantaFliesOverTheScreensaver()
{
    View v = quiet();
    v.saver = true;
    v.season = gina::Season::Christmas;
    v.saverT = 6.0;
    const auto rows = gina::render(v);
    CHECK(santaAt(rows) >= 0);
    CHECK(contains(rows, "put a cup on or press a key")); // still says what wakes it
    v.saverT = 60.0;
    CHECK(santaAt(gina::render(v)) < 0);
    for (auto [c, r] : {std::pair{100, 30}, std::pair{40, 12}, std::pair{20, 5}})
    {
        v.cols = c;
        v.rows = r;
        v.saverT = 6.0;
        const auto small = gina::render(v);
        CHECK(static_cast<int>(small.size()) == r);
        for (const std::string &row : small)
        {
            CHECK(textkit::displayWidth(row) == c);
        }
    }
}

// A small screen has room for the snow, not the forest or the sleigh.
static void testTheSceneNeedsRoom()
{
    View v = quiet();
    v.season = gina::Season::Christmas;
    v.animT = 6.0;
    v.cols = 30;
    v.rows = 10;
    const auto rows = gina::render(v);
    CHECK(!contains(rows, "/^\\"));
    CHECK(santaAt(rows) < 0);
    checkSize(v);
}

// The yellow stars on the screen, as row * 1000 + column.
static std::vector<int> starsOn(const std::vector<std::string> &_rows)
{
    std::vector<int> out;
    const std::string star = colour(226) + "*";
    for (std::size_t r = 1; r + 1 < _rows.size(); ++r) // not the title's garland
    {
        for (auto at = _rows[r].find(star); at != std::string::npos;
             at = _rows[r].find(star, at + 1))
        {
            out.push_back(static_cast<int>(r) * 1000 +
                          textkit::displayWidth(_rows[r].substr(0, at)));
        }
    }
    return out;
}

// Whether lights seen at moments (_seen: those lit at each, _every: all of
// them) blink each on a timer of its own: at some moment one is lit and
// another isn't, and at another the other way round; and none is lit at
// every moment, nor at none.
static bool blinkOnTheirOwn(const std::vector<std::vector<int>> &_seen,
                            const std::vector<int> &_every)
{
    auto litAt = [](const std::vector<int> &_lit, int _at)
    { return std::find(_lit.begin(), _lit.end(), _at) != _lit.end(); };
    bool apart = false;
    for (std::size_t i = 0; i < _every.size() && !apart; ++i)
    {
        for (std::size_t j = 0; j < _every.size() && !apart; ++j)
        {
            bool iNotJ = false;
            bool jNotI = false;
            for (const auto &lit : _seen)
            {
                const bool a = litAt(lit, _every[i]);
                const bool b = litAt(lit, _every[j]);
                iNotJ = iNotJ || (a && !b);
                jNotI = jNotI || (b && !a);
            }
            apart = iNotJ && jNotI;
        }
    }
    bool blinking = apart;
    for (int at : _every)
    {
        int lit = 0;
        for (const auto &l : _seen)
        {
            lit += litAt(l, at) ? 1 : 0;
        }
        blinking = blinking && lit > 0 && lit < static_cast<int>(_seen.size());
    }
    return blinking;
}

// Some of the pines have a star on top, yellow, and each blinks on a timer
// of its own.
static void testSomePinesHaveStarsThatBlinkOnTheirOwnTimers()
{
    View v = quiet();
    v.season = gina::Season::Christmas;
    v.mode = textkit::Mode::ANSI256;
    std::vector<std::vector<int>> seen;
    std::vector<int> every;
    for (double t = 30.0; t < 40.0; t += 0.1) // Santa is away, nothing going
    {
        v.animT = t;
        seen.push_back(starsOn(gina::render(v)));
        every.insert(every.end(), seen.back().begin(), seen.back().end());
    }
    std::sort(every.begin(), every.end());
    every.erase(std::unique(every.begin(), every.end()), every.end());
    CHECK(every.size() >= 5); // some trees, not one
    const int ground = v.rows - 3;
    for (int at : every)
    {
        CHECK(at / 1000 >= ground - 4 && at / 1000 < ground); // over the trees
    }
    CHECK(blinkOnTheirOwn(seen, every));
}

// The screensaver's Christmas stands in the same snowy forest as every other
// screen, and its reindeer still walk and graze in front of it.
static void testTheScreensaverStandsInTheSameForest()
{
    View v = brewing();
    v.phase = Phase::Done;
    v.saver = true;
    v.season = gina::Season::Christmas;
    v.saverT = 60.0; // Santa is away
    const auto rows = gina::render(v);
    const std::size_t ground = rows.size() - 1;
    // Not its old trees, whose trunks were a brown "|_|" (a present has one in
    // its wrapping, and a reindeer's legs by a trunk make one).
    v.mode = textkit::Mode::ANSI256;
    CHECK(!contains(gina::render(v), colour(101) + "|_|"));
    v.mode = textkit::Mode::NONE;
    CHECK(count(rows[ground], "_") >= 40); // snow on the ground
    CHECK(count(rows[ground - 1], "^") >= 10);
    CHECK(contains(rows, "(o o)")); // the reindeer
    CHECK(contains(rows, "put a cup on or press a key"));
    v.mode = textkit::Mode::ANSI256;
    bool stars = false;
    for (double t = 60.0; t < 64.0 && !stars; t += 0.25)
    {
        v.saverT = t;
        stars = !starsOn(gina::render(v)).empty();
    }
    CHECK(stars); // with its stars blinking
}

// The stars in the sky, yellow: a '+' as one lights, then a '.' while it
// shines. As row * 1000 + column, and which glyph.
static std::vector<std::pair<int, char>> skyOn(const std::vector<std::string> &_rows)
{
    std::vector<std::pair<int, char>> out;
    for (char glyph : {'+', '.'})
    {
        const std::string star = colour(226) + glyph;
        for (std::size_t r = 1; r + 1 < _rows.size(); ++r)
        {
            for (auto at = _rows[r].find(star); at != std::string::npos;
                 at = _rows[r].find(star, at + 1))
            {
                out.push_back(
                    {static_cast<int>(r) * 1000 + textkit::displayWidth(_rows[r].substr(0, at)),
                     glyph});
            }
        }
    }
    return out;
}

// Behind it all, stars all over the sky above the forest, each twinkling on
// a timer of its own.
static void testTheSkyIsFullOfTwinklingStars()
{
    View v = quiet();
    v.season = gina::Season::Christmas;
    v.mode = textkit::Mode::ANSI256;
    std::vector<std::vector<int>> seen;
    std::vector<int> every;
    bool flared = false;
    bool shone = false;
    for (double t = 30.0; t < 40.0; t += 0.1) // Santa is away, nothing going
    {
        v.animT = t;
        seen.emplace_back();
        for (auto [at, glyph] : skyOn(gina::render(v)))
        {
            seen.back().push_back(at);
            flared = flared || glyph == '+';
            shone = shone || glyph == '.';
        }
        every.insert(every.end(), seen.back().begin(), seen.back().end());
    }
    std::sort(every.begin(), every.end());
    every.erase(std::unique(every.begin(), every.end()), every.end());
    CHECK(every.size() >= 15);
    CHECK(flared && shone);
    const int ground = v.rows - 3;
    bool left = false;
    bool right = false;
    bool high = false;
    bool low = false;
    for (int at : every)
    {
        CHECK(at / 1000 >= 1 && at / 1000 < ground - 4); // above the stars on the trees
        left = left || at % 1000 < v.cols / 3;
        right = right || at % 1000 >= v.cols * 2 / 3;
        high = high || at / 1000 < ground / 3;
        low = low || at / 1000 >= ground / 2;
    }
    CHECK(left && right && high && low); // all over it
    CHECK(blinkOnTheirOwn(seen, every));
    // Behind Santa: he flies in front of them.
    v.mode = textkit::Mode::NONE;
    v.animT = 6.0;
    CHECK(contains(gina::render(v), "/'@"));
    // And over the screensaver's forest too.
    v.mode = textkit::Mode::ANSI256;
    v.saver = true;
    v.saverT = 60.0;
    while (gina::blizzard(v.saverT) > 0.0)
    {
        v.saverT += 0.5; // a calm moment
    }
    CHECK(skyOn(gina::render(v)).size() >= 5);
    // A blizzard hides them.
    double height = 60.0;
    while (gina::blizzard(height) < 1.0)
    {
        height += 0.5;
    }
    v.saverT = height + 5.0;
    CHECK(skyOn(gina::render(v)).empty());
}

// What is on the box at row * 1000 + column of its bottom left, over its six
// columns: _up rows above it (1: where the lid is, " _\/_ " while it is shut).
static std::string onTheBox(const std::vector<std::string> &_rows, int _box, int _up = 1)
{
    const int r = _box / 1000 - _up;
    if (r < 0)
    {
        return "";
    }
    const auto cells = cellsOf(_rows[static_cast<std::size_t>(r)]);
    std::string out;
    for (int c = _box % 1000; c < _box % 1000 + 6 && c < static_cast<int>(cells.size()); ++c)
    {
        out += cells[static_cast<std::size_t>(c)];
    }
    return out;
}

// The presents on the screen, as row * 1000 + column of a box's bottom left:
// a box with its lid on, or with what came out of it sitting in it.
//    _\/_       /\_/\
//   |_||_|      (^.^)
//              |_||_|
static std::vector<int> presentsOn(const std::vector<std::string> &_rows)
{
    std::vector<int> out;
    for (std::size_t r = 1; r < _rows.size(); ++r)
    {
        for (auto at = _rows[r].find("|_||_|"); at != std::string::npos;
             at = _rows[r].find("|_||_|", at + 1))
        {
            const int box =
                static_cast<int>(r) * 1000 + textkit::displayWidth(_rows[r].substr(0, at));
            if (onTheBox(_rows, box) != "      ")
            {
                out.push_back(box);
            }
        }
    }
    return out;
}

// As Santa goes over he drops a present: it falls from under the sleigh and
// lands on the snow in front of the trees, and lies there a while.
static void testSantaDropsAPresentAsHeGoesOver()
{
    View v = quiet();
    v.season = gina::Season::Christmas;
    const int ground = v.rows - 3;
    v.animT = 1.0;
    CHECK(presentsOn(gina::render(v)).empty()); // not yet
    std::vector<int> fell;
    int col = -1;
    for (double t = 1.0; t < 30.0; t += 0.05)
    {
        v.animT = t;
        const auto rows = gina::render(v);
        const auto p = presentsOn(rows);
        CHECK(p.size() <= 1);
        if (p.empty())
        {
            continue;
        }
        if (col < 0)
        {
            col = p.front() % 1000;
        }
        CHECK(p.front() % 1000 == col); // straight down
        if (fell.empty() || fell.back() != p.front() / 1000)
        {
            fell.push_back(p.front() / 1000);
        }
    }
    CHECK(fell.size() >= 4); // seen falling
    CHECK(std::is_sorted(fell.begin(), fell.end()));
    CHECK(!fell.empty() && fell.back() == ground); // on the snow
    // (From his sack: testSantaComesADifferentWayEachTime, in an open sky. Here
    // the screen's own words can hide it for its first rows down.)
    v.animT = 40.0; // before the next crossing
    CHECK(presentsOn(gina::render(v)) == std::vector<int>{ground * 1000 + col});
    // Every time he comes over there's another, beside the one before.
    for (double t : {3 * gina::SANTA_EVERY_S + 30.0, 10 * gina::SANTA_EVERY_S + 30.0})
    {
        v.animT = t;
        const auto p = presentsOn(gina::render(v));
        CHECK(!p.empty() && p.size() <= 2);
        for (std::size_t i = 0; i < p.size(); ++i)
        {
            CHECK(p[i] / 1000 == ground);
            for (std::size_t j = i + 1; j < p.size(); ++j)
            {
                CHECK(std::abs(p[i] % 1000 - p[j] % 1000) >= 6); // side by side
            }
        }
    }
    // Wrapped in red, with a yellow ribbon, among others.
    v.mode = textkit::Mode::ANSI256;
    v.animT = 4 * gina::SANTA_EVERY_S + 30.0; // the fifth: red and yellow
    const auto painted = gina::render(v);
    CHECK(painted[static_cast<std::size_t>(ground)].find(colour(196) + "|_") != std::string::npos);
    CHECK(painted[static_cast<std::size_t>(ground)].find(colour(226) + "||") != std::string::npos);
    // The screensaver's Santa drops them too.
    v.mode = textkit::Mode::NONE;
    v.saver = true;
    v.saverT = 40.0;
    CHECK(presentsOn(gina::render(v)).size() == 1);
    // Not when it isn't Christmas.
    v.season = gina::Season::None;
    v.saver = false;
    CHECK(presentsOn(gina::render(v)).empty());
}

// Santa doesn't come the same way every time: the first time left to right
// along the top, then each crossing its own way and at a height of its own,
// always in the sky over the trees, his team out in front and the present
// dropping from under him.
static void testSantaComesADifferentWayEachTime()
{
    View v = quiet();
    v.saver = true; // an open sky, nothing to hide behind
    v.season = gina::Season::Christmas;
    int rightward = 0;
    int leftward = 0;
    std::vector<int> heights;
    for (int k = 0; k < 12; ++k)
    {
        v.saverT = k * gina::SANTA_EVERY_S + 7.0; // halfway across
        const auto rows = gina::render(v);
        const int row = rowOf(rows, "(\")");
        const int at = santaAt(rows);
        CHECK(row >= 4 &&
              row + 2 < v.rows - 5); // under the line that says what wakes it, over the trees
        CHECK(k != 0 || row == 4);   // the first time along the top
        if (std::find(heights.begin(), heights.end(), row) == heights.end())
        {
            heights.push_back(row);
        }
        v.saverT += 1.0;
        const int later = santaAt(gina::render(v));
        CHECK(later != at);
        const bool right = later > at;
        rightward += right ? 1 : 0;
        leftward += right ? 0 : 1;
        if (k == 0)
        {
            CHECK(right); // the first time: left to right
        }
        // Rudolph leads, his nose to the front.
        const std::size_t r = static_cast<std::size_t>(rowOf(rows, right ? "/'@" : "@'\\"));
        const int nose = textkit::displayWidth(rows[r].substr(0, rows[r].find('@')));
        CHECK(right ? nose > at : nose < at);
        // The present comes from his sack, under the sleigh's runner, whichever
        // way it goes.
        for (double t = k * gina::SANTA_EVERY_S; t < k * gina::SANTA_EVERY_S + 14.0; t += 0.05)
        {
            v.saverT = t;
            const auto now = gina::render(v);
            const auto p = presentsOn(now);
            if (std::any_of(p.begin(), p.end(), [&](int _p) { return _p / 1000 == row + 4; }))
            {
                const auto first =
                    std::find_if(p.begin(), p.end(), [&](int _p) { return _p / 1000 == row + 4; });
                CHECK(std::abs(*first % 1000 + 3 - sackAt(now)) <= 2);
                break;
            }
        }
    }
    CHECK(rightward >= 3 && leftward >= 3);
    CHECK(heights.size() >= 4);
}

// In December the day of the month hangs on one of the tall pines, in a red
// bauble: a different tree from day to day, and always one that can be seen.
static void testTheDayOfDecemberHangsOnAPine()
{
    View v = quiet();
    v.season = gina::Season::Christmas;
    v.animT = 60.0;
    const std::size_t tier = static_cast<std::size_t>(v.rows - 4); // the pines' lowest boughs
    std::vector<int> cols;
    for (int day = 1; day <= 31; ++day)
    {
        v.decemberDay = day;
        const auto rows = gina::render(v);
        const std::string bauble = "(" + std::to_string(day) + ")";
        const auto at = rows[tier].find(bauble);
        CHECK(at != std::string::npos);
        if (at == std::string::npos)
        {
            continue;
        }
        // Hung among the boughs.
        CHECK(at > 0 && rows[tier][at - 1] == '^');
        const char after = rows[tier][at + bauble.size()];
        CHECK(after == '^' || after == '\\');
        cols.push_back(static_cast<int>(at));
        // Seen on the size screen too, where words hide some of the trees.
        View c = choosing();
        c.season = gina::Season::Christmas;
        c.animT = 60.0;
        c.decemberDay = day;
        CHECK(contains(gina::render(c), bauble));
        // No present lies in front of it, nor what came out of one.
        for (int k = 7; k <= 12; ++k)
        {
            v.animT = k * gina::SANTA_EVERY_S + 30.0;
            const auto later = gina::render(v);
            CHECK(!presentsOn(later).empty());
            CHECK(later[tier].find(bauble) == at);
        }
        v.animT = 60.0;
    }
    std::sort(cols.begin(), cols.end());
    cols.erase(std::unique(cols.begin(), cols.end()), cols.end());
    CHECK(cols.size() >= 3); // not always the same tree
    // Red, with the day in gold.
    v.decemberDay = 7;
    v.mode = textkit::Mode::ANSI256;
    const auto painted = gina::render(v);
    CHECK(painted[tier].find(colour(196) + "(") != std::string::npos);
    CHECK(painted[tier].find(colour(226) + "7") != std::string::npos);
    // Not before December: Advent starts in November.
    v.mode = textkit::Mode::NONE;
    v.decemberDay = 0;
    const auto november = gina::render(v);
    CHECK(november[tier].find_first_of("0123456789") == std::string::npos);
    // The screensaver's forest has it too.
    v.saver = true;
    v.decemberDay = 24;
    bool seen = false;
    for (double t = 60.0; t < 120.0 && !seen; t += 5.0) // the reindeer walk in front
    {
        v.saverT = t;
        seen = contains(gina::render(v), "(24)");
    }
    CHECK(seen);
}

// Plain rows as cells, a glyph each, so a column is a column.
static std::vector<std::vector<std::string>> gridOf(const std::vector<std::string> &_rows)
{
    std::vector<std::vector<std::string>> out;
    for (const std::string &row : _rows)
    {
        std::vector<std::string> cells;
        for (std::size_t i = 0; i < row.size();)
        {
            const auto ch = static_cast<unsigned char>(row[i]);
            const std::size_t n = ch < 0x80 ? 1 : ch < 0xE0 ? 2 : ch < 0xF0 ? 3 : 4;
            cells.push_back(row.substr(i, n));
            i += n;
        }
        out.push_back(cells);
    }
    return out;
}

static std::string cellAt(const std::vector<std::vector<std::string>> &_g, int _row, int _col)
{
    if (_row < 0 || _row >= static_cast<int>(_g.size()) || _col < 0 ||
        _col >= static_cast<int>(_g[static_cast<std::size_t>(_row)].size()))
    {
        return "";
    }
    return _g[static_cast<std::size_t>(_row)][static_cast<std::size_t>(_col)];
}

// The Christmas star's middle: a '*' with a '-' either side. {-1, -1}: none.
static std::pair<int, int> starAt(const std::vector<std::vector<std::string>> &_g)
{
    for (int r = 0; r < static_cast<int>(_g.size()); ++r)
    {
        for (int c = 1; c + 1 < static_cast<int>(_g[static_cast<std::size_t>(r)].size()); ++c)
        {
            if (cellAt(_g, r, c) == "*" && cellAt(_g, r, c - 1) == "-" &&
                cellAt(_g, r, c + 1) == "-")
            {
                return {r, c};
            }
        }
    }
    return {-1, -1};
}

// How much of the star shines: the cells of its rays, out from the middle.
static int starLight(const std::vector<std::vector<std::string>> &_g, std::pair<int, int> _at)
{
    const int r = _at.first;
    const int c = _at.second;
    int n = 0;
    auto ray = [&](int _dr, int _dc, const char *_glyph)
    {
        for (int d = 1; cellAt(_g, r + _dr * d, c + _dc * d) == _glyph; ++d)
        {
            ++n;
        }
    };
    ray(0, -1, "-");
    ray(0, 1, "-");
    ray(-1, 0, "|");
    ray(1, 0, "|");
    ray(-1, -1, "\\");
    ray(1, 1, "\\");
    ray(-1, 1, "/");
    ray(1, -1, "/");
    return n;
}

// The screensaver at Christmas on _day of December, Santa away.
static View christmasNight(int _day)
{
    View v = quiet();
    v.season = gina::Season::Christmas;
    v.saver = true;
    v.saverT = 60.0;
    v.decemberDay = _day;
    return v;
}

// Over the Christmas sky a star shines, the one the wise men follow. It grows
// brighter every day of December, its rays longer and more of them, and
// shines its brightest from Christmas Eve, the tips of its rays white.
static void testTheStarShinesBrighterEveryDayToChristmasEve()
{
    int before = 0;
    std::pair<int, int> first{-1, -1};
    for (int day = 1; day <= 31; ++day)
    {
        const auto g = gridOf(gina::render(christmasNight(day)));
        const auto at = starAt(g);
        CHECK(at.first >= 0);
        if (at.first < 0)
        {
            continue;
        }
        const int light = starLight(g, at);
        CHECK(day <= 24 ? light > before : light == before);
        before = std::max(before, light);
        if (day == 1)
        {
            first = at;
        }
        CHECK(at == first); // it stays where it is, and grows
    }
    // Before December, and on New Year's Day, it shines as on the first.
    const auto g0 = gridOf(gina::render(christmasNight(0)));
    const auto g1 = gridOf(gina::render(christmasNight(1)));
    CHECK(starAt(g0) == starAt(g1));
    CHECK(starLight(g0, starAt(g0)) == starLight(g1, starAt(g1)));
    // Gold early on; on Christmas Eve white at the tips.
    View v = christmasNight(2);
    v.mode = textkit::Mode::ANSI256;
    CHECK(!contains(gina::render(v), colour(231) + "-"));
    v.decemberDay = 24;
    CHECK(contains(gina::render(v), colour(231) + "-"));
    CHECK(contains(gina::render(v), colour(226) + "*"));
    // Every screen has it, behind what it shows.
    View brew = quiet();
    brew.season = gina::Season::Christmas;
    brew.animT = 60.0;
    brew.decemberDay = 24;
    CHECK(starAt(gridOf(gina::render(brew))).first >= 0);
    View sizes = choosing();
    sizes.season = gina::Season::Christmas;
    sizes.animT = 60.0;
    sizes.decemberDay = 24;
    CHECK(starAt(gridOf(gina::render(sizes))).first >= 0);
}

// The columns of the wise men's crowns, gold 'w's, on _row.
static std::vector<int> crownsOn(const std::vector<std::vector<std::string>> &_g, int _row)
{
    std::vector<int> out;
    for (int c = 0; c < static_cast<int>(_g[static_cast<std::size_t>(_row)].size()); ++c)
    {
        if (cellAt(_g, _row, c) == "w")
        {
            out.push_back(c);
        }
    }
    return out;
}

// Three wise men on camels ride along the snow toward the star, from the
// east, on the right. They come into sight on the 20th of December, the
// first one's head and crown in from the edge, the others after him, and
// come nearer each day, and on Christmas Eve they are off their camels and
// stand side by side at the stable, close to the baby.
static void testThreeWiseMenRideToTheStar()
{
    std::vector<int> leads;
    std::size_t before = 0;
    for (int day = 1; day <= 31; ++day)
    {
        // A toy jumping out of a present in front of them may hide a crown
        // for a moment: the most seen in three seconds.
        View v = christmasNight(day);
        std::vector<int> crowns;
        std::vector<std::vector<std::string>> g;
        for (double t : {60.0, 61.0, 62.0})
        {
            v.saverT = t;
            const auto now = gridOf(gina::render(v));
            // The ground is the bottom row: on camels, then on foot.
            const auto seen = crownsOn(now, v.rows - (day >= 24 ? 3 : 5));
            if (seen.size() > crowns.size())
            {
                crowns = seen;
                g = now;
            }
        }
        if (day < 20)
        {
            CHECK(crowns.empty()); // not in sight yet
            continue;
        }
        CHECK(!crowns.empty());
        if (crowns.empty())
        {
            continue;
        }
        CHECK(crowns.size() >= before); // one after another into sight
        before = crowns.size();
        if (day == 20)
        {
            CHECK(crowns.size() == 1 && crowns.front() >= v.cols - 4); // just come on
        }
        if (day >= 22)
        {
            CHECK(crowns.size() == 3);
        }
        if (!leads.empty())
        {
            CHECK(crowns.front() <= leads.back()); // never back the way they came
        }
        leads.push_back(crowns.front());
        if (day >= 24)
        {
            const int star = starAt(g).second; // by the stable under it
            // Side by side against it, none more than a stable's width away.
            CHECK(crowns == std::vector<int>({star + 7, star + 10, star + 13}));
        }
    }
    CHECK(leads.size() == 12 && leads.front() - leads[4] >= 40); // the way is long
    CHECK(leads.size() == 12 && leads[2] < leads.front() && leads[2] > leads[4]);
    // Not before December.
    const View november = christmasNight(0);
    CHECK(crownsOn(gridOf(gina::render(november)), november.rows - 5).empty());
    // On the way the camels walk; arrived, they stand.
    View v = quiet();
    v.season = gina::Season::Christmas;
    auto legs = [&](double _t)
    {
        v.animT = _t;
        const auto g = gridOf(gina::render(v));
        const auto crowns = crownsOn(g, v.rows - 7); // the ground is above the key line
        std::string out;
        for (int c : crowns)
        {
            for (int d = -3; d <= 2; ++d)
            {
                out += cellAt(g, v.rows - 3, c + d);
            }
        }
        return out;
    };
    v.decemberDay = 23;
    CHECK(!legs(60.0).empty());
    CHECK(legs(60.0) != legs(60.4));
    // At the stable all three stand, whatever list is up: a camel's length
    // apart, the text in the middle hid one and left a gap.
    for (const View &list : {timerList(), activities(), choosing(), quiet()})
    {
        View e = list;
        e.season = gina::Season::Christmas;
        e.decemberDay = 24;
        for (double t : {60.0, 60.4})
        {
            e.animT = t;
            const auto g = gridOf(gina::render(e));
            for (int c : {23, 26, 29}) // the stable's wall is at 21
            {
                CHECK(cellAt(g, e.rows - 5, c) == "w");
                CHECK(cellAt(g, e.rows - 4, c) == "o");
                CHECK(cellAt(g, e.rows - 3, c) == "#");
            }
        }
    }
    // Santa's catching game has the ground to itself.
    v.decemberDay = 23;
    v.catchGame.on = true;
    CHECK(legs(60.0).empty());
}

// On Christmas Eve, and after, a beam of light falls from the star onto the
// wise men under it: gold ':'s down to over the first one's crown.
static void testOnChristmasEveTheStarShinesOnThem()
{
    auto beam = [](int _day)
    {
        View v = christmasNight(_day);
        v.mode = textkit::Mode::NONE;
        const auto g = gridOf(gina::render(v));
        const auto at = starAt(g);
        int n = 0;
        for (int r = at.first + 1; at.first >= 0 && r < v.rows - 5; ++r)
        {
            n += cellAt(g, r, at.second) == ":" ? 1 : 0;
        }
        return n;
    };
    CHECK(beam(23) == 0);
    CHECK(beam(24) >= 3);
    CHECK(beam(31) >= 3);
}

// Under the star a stable stands all December, its manger empty. On the
// 23rd Mary and Joseph come to it, Mary in blue, and on Christmas Eve the
// baby Jesus lies in the manger between them in a gold halo.
static void testOnChristmasEveTheBabyLiesInTheManger()
{
    auto at = [](int _day, double _t = 60.0)
    {
        View v = quiet(); // the screensaver's reindeer walk in front of it
        v.season = gina::Season::Christmas;
        v.animT = _t;
        v.decemberDay = _day;
        return v;
    };
    auto stable = [&](int _day, double _t = 60.0)
    {
        const View v = at(_day, _t);
        const auto g = gridOf(gina::render(v));
        const int star = starAt(gridOf(gina::render(at(_day)))).second; // Santa away
        const int ground = v.rows - 3;                                  // above the key line
        std::string out;
        for (int r = ground - 4; r <= ground; ++r)
        {
            for (int c = star - 5; c <= star + 5; ++c)
            {
                out += cellAt(g, r, c);
            }
            out += '\n';
        }
        return out;
    };
    const std::string roof = "    /^\\    \n  /     \\  \n/_________\\\n";
    for (int day : {1, 12, 22})
    {
        CHECK(stable(day) == roof + "|         |\n|   \\_/   |\n");
    }
    CHECK(stable(23) == roof + "| o     o |\n| A \\_/ A |\n");
    for (int day : {24, 25, 31})
    {
        CHECK(stable(day) == roof + "| o .o. o |\n| A \\_/ A |\n");
    }
    CHECK(stable(0).find("/_________\\") == std::string::npos); // not before December
    // No present Santa drops lies in front of them, toy and all.
    for (double t = 0.0; t < 900.0; t += 3.0)
    {
        const std::string now = stable(24, t);
        CHECK(now == roof + "| o .o. o |\n| A \\_/ A |\n" ||
              now == roof + "| o *o* o |\n| A \\_/ A |\n");
    }
    // On the screensaver the reindeer graze behind it, not in front of them.
    const int col = starAt(gridOf(gina::render(christmasNight(24)))).second; // Santa away
    for (double t = 0.0; t < 600.0; t += 2.0)
    {
        View v = christmasNight(24);
        v.saverT = t;
        const auto g = gridOf(gina::render(v));
        std::string now;
        for (int r = v.rows - 5; r < v.rows; ++r)
        {
            for (int c = col - 5; c <= col + 5; ++c)
            {
                now += cellAt(g, r, c);
            }
            now += '\n';
        }
        CHECK(now == roof + "| o .o. o |\n| A \\_/ A |\n" ||
              now == roof + "| o *o* o |\n| A \\_/ A |\n");
    }
    View eve = at(24);
    eve.mode = textkit::Mode::ANSI256;
    CHECK(contains(gina::render(eve), colour(33) + "A"));
    View before = at(22);
    before.mode = textkit::Mode::ANSI256;
    CHECK(!contains(gina::render(before), colour(33) + "A"));
}

// The cells of _g's _row from _first to _last.
static std::string cellsOn(const std::vector<std::vector<std::string>> &_g, int _row, int _first,
                           int _last)
{
    std::string out;
    for (int c = _first; c <= _last; ++c)
    {
        out += cellAt(_g, _row, c);
    }
    return out;
}

// From the 12th of December to the 23rd, every four minutes, a family comes
// for their Christmas tree: a father with an axe, a mother and two children
// walk in from the right to one of the pines, he chops it down, the
// children cheer, and they carry it off home, leaving a stump.
static void testAFamilyFellsAChristmasTree()
{
    struct Seen
    {
        bool chop = false;    // the axe up: "o7"
        bool cheer = false;   // "\o/"
        bool carried = false; // the tree between them, off the ground
        int stump = -1;       // its column
        bool gone = false;    // the tree gone from over the stump
    };
    auto watch = [](int _day, double _from, double _to)
    {
        Seen s;
        View v = christmasNight(_day);
        for (double t = _from; t < _to; t += 0.25)
        {
            v.saverT = t;
            const auto rows = gina::render(v);
            const auto g = gridOf(rows);
            for (const std::string &r : rows)
            {
                s.chop = s.chop || r.find("o7") != std::string::npos;
                s.cheer = s.cheer || r.find("\\o/") != std::string::npos;
            }
            s.carried = s.carried || rows[static_cast<std::size_t>(v.rows - 2)].find("<<<<<-") !=
                                         std::string::npos;
            for (int c = 0; c < v.cols && s.stump < 0; ++c)
            {
                if (cellAt(g, v.rows - 1, c) == "▄")
                {
                    s.stump = c;
                }
            }
            if (s.stump >= 0 && !s.gone)
            {
                s.gone =
                    cellsOn(g, v.rows - 2, s.stump - 3, s.stump + 3).find('^') == std::string::npos;
            }
        }
        return s;
    };
    for (int day : {12, 18, 23})
    {
        const Seen s = watch(day, 0.0, 240.0);
        CHECK(s.chop);
        CHECK(s.cheer);
        CHECK(s.carried);
        CHECK(s.stump >= 0);
        CHECK(s.gone);
        // Where a pine stood before they came: its boughs, on its trunk,
        // when no reindeer grazes in front of it.
        bool stood = false;
        View v = christmasNight(day);
        for (double t = 0.0; t < 100.0 && !stood; t += 1.0)
        {
            v.saverT = t;
            const auto g = gridOf(gina::render(v));
            stood = cellAt(g, v.rows - 2, s.stump) == "^" && cellAt(g, v.rows - 1, s.stump) == "|";
        }
        CHECK(stood);
        // Home, it stays gone till the four minutes are up: the stump alone.
        bool stump = false;
        for (double t = 200.0; t < 240.0; t += 1.0)
        {
            v.saverT = t;
            const auto g = gridOf(gina::render(v));
            if (cellAt(g, v.rows - 1, s.stump) == "▄")
            {
                stump = true;
                CHECK(cellAt(g, v.rows - 2, s.stump) != "^");
            }
        }
        CHECK(stump);
    }
    // Not before the 12th, nor from Christmas Eve, when the trees are in.
    for (int day : {0, 11, 24})
    {
        const Seen s = watch(day, 0.0, 240.0);
        CHECK(!s.chop && !s.cheer && !s.carried && s.stump < 0);
    }
    // The first minute and a half of every four the forest stands whole.
    const Seen later = watch(12, 240.0, 330.0);
    CHECK(!later.chop && later.stump < 0);
    // On the brewing screen too.
    View brew = quiet();
    brew.season = gina::Season::Christmas;
    brew.decemberDay = 12;
    bool chop = false;
    for (double t = 100.0; t < 140.0 && !chop; t += 0.25)
    {
        brew.animT = t;
        chop = contains(gina::render(brew), "o7");
    }
    CHECK(chop);
}

// From Christmas Eve, every half minute, the star bursts: rings of light go
// out across the sky from it.
static void testFromChristmasEveTheStarBursts()
{
    auto sparks = [](int _day, double _t)
    {
        View v = christmasNight(_day);
        v.saverT = _t;
        int n = 0;
        for (const std::string &row : gina::render(v))
        {
            n += static_cast<int>(std::count(row.begin(), row.end(), '+'));
        }
        return n;
    };
    CHECK(sparks(24, 82.0) >= sparks(24, 60.0) + 30);  // twenty-two seconds into a half minute
    CHECK(sparks(24, 112.0) >= sparks(24, 90.0) + 30); // and the next
    CHECK(sparks(31, 82.0) >= sparks(31, 60.0) + 30);
    CHECK(sparks(23, 82.0) < sparks(23, 60.0) + 15); // not before
}

// The cells of a painted row with their colours (-1: none), for telling the
// snow that lies (bright white) from the snow that falls (grey).
static std::vector<std::pair<std::string, int>> colouredCells(const std::string &_row)
{
    std::vector<std::pair<std::string, int>> out;
    int c = -1;
    for (std::size_t i = 0; i < _row.size();)
    {
        if (_row[i] == '\x1b')
        {
            const auto end = _row.find('m', i);
            const std::string params = _row.substr(i + 2, end - i - 2);
            c = params.rfind("38;5;", 0) == 0 ? std::atoi(params.c_str() + 5) : -1;
            i = end + 1;
            continue;
        }
        const auto ch = static_cast<unsigned char>(_row[i]);
        const std::size_t n = ch < 0x80 ? 1 : ch < 0xE0 ? 2 : ch < 0xF0 ? 3 : 4;
        out.push_back({_row.substr(i, n), c});
        i += n;
    }
    return out;
}

// The snow lying on the sizes: in the body over the forest, bright white
// '.' (a flake), '▄' (a layer) and '█' (a drift), weighed 1, 2 and 3. Each
// cell of it is at (row * 1000 + column) in _at.
static int snowLying(const std::vector<std::string> &_rows, std::vector<int> *_at = nullptr)
{
    int weight = 0;
    for (std::size_t r = 1; r + 7 < _rows.size(); ++r)
    {
        const auto cells = colouredCells(_rows[r]);
        for (std::size_t c = 0; c < cells.size(); ++c)
        {
            const auto &[g, colour] = cells[c];
            const int w = colour != 231         ? 0
                          : g == "."            ? 1
                          : g == "\xE2\x96\x84" ? 2
                          : g == "\xE2\x96\x88" ? 3
                                                : 0;
            weight += w;
            if (w > 0 && _at != nullptr)
            {
                _at->push_back(static_cast<int>(r * 1000 + c));
            }
        }
    }
    return weight;
}

// At Christmas, while the size list stands still, snow settles on top of
// the numbers: a flake here and there, then a layer, then drifts.
static void testSnowSettlesOnTheSizesWhileTheyStandStill()
{
    View v = choosing();
    v.season = gina::Season::Christmas;
    v.animT = 60.0; // Santa is away
    v.mode = textkit::Mode::ANSI256;
    v.sizeIndex = 1;
    std::vector<int> weights;
    for (double still : {0.0, 6.0, 20.0, 45.0, 120.0})
    {
        v.sizeStillS = still;
        weights.push_back(snowLying(gina::render(v)));
    }
    CHECK(weights[0] == 0);
    for (std::size_t i = 1; i < weights.size(); ++i)
    {
        CHECK(weights[i] > weights[i - 1]); // more and more
    }
    CHECK(weights.back() >= 60);
    // On top of the numbers: right over the top of a glyph, all of it.
    std::vector<int> at;
    snowLying(gina::render(v), &at);
    View plain = v;
    plain.season = gina::Season::None;
    plain.animate = false;
    plain.mode = textkit::Mode::NONE;
    const auto bare = gina::render(plain);
    for (int a : at)
    {
        const auto below = cellsOf(bare[static_cast<std::size_t>(a / 1000 + 1)]);
        const auto &g = below[static_cast<std::size_t>(a % 1000)];
        CHECK(g == "\xE2\x96\x88" || g == "\xE2\x96\x80"); // █ or ▀: the top of a glyph
    }
    // On the big one and on its neighbours.
    std::vector<int> rowsOf;
    for (int a : at)
    {
        rowsOf.push_back(a / 1000);
    }
    std::sort(rowsOf.begin(), rowsOf.end());
    rowsOf.erase(std::unique(rowsOf.begin(), rowsOf.end()), rowsOf.end());
    CHECK(rowsOf.size() == 3);
    // Only on the sizes, and only at Christmas.
    View brew = quiet();
    brew.season = gina::Season::Christmas;
    brew.animT = 60.0;
    brew.mode = textkit::Mode::ANSI256;
    brew.sizeStillS = 120.0;
    CHECK(snowLying(gina::render(brew)) == 0);
    v.season = gina::Season::None;
    CHECK(snowLying(gina::render(v)) == 0);
}

// The bright white snow falling on the screen, as row * 1000 + column.
static std::vector<int> snowFalling(const std::vector<std::string> &_rows)
{
    std::vector<int> out;
    for (std::size_t r = 1; r + 1 < _rows.size(); ++r)
    {
        const auto cells = colouredCells(_rows[r]);
        for (std::size_t c = 0; c < cells.size(); ++c)
        {
            if (cells[c].second == 231 && (cells[c].first == "*" || cells[c].first == "."))
            {
                out.push_back(static_cast<int>(r * 1000 + c));
            }
        }
    }
    return out;
}

// An arrow moves the list, and the snow that had settled falls off where the
// number stood, down out of sight.
static void testTheSnowFallsOffWhenTheSizeChanges()
{
    View v = choosing();
    v.season = gina::Season::Christmas;
    v.animT = 60.0;
    v.mode = textkit::Mode::ANSI256;
    v.sizeIndex = 2;
    v.sizeScroll = 1.3; // on its way
    v.sizeStillS = 0.0;
    v.shakenIndex = 1;
    v.shakenStoodS = 120.0;
    double lowest = -1.0;
    for (double ago : {0.1, 0.3, 0.5})
    {
        v.shakenAgoS = ago;
        const auto falling = snowFalling(gina::render(v));
        CHECK(falling.size() >= 10);
        double mean = 0.0;
        for (int f : falling)
        {
            mean += f / 1000;
        }
        mean /= std::max<std::size_t>(1, falling.size());
        CHECK(mean > lowest); // down
        lowest = mean;
    }
    v.shakenAgoS = 3.0;
    CHECK(snowFalling(gina::render(v)).empty()); // gone
    // Nothing falls when nothing had settled.
    v.shakenAgoS = 0.3;
    v.shakenStoodS = 0.5;
    CHECK(snowFalling(gina::render(v)).empty());
    // And none settles while the list moves.
    v.shakenIndex = -1;
    CHECK(snowLying(gina::render(v)) == 0);
    // A round of the catching game hides the sizes: no snow comes off them.
    v.catchGame.on = true;
    v.catchGame.cols = v.cols;
    const auto round = snowFalling(gina::render(v));
    v.shakenIndex = 1;
    v.shakenStoodS = 120.0;
    v.shakenAgoS = 0.3;
    CHECK(snowFalling(gina::render(v)) == round);
}

// The snow lying on a recipe's list, without the points of its labels.
static std::vector<int> lyingOnTheList(const View &_v)
{
    std::vector<int> at;
    snowLying(gina::render(_v), &at);
    View plain = _v;
    plain.season = gina::Season::None;
    plain.animate = false;
    plain.mode = textkit::Mode::NONE;
    const auto bare = gina::render(plain);
    std::vector<int> out;
    for (int a : at)
    {
        if (cellsOf(bare[static_cast<std::size_t>(a / 1000)])[static_cast<std::size_t>(a % 1000)] ==
            " ")
        {
            out.push_back(a);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

// What is in _a and not in _b, both sorted.
static std::vector<int> without(const std::vector<int> &_a, const std::vector<int> &_b)
{
    std::vector<int> out;
    std::set_difference(_a.begin(), _a.end(), _b.begin(), _b.end(), std::back_inserter(out));
    return out;
}

// What is in both _a and _b, both sorted.
static std::vector<int> inBoth(const std::vector<int> &_a, const std::vector<int> &_b)
{
    std::vector<int> out;
    std::set_intersection(_a.begin(), _a.end(), _b.begin(), _b.end(), std::back_inserter(out));
    return out;
}

// Martin: "from 3 to 1 should wipe away any snow that wont fit on the 1.
// Right now, it removes all snow from all numbers, like 83 to 81 removes
// all snow where all snow on 8 should stay and a little snow should stay on
// the 1 with a few cols of snow being wiped". A number changed where it
// stands: the snow over a top that is still a top stays as it lay, the
// snow over what is gone is thrown off, and a top that is new starts bare.
static void testANumberThatChangesKeepsTheSnowThatStillHasATop()
{
    const auto calm = [](const View &_v)
    {
        auto f = snowFalling(gina::render(_v));
        std::sort(f.begin(), f.end());
        return f;
    };
    // PIZZA's water at _pct, long settled.
    const auto water = [](int _pct)
    {
        View v = pizza();
        v.season = gina::Season::Christmas;
        v.animT = 60.0;
        v.mode = textkit::Mode::ANSI256;
        v.pizzaIndex = 2; // WATER
        v.pizzaDough = {3, 265, _pct, kitchen::Rising::Sourdough};
        v.sizeStillS = 300.0;
        return v;
    };
    const auto were = [](const View &_before, double _agoS)
    { return gina::View::NumbersWere{_before.bake, _before.pizzaDough, _agoS}; };
    const auto on83 = lyingOnTheList(water(83));
    const auto on82 = lyingOnTheList(water(82));
    const auto on81 = lyingOnTheList(water(81));
    const auto gone = without(on83, on81); // over the 3's top, beside the 1's
    CHECK(!gone.empty());
    CHECK(gone.size() < on83.size() / 2); // the 8's, and the neighbours', are not in it
    CHECK(without(on81, on83).empty());   // the 1's top is inside the 3's

    // 83 to 81. Just then: what is gone is in the air, from where it lay.
    View v = water(81);
    const auto still = calm(v);
    v.numbersWere = {were(water(83), 0.001)};
    CHECK(without(calm(v), still) == gone);
    // It flies, and is gone. The rest never moved: on the 8, and on the 1.
    v.numbersWere = {were(water(83), 0.3)};
    CHECK(!without(calm(v), still).empty());
    CHECK(without(calm(v), still) != gone);
    v.numbersWere = {were(water(83), 3.0)};
    CHECK(without(calm(v), still).empty());
    CHECK(lyingOnTheList(v) == on81);
    CHECK(snowLying(gina::render(v)) == snowLying(gina::render(water(81))));

    // 81 to 83: nothing is thrown, and the wider top's new cells are bare
    // until the snow has had its time on them.
    View wider = water(83);
    const auto widerStill = calm(wider);
    wider.numbersWere = {were(water(81), 0.001)};
    CHECK(without(calm(wider), widerStill).empty());
    wider.numbersWere = {were(water(81), 1.0)};
    CHECK(lyingOnTheList(wider) == on81);
    wider.numbersWere = {were(water(81), 200.0)};
    CHECK(lyingOnTheList(wider) == on83);

    // 81, 83, 82, a step a second: a cell of the 2's top that came with the
    // 3 has had a second and a half, not five minutes.
    View stepped = water(82);
    stepped.numbersWere = {were(water(83), 0.5), were(water(81), 1.5)};
    CHECK(inBoth(on82, on83) != inBoth(on82, on81));
    CHECK(lyingOnTheList(stepped) == inBoth(on82, on81));

    // SOURDOUGH's numbers too: the flour from 1000 g to 900 g.
    View s = sourdough();
    s.season = gina::Season::Christmas;
    s.animT = 60.0;
    s.mode = textkit::Mode::ANSI256;
    s.doughIndex = 0;
    s.sizeStillS = 300.0;
    s.bake.flourG = 900;
    View sBefore = s;
    sBefore.bake.flourG = 1000;
    const auto sWas = lyingOnTheList(sBefore);
    const auto sNow = lyingOnTheList(s);
    const auto sStill = calm(s);
    s.numbersWere = {were(sBefore, 0.001)};
    CHECK(!without(sWas, sNow).empty());
    CHECK(without(calm(s), sStill) == without(sWas, sNow));
    s.numbersWere = {were(sBefore, 3.0)};
    CHECK(lyingOnTheList(s) == inBoth(sWas, sNow));
}

// Five seconds after a present lands it opens: a toy jumps out of the box and
// sits in it, a squishy cat, a teddy, a rubber duck and the like, in colours
// of its own and a different one each time, so the few lying there all differ.
static void testAToyComesOutOfEveryPresent()
{
    View v = quiet();
    v.season = gina::Season::Christmas;
    const int ground = v.rows - 3;
    double landed = -1.0;
    int box = -1;
    for (double t = 1.0; t < 30.0 && landed < 0.0; t += 0.05)
    {
        v.animT = t;
        const auto p = presentsOn(gina::render(v));
        if (!p.empty() && p.front() / 1000 == ground)
        {
            landed = t;
            box = p.front();
        }
    }
    CHECK(landed > 0.0);
    v.animT = landed + 4.8;
    CHECK(onTheBox(gina::render(v), box).substr(1, 4) == "_\\/_"); // still wrapped
    // Then it sits in the box where the lid was, clear of the trees behind.
    v.animT = landed + 6.0;
    const auto out = gina::render(v);
    const std::string toy = onTheBox(out, box);
    CHECK(toy.find("_\\/_") == std::string::npos);
    CHECK(toy.find_first_of("()[]<>") != std::string::npos); // a face, a beak, a fin
    CHECK(presentsOn(out) == std::vector<int>{box});
    // It got there with a jump out of the box.
    int highest = 0;
    for (double t = landed + 4.8; t < landed + 6.0; t += 0.05)
    {
        v.animT = t;
        const auto rows = gina::render(v);
        for (int up = 1; up <= 6; ++up)
        {
            highest = onTheBox(rows, box, up) == toy ? std::max(highest, up) : highest;
        }
    }
    CHECK(highest >= 3);
    // Where a word is in the way it jumps only as high as there is room: it
    // never vanishes on the way. Here, the dose under the clock.
    View dated = quiet();
    dated.season = gina::Season::Christmas;
    dated.decemberDay = 2;
    double opens = -1.0;
    int under = -1;
    for (double t = 1.0; t < 30.0 && opens < 0.0; t += 0.05)
    {
        dated.animT = t;
        const auto p = presentsOn(gina::render(dated));
        if (!p.empty() && p.front() / 1000 == ground)
        {
            opens = t + 5.0;
            under = p.front();
        }
    }
    CHECK(opens > 0.0);
    dated.animT = opens + 1.5;
    const std::string sitting = onTheBox(gina::render(dated), under);
    int highestHere = 0;
    for (double t = opens; t < opens + 1.0; t += 0.05)
    {
        dated.animT = t;
        const auto rows = gina::render(dated);
        int seen = 0;
        for (int up = 1; up <= 6; ++up)
        {
            seen = onTheBox(rows, under, up) == sitting ? up : seen;
        }
        CHECK(seen > 0);
        highestHere = std::max(highestHere, seen);
    }
    CHECK(highestHere >= 2); // a jump all the same
    // All the while it keeps clear of every word, here and on the sizes.
    for (View screen : {quiet(), choosing()})
    {
        screen.season = gina::Season::Christmas;
        for (double t = landed + 4.5; t < landed + 6.5; t += 0.1)
        {
            screen.animT = t;
            CHECK(christmasKeepsClear(screen));
        }
    }
    // A different toy every time, the ones lying there all different, and
    // in colours of their own.
    v.mode = textkit::Mode::ANSI256;
    std::vector<std::string> kinds;
    std::vector<int> colours;
    for (int k = 3; k < 20; ++k)
    {
        v.animT = k * gina::SANTA_EVERY_S + 30.0;
        const auto painted = gina::render(v);
        v.mode = textkit::Mode::NONE;
        const auto rows = gina::render(v);
        v.mode = textkit::Mode::ANSI256;
        const auto p = presentsOn(rows);
        CHECK(!p.empty() && p.size() <= 2);
        std::vector<std::string> lying;
        for (int at : p)
        {
            const std::string toy = onTheBox(rows, at);
            CHECK(toy.find_first_of("()[]<>") != std::string::npos);
            CHECK(std::find(lying.begin(), lying.end(), toy) == lying.end());
            lying.push_back(toy);
            if (std::find(kinds.begin(), kinds.end(), toy) == kinds.end())
            {
                kinds.push_back(toy);
            }
            const auto cells = colouredCells(painted[static_cast<std::size_t>(at / 1000 - 1)]);
            for (int c = at % 1000; c < at % 1000 + 6; ++c)
            {
                const auto &[glyph, colour] = cells[static_cast<std::size_t>(c)];
                if (glyph != " " &&
                    std::find(colours.begin(), colours.end(), colour) == colours.end())
                {
                    colours.push_back(colour);
                }
            }
        }
    }
    CHECK(kinds.size() >= 8);
    CHECK(colours.size() >= 5);
    // The screensaver's presents have them too.
    v.mode = textkit::Mode::NONE;
    v.saver = true;
    v.saverT = 40.0;
    const auto saver = gina::render(v);
    CHECK(presentsOn(saver).size() == 1);
    CHECK(!presentsOn(saver).empty() &&
          onTheBox(saver, presentsOn(saver).front()).find_first_of("()[]<>") != std::string::npos);
}

// The reindeer of the catching game: its head, "(o o)", as the row and the
// column it starts at; {-1, -1}: none.
static std::pair<int, int> deerAt(const std::vector<std::string> &_rows)
{
    for (std::size_t r = 0; r < _rows.size(); ++r)
    {
        const auto at = _rows[r].find("(o o)");
        if (at != std::string::npos)
        {
            return {static_cast<int>(r), textkit::displayWidth(_rows[r].substr(0, at))};
        }
    }
    return {-1, -1};
}

static int countOf(const std::vector<std::string> &_rows, const std::string &_s)
{
    int n = 0;
    for (const std::string &r : _rows)
    {
        for (auto at = r.find(_s); at != std::string::npos; at = r.find(_s, at + 1))
        {
            ++n;
        }
    }
    return n;
}

// At Christmas an arrow brings a reindeer out onto the snow and Santa over,
// three times, throwing presents; the reindeer catches the ones that come
// down on its back, and the round ends with the score.
static void testCatchThePresentsAtChristmas()
{
    View v = quiet();
    v.season = gina::Season::Christmas;
    v.animT = 1000.0;
    const int ground = v.rows - 3;
    CHECK(deerAt(gina::render(v)).first < 0); // none until an arrow
    gina::CatchGame g;
    g.arrow(false, v.cols, 0.0);
    v.catchGame = g.view(0.0);
    auto rows = gina::render(v);
    auto deer = deerAt(rows);
    CHECK(deer.first == ground - 2);               // standing on the snow
    CHECK(deer.second == v.catchGame.deerCol + 8); // its head to the right
    CHECK(santaAt(rows) < 0);                      // he's on his way
    g.arrow(true, v.cols, 0.1);
    v.catchGame = g.view(0.1);
    CHECK(deerAt(gina::render(v)).second == v.catchGame.deerCol + 1); // turned left
    // The round: chase every present, and look at the screen as it goes.
    const unsigned seed = v.catchGame.seed;
    const auto gifts = gina::roundGifts(v.cols, seed);
    const double end = gina::roundLength(v.cols, seed);
    int santa = 0;
    int mostInTheAir = 0;
    bool plusOne = false;
    for (double t = 0.1; t < end + 1.0; t += 0.1)
    {
        const auto now = g.view(t);
        const auto next = std::find(now.gifts.begin(), now.gifts.end(), gina::Caught::Pending);
        if (next != now.gifts.end())
        {
            const double to = gifts[static_cast<std::size_t>(next - now.gifts.begin())].to;
            for (int i = 0; i < 4 && !gina::onTheBack(g.view(t).deerCol, to); ++i)
            {
                g.arrow(g.view(t).deerCol > to, v.cols, t);
            }
        }
        g.update(t);
        v.catchGame = g.view(t);
        v.animT = 1000.0 + t;
        rows = gina::render(v);
        santa += santaAt(rows) >= 0 ? 1 : 0;
        mostInTheAir = std::max(mostInTheAir, countOf(rows, "[+]"));
        if (v.catchGame.sinceCatch < 0.3)
        {
            const auto d = deerAt(rows);
            for (int r = d.first - 4; r < d.first - 1 && r >= 0; ++r)
            {
                const auto at = rows[static_cast<std::size_t>(r)].find("+1");
                plusOne =
                    plusOne || (at != std::string::npos &&
                                std::abs(static_cast<int>(at) - (v.catchGame.deerCol + 6)) <= 4);
            }
        }
    }
    CHECK(santa > 30);        // over, three times
    CHECK(mostInTheAir >= 2); // presents in the air
    CHECK(plusOne);           // "+1" over it as one lands on its back
    v.catchGame = g.view(end + 1.0);
    rows = gina::render(v);
    const std::string score =
        std::to_string(v.catchGame.caught) + " of " + std::to_string(gifts.size()) + " caught";
    CHECK(contains(rows, score));
    CHECK(contains(rows, "new best"));
    // A round left alone: what isn't caught lies on the snow until it's over.
    gina::CatchGame idle;
    idle.setBest(g.best());
    idle.arrow(false, v.cols, 0.0);
    const double over = gina::roundLength(v.cols, idle.view(0.0).seed) + 1.0;
    idle.update(over);
    v.catchGame = idle.view(over);
    rows = gina::render(v);
    CHECK(countOf({rows[static_cast<std::size_t>(ground)]}, "[+]") >= 3);
    CHECK(contains(rows, "best " + std::to_string(g.best())));
    // His usual crossing waits while a round is on: here, between passes.
    v.animT = gina::SANTA_EVERY_S * 9 + 7.0; // when he would be halfway over
    gina::CatchGame fresh;
    fresh.arrow(false, v.cols, 0.0);
    v.catchGame = fresh.view(0.5);
    CHECK(santaAt(gina::render(v)) < 0);
    v.catchGame = {};
    CHECK(santaAt(gina::render(v)) >= 0);
    // ...and so does the present he drops then: none falls during a round.
    double falling = -1.0;
    for (double t = gina::SANTA_EVERY_S * 9; t < gina::SANTA_EVERY_S * 9 + 20.0 && falling < 0.0;
         t += 0.1)
    {
        v.animT = t;
        const auto p = presentsOn(gina::render(v));
        if (!p.empty() && p.front() / 1000 < ground)
        {
            falling = t;
        }
    }
    CHECK(falling > 0.0);
    v.animT = falling;
    v.catchGame = fresh.view(0.5);
    for (int at : presentsOn(gina::render(v)))
    {
        CHECK(at / 1000 == ground);
    }
    // While a round is on, the screen gives way to it: the body is the game's,
    // the title stays, and the footer says how to play. After, it's back.
    View sizes = choosing();
    sizes.season = gina::Season::Christmas;
    sizes.animT = 3.0;
    const auto before = gina::render(sizes);
    CHECK(contains(std::vector<std::string>(before.begin() + 1, before.end() - 1),
                   "\u2588\u2588\u2588")); // the sizes, in big digits
    gina::CatchGame round;
    round.arrow(true, sizes.cols, 0.0);
    sizes.catchGame = round.view(3.0);
    rows = gina::render(sizes);
    CHECK(!contains(std::vector<std::string>(rows.begin() + 1, rows.end() - 1),
                    "\u2588\u2588\u2588"));
    CHECK(rows.front() == before.front());
    CHECK(contains({rows.back()}, "Left Right") && contains({rows.back()}, "Esc"));
    CHECK(deerAt(rows).first > 0);
    sizes.catchGame = {};
    CHECK(gina::render(sizes) == before);
    // How anyone finds out: the size screen says so at Christmas, over the
    // footer, and the help does.
    CHECK(contains({before[before.size() - 2]}, "Left Right catch the presents"));
    View plain = choosing();
    CHECK(!contains(gina::render(plain), "Left Right"));
    View help = quiet();
    help.overlay = Overlay::Help;
    CHECK(contains(gina::render(help), "catch the presents"));
}

// The mouths of the wormholes Santa goes through: the columns with a swirl in
// them, magenta or bright cyan, on the rows over the trees.
static std::vector<int> mouthsOn(const std::vector<std::string> &_painted, int _sky)
{
    std::vector<int> out;
    for (int r = 0; r < _sky && r < static_cast<int>(_painted.size()); ++r)
    {
        const auto cells = colouredCells(_painted[static_cast<std::size_t>(r)]);
        for (std::size_t c = 0; c < cells.size(); ++c)
        {
            const auto &[glyph, colour] = cells[c];
            if ((colour == 201 || colour == 51) &&
                std::string("@O0o").find(glyph) != std::string::npos &&
                std::find(out.begin(), out.end(), static_cast<int>(c)) == out.end())
            {
                out.push_back(static_cast<int>(c));
            }
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

// Where words are in his way, Santa goes through a wormhole: in at a mouth
// on one side of them and out of the one on the other, a reindeer at a time,
// so the team is on both sides at once while it goes through, and never on
// a word.
static void testSantaGoesThroughWormholesPastWords()
{
    View v = choosing();
    v.season = gina::Season::Christmas;
    v.mode = textkit::Mode::ANSI256;
    const int sky = v.rows - 7;
    int through = 0;
    bool bothSides = false;
    for (int k = 1; k < 30; ++k)
    {
        bool holes = false;
        for (double p = 0.5; p < 14.0; p += 0.5)
        {
            v.animT = k * gina::SANTA_EVERY_S + p;
            const auto painted = gina::render(v);
            const auto mouths = mouthsOn(painted, sky);
            View plain = v;
            plain.mode = textkit::Mode::NONE;
            CHECK(christmasKeepsClear(plain));
            if (mouths.size() < 2)
            {
                continue;
            }
            holes = true;
            // The team on both sides of the words: the reindeer's brown
            // on the far side of the last mouth and on the near side of the
            // first, on the same rows.
            for (std::size_t r = 0; r < static_cast<std::size_t>(sky); ++r)
            {
                const auto cells = colouredCells(painted[r]);
                bool before = false;
                bool after = false;
                for (std::size_t c = 0; c < cells.size(); ++c)
                {
                    if (cells[c].second == 101 && cells[c].first != " ")
                    {
                        before = before || static_cast<int>(c) < mouths.front();
                        after = after || static_cast<int>(c) > mouths.back();
                    }
                }
                bothSides = bothSides || (before && after);
            }
        }
        through += holes ? 1 : 0;
    }
    CHECK(through >= 3); // the size screen's numbers are often in his way
    CHECK(bothSides);
    // No wormholes where nothing is in the way: the screensaver's open sky.
    View saver = quiet();
    saver.saver = true;
    saver.season = gina::Season::Christmas;
    saver.mode = textkit::Mode::ANSI256;
    for (int k = 0; k < 12; ++k)
    {
        saver.saverT = k * gina::SANTA_EVERY_S + 7.0;
        CHECK(mouthsOn(gina::render(saver), saver.rows - 7).empty());
    }
}

// Each reindeer's legs in a row of the team, left to right: the hind pair,
// three columns, the fore pair ("//   \\").
static std::vector<std::string> legsOn(const std::string &_row)
{
    auto leg = [](char _c) { return _c == '/' || _c == '\\' || _c == '|'; };
    std::vector<std::string> out;
    for (std::size_t i = 0; i + 7 <= _row.size(); ++i)
    {
        const std::string s = _row.substr(i, 7);
        if (leg(s[0]) && leg(s[1]) && s.compare(2, 3, "   ") == 0 && leg(s[5]) && leg(s[6]))
        {
            out.push_back(s);
            i += 6;
        }
    }
    return out;
}

// Santa's reindeer gallop across the sky: their legs reach forward, swing
// under and push back as they go, and not all in step: a wave runs down the
// team from Rudolph back.
static void testTheReindeerGallopAcrossTheSky()
{
    View v = quiet();
    v.season = gina::Season::Christmas;
    std::set<std::string> strides; // the poses of the one nearest the sleigh
    int frames = 0;
    int inStep = 0;
    for (double t = 6.0; t < 7.0; t += 0.05)
    {
        v.animT = t;
        const auto rows = gina::render(v);
        const int santa = rowOf(rows, "(\")");
        CHECK(santa > 0);
        const auto legs = legsOn(rows[static_cast<std::size_t>(santa + 2)]);
        CHECK(legs.size() == 4); // under every one of them, the sleigh's row but one below
        if (legs.size() != 4)
        {
            continue;
        }
        ++frames;
        strides.insert(legs.front());
        inStep += std::set<std::string>(legs.begin(), legs.end()).size() == 1 ? 1 : 0;
    }
    CHECK(frames > 0);
    CHECK(strides.size() >= 4); // the legs move
    CHECK(inStep == 0);         // never all at once
    // Over the screensaver too.
    v.saver = true;
    v.saverT = 6.0;
    auto rows = gina::render(v);
    const auto before = legsOn(rows[static_cast<std::size_t>(rowOf(rows, "(\")") + 2)]);
    v.saverT = 6.2;
    rows = gina::render(v);
    CHECK(legsOn(rows[static_cast<std::size_t>(rowOf(rows, "(\")") + 2)]) != before);
}

// Rudolph's nose glows: a red light comes and goes just in front of it.
static void testRudolphsNoseGlows()
{
    View v = quiet();
    v.season = gina::Season::Christmas;
    int lit = 0;
    int dark = 0;
    for (double t = 6.0; t < 8.0; t += 0.05)
    {
        v.animT = t;
        v.mode = textkit::Mode::NONE;
        const int r = rowOf(gina::render(v), "/'@");
        CHECK(r >= 0);
        if (r < 0)
        {
            continue;
        }
        v.mode = textkit::Mode::ANSI256;
        const auto cells = colouredCells(gina::render(v)[static_cast<std::size_t>(r)]);
        for (std::size_t c = 0; c + 1 < cells.size(); ++c)
        {
            if (cells[c].first == "@" && cells[c].second == 196)
            {
                lit += cells[c + 1].first != " " && cells[c + 1].second == 196 ? 1 : 0;
                dark += cells[c + 1].first == " " ? 1 : 0;
                break;
            }
        }
    }
    CHECK(lit > 0);
    CHECK(dark > 0);
}

// Stardust trails the sleigh: gold sparks where it has just been, fading to
// white as they fall away behind it, never out in front; gone when he is.
static void testStardustTrailsTheSleigh()
{
    View v = quiet();
    v.saver = true; // an open sky
    v.season = gina::Season::Christmas;
    // The gold sparks, as row * 1000 + column, on rows _from to _to: not the
    // middle of the Christmas star.
    auto gold = [&](int _from, int _to)
    {
        const auto star = starAt(gridOf(gina::render(v)));
        v.mode = textkit::Mode::ANSI256;
        const auto painted = gina::render(v);
        v.mode = textkit::Mode::NONE;
        std::vector<int> out;
        for (int r = std::max(1, _from); r <= _to && r < static_cast<int>(painted.size()); ++r)
        {
            const auto cells = colouredCells(painted[static_cast<std::size_t>(r)]);
            for (std::size_t c = 0; c < cells.size(); ++c)
            {
                if (cells[c].first == "*" && cells[c].second == 226 &&
                    std::pair{r, static_cast<int>(c)} != star)
                {
                    out.push_back(r * 1000 + static_cast<int>(c));
                }
            }
        }
        return out;
    };
    for (int k = 0; k < 8; ++k)
    {
        v.saverT = k * gina::SANTA_EVERY_S + 7.0; // halfway across
        const auto rows = gina::render(v);
        const int row = rowOf(rows, "(\")");
        const int santa = santaAt(rows);
        v.saverT += 0.5;
        const bool right = santaAt(gina::render(v)) > santa;
        v.saverT -= 0.5;
        const auto dust = gold(row - 1, row + 3); // its rows, and the one under it
        CHECK(!dust.empty());
        for (int d : dust)
        {
            CHECK(right ? d % 1000 < santa : d % 1000 > santa); // behind him
        }
    }
    v.saverT = 30.0; // he's away
    CHECK(gold(1, v.rows - 8).empty());
}

// Presents don't pile up under the trees: each lies there PRESENT_LIES_S
// after it lands, toy and all, then goes in a sparkle, so there are never
// more than two.
static void testPresentsDontPileUp()
{
    View v = quiet();
    v.season = gina::Season::Christmas;
    const int ground = v.rows - 3;
    int most = 0;
    for (double t = 0.0; t < 12 * gina::SANTA_EVERY_S; t += 1.0)
    {
        v.animT = t;
        const auto p = presentsOn(gina::render(v));
        most = std::max(most, static_cast<int>(std::count_if(p.begin(), p.end(), [&](int _p)
                                                             { return _p / 1000 == ground; })));
    }
    CHECK(most == 2);
    // The first one, from landing to gone.
    double landed = -1.0;
    int box = -1;
    for (double t = 1.0; t < 30.0 && landed < 0.0; t += 0.05)
    {
        v.animT = t;
        const auto p = presentsOn(gina::render(v));
        if (!p.empty() && p.front() / 1000 == ground)
        {
            landed = t;
            box = p.front();
        }
    }
    CHECK(landed > 0.0);
    auto at = [&](double _t)
    {
        v.animT = _t;
        return gina::render(v);
    };
    auto here = [&](const std::vector<std::string> &_rows)
    {
        std::string cells;
        for (int up = 0; up <= 2; ++up)
        {
            cells += onTheBox(_rows, box, up);
        }
        return cells;
    };
    auto lies = [&](const std::vector<std::string> &_rows)
    {
        const auto p = presentsOn(_rows);
        return std::find(p.begin(), p.end(), box) != p.end();
    };
    CHECK(lies(at(landed + gina::PRESENT_LIES_S - 1.0)));
    const auto going = at(landed + gina::PRESENT_LIES_S + 0.2);
    CHECK(!lies(going));
    CHECK(here(going).find('*') != std::string::npos); // a sparkle where it was
    const auto gone = at(landed + gina::PRESENT_LIES_S + 2.0);
    CHECK(!lies(gone));
    CHECK(here(gone).find("[") == std::string::npos && here(gone).find("(") == std::string::npos);
}

// The scale's weight sits in the top bar on every screen but the brew
// screen, where the weight is the screen: put something on the scale and
// see it, without going to brew; t zeroes it.
static void testTheTopBarShowsTheWeightOffTheBrewScreen()
{
    auto top = [](const View &_v) { return gina::render(_v)[0]; };
    auto shows = [&](const View &_v, const std::string &_g)
    { return top(_v).find(_g + " g") != std::string::npos; };
    View v = choosing();
    v.net = 212.4;
    CHECK(shows(v, "212.4"));
    // In a place of its own, ending where it always ends: nothing moves.
    const std::size_t end = top(v).find("212.4 g") + 7;
    v.net = 3.0;
    CHECK(top(v).find("3.0 g") + 5 == end);
    v.net = -0.1; // the noise around zero is zero
    CHECK(shows(v, "0.0"));
    v.net = 212.4;
    v.choosingSize = false;
    v.choosingMode = true; // Barista or Wife
    CHECK(shows(v, "212.4"));
    v.choosingMode = false;
    v.card = "Rinse the filter";
    v.cardNumber = 1;
    v.cardCount = 3;
    CHECK(shows(v, "212.4"));
    v.card.clear();
    for (Overlay o : {Overlay::Help, Overlay::Settings, Overlay::Profiles, Overlay::Devices,
                      Overlay::Telemetry})
    {
        v.overlay = o;
        CHECK(shows(v, "212.4"));
    }
    v.overlay = Overlay::Calibrate; // the reading is that screen too
    CHECK(!shows(v, "212.4"));
    v.overlay = Overlay::None;
    CHECK(!shows(v, "212.4")); // the brew screen
    View w = brewing();
    CHECK(!shows(w, "135.4"));
    // A round of the catching game hides the brew screen: the weight shows.
    w = choosing();
    w.net = 212.4;
    w.season = gina::Season::Christmas;
    w.catchGame.on = true;
    CHECK(shows(w, "212.4"));
    // Nothing to show before a reading, or without the scale.
    w = choosing();
    w.hasReading = false;
    CHECK(!shows(w, "0.0"));
    w = choosing();
    w.connected = false;
    w.link = "scanning for a Gina";
    CHECK(!shows(w, "0.0"));
    CHECK(top(w).find("scanning for a Gina") != std::string::npos);
}

// The rockets on a screen: the cells it has that the same screen without
// them doesn't (all the rockets take away is snow and stars behind them).
static int rocketCells(View _v)
{
    _v.mode = textkit::Mode::ANSI256;
    View none = _v; // the rockets and an arrow's show off, the rest as it is
    none.rocketsPerS = 0.0;
    none.pickedAgoS = 1e9; // no arrow lately
    const auto with = gina::render(_v);
    const auto without = gina::render(none);
    int n = 0;
    for (std::size_t r = 0; r < with.size() && r < without.size(); ++r)
    {
        const auto a = colouredCells(with[r]);
        const auto b = colouredCells(without[r]);
        for (std::size_t c = 0; c < a.size() && c < b.size(); ++c)
        {
            n += a[c] != b[c] && a[c].first != " " ? 1 : 0;
        }
    }
    return n;
}

// Rockets over _v for a while: the cells of them, all told.
static int rocketsOver(View _v, double _from = 10.0)
{
    int n = 0;
    for (double t = _from; t < _from + 10.0; t += 0.5)
    {
        _v.animT = t;
        _v.saverT = t;
        n += rocketCells(_v);
    }
    return n;
}

// New Year is Christmas with fireworks: the same scene, every screen of it,
// and rockets going up over it as many as the time says; none without.
static void testRocketsOverChristmasAtNewYear()
{
    View battery = quiet();
    battery.batteryScreen = true;
    View done = quiet();
    done.phase = Phase::Done;
    for (View v : {quiet(), choosing(), battery, done})
    {
        v.season = gina::Season::Christmas;
        CHECK(rocketsOver(v) == 0);
        v.rocketsPerS = gina::NY_EVENING_PER_S;
        const int some = rocketsOver(v);
        CHECK(some > 20);
        v.rocketsPerS = 4.0;
        CHECK(rocketsOver(v) > 2 * some);
        // Christmas is still all there.
        View xmas = v;
        xmas.rocketsPerS = 0.0;
        View plain = xmas;
        plain.season = gina::Season::None;
        CHECK(flakes(gina::render(xmas), 1, 10) > flakes(gina::render(plain), 1, 10));
        // Only over Christmas.
        View none = v;
        none.season = gina::Season::None;
        CHECK(rocketsOver(none) == 0);
    }
}

// The screensaver, Christmas's scene, gets them too.
static void testRocketsOverTheScreensaverAtNewYear()
{
    View v = brewing();
    v.phase = Phase::Done;
    v.saver = true;
    v.saverClock = "23:59";
    v.season = gina::Season::Christmas;
    CHECK(rocketsOver(v) == 0);
    v.rocketsPerS = gina::NY_EVENING_PER_S;
    CHECK(rocketsOver(v) > 20);
    const auto shown = gina::render(v);
    CHECK(contains(shown, "(o o)")); // the reindeer, still
}

// At New Year an arrow that moves the sizes, or who's brewing, sets off a
// show over them; not at Christmas, and over by NY_PICK_SHOW_S.
static void testAMoveSetsOffRocketsAtNewYear()
{
    View mode = choosing();
    mode.choosingSize = false;
    mode.choosingMode = true;
    for (View v : {choosing(), mode})
    {
        v.season = gina::Season::Christmas;
        v.picks = 1;
        int shown = 0;
        int xmas = 0;
        int after = 0;
        for (double t = 0.0; t < gina::NY_PICK_SHOW_S; t += 0.1)
        {
            v.pickedAgoS = t;
            v.newYear = true;
            shown += rocketCells(v);
            v.newYear = false;
            xmas += rocketCells(v);
        }
        v.newYear = true;
        v.pickedAgoS = gina::NY_PICK_SHOW_S + 0.1;
        after = rocketCells(v);
        CHECK(shown > 100);
        CHECK(xmas == 0);
        CHECK(after == 0);
    }
}

// The cells of HAPPY NEW YEAR on a screen: those that the same screen
// without it doesn't have.
static int wordCells(View _v)
{
    _v.mode = textkit::Mode::ANSI256;
    View none = _v;
    none.wordsT = -1.0;
    const auto with = gina::render(_v);
    const auto without = gina::render(none);
    int n = 0;
    for (std::size_t r = 0; r < with.size(); ++r)
    {
        const auto a = colouredCells(with[r]);
        const auto b = colouredCells(without[r]);
        for (std::size_t c = 0; c < a.size() && c < b.size(); ++c)
        {
            n += a[c] != b[c] && a[c].first == "*" ? 1 : 0;
        }
    }
    return n;
}

// HAPPY NEW YEAR over the screensaver, whole, Santa and the star or not; over
// a list where there is room, never on a word of it; never over a brew.
static void testFireworksSpellHappyNewYear()
{
    View saver = quiet();
    saver.phase = Phase::Done;
    saver.saver = true;
    saver.season = gina::Season::Christmas;
    saver.decemberDay = 31;
    saver.newYear = true;
    saver.rocketsPerS = 4.0;
    saver.wordsT = 9.0;
    const gina::WordsLayout &big = gina::wordsLayouts().front();
    const auto show = gina::wordsShow(9.0, big, 3, (saver.cols - big.cols()) / 2, saver.cols, 30);
    CHECK(show.letters.size() > 300);
    for (double t = 60.0; t < 110.0; t += 5.0) // a round of the sleigh
    {
        saver.saverT = t;
        saver.cols = 100;
        saver.rows = 30;
        const auto g = gridOf(gina::render(saver));
        int there = 0;
        for (const gina::Spark &sp : show.letters)
        {
            there += cellAt(g, sp.row, sp.col) == "*" ? 1 : 0;
        }
        CHECK(there == static_cast<int>(show.letters.size()));
        checkSize(saver);
    }
    View list = choosing();
    list.phase = Phase::Done;
    list.season = gina::Season::Christmas;
    list.newYear = true;
    list.cols = 100;
    list.rows = 30;
    for (double t = 0.0; t < gina::NY_WORDS_S; t += 0.5)
    {
        list.wordsT = t;
        list.animT = 30.0 + t;
        CHECK(christmasKeepsClear(list));
    }
    list.wordsT = 9.0;
    CHECK(wordCells(list) > 100);
    View brew = quiet(); // mid-pour
    brew.season = gina::Season::Christmas;
    brew.wordsT = 9.0;
    CHECK(wordCells(brew) == 0);
    View small = saver;
    small.cols = 40;
    small.rows = 12;
    CHECK(wordCells(small) == 0);
}

// The rockets and the show keep to the open space, like the rest of
// Christmas: never on a word.
static void testRocketsNeverCoverAWord()
{
    View battery = quiet();
    battery.batteryScreen = true;
    View mode = choosing();
    mode.choosingSize = false;
    mode.choosingMode = true;
    int checked = 0;
    for (View screen : {quiet(), choosing(), battery, brewing(), mode})
    {
        screen.rocketsPerS = 4.0;
        screen.newYear = true;
        screen.picks = 3;
        for (auto [c, r] : {std::pair{100, 30}, std::pair{80, 24}, std::pair{47, 16}})
        {
            for (double t = 30.0; t < 34.0; t += 0.3)
            {
                View v = screen;
                v.cols = c;
                v.rows = r;
                v.animT = t;
                v.pickedAgoS = t - 30.0;
                CHECK(christmasKeepsClear(v));
                ++checked;
            }
        }
    }
    CHECK(checked > 150);
}

static void testTheActivityListComesFirst()
{
    View v = activities();
    const auto rows = gina::render(v);
    CHECK(contains(rows, "WHAT'S ON?"));
    CHECK(contains(rows, "the brew"));
    CHECK(contains(rows, "timers and a stopwatch"));
    CHECK(rows.back().find("choose") != std::string::npos);
    CHECK(rows.back().find("Esc sleep") != std::string::npos);
}

// The middle row of the mark a muted timer has beside its title: a speaker
// with a cross, in the big font.
static std::string speakerRow(int _scale)
{
    const std::string mark = std::string(gina::HUGE_SPEAKER) + gina::HUGE_CROSS;
    return gina::hugeNumber(mark, _scale)[static_cast<std::size_t>(gina::hugeRows(_scale) / 2 - 1)];
}

// Martin: "instead of a text below when we mute, lets come up with a
// graphical way to change the title of the timer we're muting". The chosen
// one has a speaker with a cross beside its big title, which stays where it
// was; the others, in plain text, the cross alone. No word under either.
// The done screen keeps its word: there the silence would look like a fault.
static void testAMutedTimerHasASpeakerCrossedOut()
{
    const std::string cross = " \xC3\x97";
    View v = timerList();
    v.timers = {{"BULK", 10800, 9660.0}, {"PIZZA", 1200, 9900.0}};
    v.recents = {{"OVEN", 40}, {"FOLD", 45}};
    const std::string bulk = kitchen::formatLeft(9660.0 - v.wallNow);
    const std::string pizza = kitchen::formatLeft(9900.0 - v.wallNow);
    // BULK, PIZZA, NEW TIMER, STOPWATCH, OVEN, FOLD: nothing muted, no mark.
    for (int at = 0; at < 6; ++at)
    {
        v.timerIndex = at;
        const auto rows = gina::render(v);
        CHECK(!contains(rows, speakerRow(1)));
        CHECK(!contains(rows, cross));
        CHECK(!contains(rows, "muted"));
    }
    v.timerIndex = 1; // PIZZA, chosen
    const auto plain = gina::render(v);
    v.timers[1].muted = true;
    v.recents[1].muted = true;
    const auto rows = gina::render(v);
    CHECK(containsBig(rows, std::string(gina::HUGE_SPEAKER) + gina::HUGE_CROSS, 1));
    CHECK(contains(rows, "PIZZA \xC2\xB7 20 min"));
    CHECK(!contains(rows, "muted"));
    // The title is where it was: the mark hangs to its right.
    int marked = 0;
    for (std::size_t y = 0; y < rows.size(); ++y)
    {
        const std::size_t at = rows[y].find(speakerRow(1));
        if (at != std::string::npos)
        {
            ++marked;
            CHECK(rows[y].compare(0, at, plain[y], 0, at) == 0);
            CHECK(rows[y].find_first_not_of(' ') < at); // the title is on this row
        }
    }
    CHECK(marked == 1);
    checkSize(v);
    // Not chosen: its time in plain text, and the cross after it.
    v.timerIndex = 0; // BULK
    const auto beside = gina::render(v);
    CHECK(contains(beside, pizza + cross));
    CHECK(!contains(beside, bulk + cross));
    CHECK(!contains(beside, speakerRow(1)));
    CHECK(!contains(beside, "muted"));
    checkSize(v);
    // A recent one, chosen: grey, and marked the same.
    v.timerIndex = 5; // FOLD
    const auto recent = gina::render(v);
    CHECK(contains(recent, speakerRow(1)));
    CHECK(contains(recent, "FOLD \xC2\xB7 45 min"));
    CHECK(!contains(recent, "muted"));
    v.timerIndex = 4; // OVEN: FOLD is under it
    CHECK(contains(gina::render(v), kitchen::formatLeft(45 * 60.0) + cross));
    CHECK(!contains(gina::render(v), kitchen::formatLeft(40 * 60.0) + cross));
    // In colour the cross is red, big and small.
    v.mode = textkit::Mode::ANSI256;
    CHECK(contains(gina::render(v), colour(196) + cross));
    v.timerIndex = 5;
    bool red = false;
    for (const std::string &g : gina::hugeNumber(gina::HUGE_CROSS, 1))
    {
        red = red || contains(gina::render(v), colour(196) + g);
    }
    CHECK(red);
    v.mode = textkit::Mode::NONE;
    // Where there is no room beside the title, the word is back under it.
    v.timerIndex = 2; // NEW TIMER
    v.newMuted = true;
    CHECK(contains(gina::render(v), speakerRow(1)));
    CHECK(contains(gina::render(v), "25 min"));
    CHECK(!contains(gina::render(v), "muted"));
    v.cols = 72;
    v.rows = 24;
    const auto narrow = gina::render(v);
    CHECK(containsBig(narrow, "NEW TIMER", 1));
    CHECK(!contains(narrow, speakerRow(1)));
    CHECK(contains(narrow, "25 min \xC2\xB7 muted"));
    checkSize(v);
    // When it ends, the word: why the speakers are silent.
    View d = doneScreen();
    CHECK(!contains(gina::render(d), "muted"));
    d.done.muted = true;
    CHECK(contains(gina::render(d), "30 min, started 14:05 \xC2\xB7 muted"));
    checkSize(d);
}

// Martin: "press m when you start a new timer, which would indicate
// visaully that you're creating a muted/unmuted timer", and "press m to
// mute/unmute ongoing timers". NEW TIMER says which it will be, and the
// footer says what m does on the entry chosen: on NEW TIMER, a running
// timer and a recent one, not on the stopwatch.
static void testMMutesOnTheTimerList()
{
    View v = timerList();
    v.timers = {{"BULK", 10800, 9660.0}};
    v.recents = {{"OVEN", 40}};
    // BULK, NEW TIMER, STOPWATCH, OVEN.
    v.timerIndex = 1;
    auto rows = gina::render(v);
    CHECK(!contains(rows, "muted"));
    CHECK(!contains(rows, speakerRow(1)));
    CHECK(rows.back().find(" mute ") != std::string::npos);
    CHECK(rows.back().find("unmute") == std::string::npos);
    v.newMuted = true;
    rows = gina::render(v);
    CHECK(contains(rows, speakerRow(1))); // the mark beside NEW TIMER
    CHECK(rows.back().find("unmute") != std::string::npos);
    checkSize(v);
    // A running one, as it is.
    v.timerIndex = 0;
    CHECK(gina::render(v).back().find(" mute ") != std::string::npos);
    v.timers[0].muted = true;
    CHECK(gina::render(v).back().find("unmute") != std::string::npos);
    checkSize(v);
    // A recent one.
    v.timerIndex = 3;
    CHECK(gina::render(v).back().find(" mute ") != std::string::npos);
    v.recents[0].muted = true;
    CHECK(gina::render(v).back().find("unmute") != std::string::npos);
    checkSize(v);
    // Not the stopwatch, to start or running.
    v.timerIndex = 2;
    CHECK(gina::render(v).back().find("mute") == std::string::npos);
    v.stopwatch = kitchen::Stopwatch{"DOUGH", 100.0};
    v.timerIndex = 0;
    CHECK(gina::render(v).back().find("mute") == std::string::npos);
    // On a narrower screen the footer still fits.
    v.stopwatch.reset();
    v.timerIndex = 0;
    v.cols = 80;
    v.rows = 24;
    checkSize(v);
}

// A push that didn't get through is said in the headline of what ended: for a
// muted timer the phone was the only alarm.
static void testAPhoneNotToldIsSaid()
{
    View d = doneScreen();
    CHECK(!contains(gina::render(d), "PHONE"));
    d.done.phone = kitchen::PhoneTold::Trying;
    CHECK(contains(gina::render(d), "TIME'S UP \xC2\xB7 THE PHONE ISN'T TOLD YET"));
    checkSize(d);
    d.done.phone = kitchen::PhoneTold::Failed;
    CHECK(contains(gina::render(d), "TIME'S UP \xC2\xB7 THE PHONE WASN'T TOLD"));
    d.done.late = true;
    CHECK(contains(gina::render(d), "CONSOLE WAS OFF \xC2\xB7 THE PHONE WASN'T TOLD"));
    checkSize(d);
    d.cols = 40;
    checkSize(d);
}

// Martin: the steps leave the timer mode for a baking mode of their own.
// What's left: a time of your own, the stopwatch and the recent ones.
static void testTheTimerListHasNoSteps()
{
    View v = timerList();
    v.recents = {{"FOLD", 45}};
    v.timerIndex = 2; // FOLD, under NEW TIMER and STOPWATCH
    const auto rows = gina::render(v);
    CHECK(contains(rows, "TIMERS"));
    CHECK(contains(rows, "NEW TIMER"));
    CHECK(contains(rows, "STOPWATCH"));
    CHECK(contains(rows, "FOLD \xC2\xB7 45 min"));
    for (const char *step : {"AUTOLYSE", "BULK", "BENCH REST", "PROOF", "COLD RETARD", "LEVAIN"})
    {
        CHECK(!contains(rows, step));
    }
    CHECK(rows.back().find("start") != std::string::npos);
    CHECK(rows.back().find("Left Right") == std::string::npos); // a recent's time stays
    CHECK(rows.back().find("Esc back") != std::string::npos);
}

// Martin: "an option where you can input your own timer". Under the running
// ones, a time of your own: the arrows set it, Space names it and starts it.
static void testANewTimerOfYourOwnIsOnTheList()
{
    View v = timerList();
    v.timers = {{"BULK", 10800, 9660.0}};
    v.recents = {{"OVEN", 40}};
    v.wallNow = 0.0;
    v.newMinutes = 25;
    v.timerIndex = 1; // under BULK
    v.timerScroll = 1;
    auto rows = gina::render(v);
    CHECK(contains(rows, "25 min"));
    CHECK(rows.back().find("Left Right") != std::string::npos);
    CHECK(rows.back().find("name") != std::string::npos);
    CHECK(rows.back().find("Backspace") == std::string::npos); // nothing to remove
    v.timerIndex = 3; // OVEN, under STOPWATCH: a recent, removable
    CHECK(gina::render(v).back().find("Backspace remove") != std::string::npos);
}

// Martin: "a timer that progresses, so i can time the entire dough
// process", seen on every screen, the coffee brew's too.
static void testAStopwatchCountsUpEverywhere()
{
    View v = timerList();
    v.timers = {{"FOLD", 2700, 8795.0}};
    v.wallNow = 8045.0;
    v.timerIndex = 2; // FOLD, NEW TIMER, then STOPWATCH to start one
    v.timerScroll = 2;
    auto rows = gina::render(v);
    CHECK(contains(rows, "counts up"));
    CHECK(rows.back().find("name and start") != std::string::npos);
    v.stopwatch = kitchen::Stopwatch{"DOUGH", 0.0};
    v.stopwatchSince = "09:12";
    v.timerIndex = 0; // running: the very top
    v.timerScroll = 0;
    rows = gina::render(v);
    CHECK(rows[0].find("DOUGH +2:14:05") != std::string::npos);
    CHECK(contains(rows, "DOUGH \xC2\xB7 since 09:12"));
    CHECK(rows.back().find("stop") != std::string::npos);
    CHECK(!contains(rows, "counts up")); // one at a time
    View c = brewing();
    c.stopwatch = v.stopwatch;
    c.wallNow = 8045.0;
    CHECK(gina::render(c)[0].find("DOUGH +2:14:05") != std::string::npos);
}

static void testARunningTimerCountsDownOnTheList()
{
    View v = timerList();
    v.timers = {{"FOLD", 1800, 750.0}};
    v.wallNow = 0.0;
    const auto rows = gina::render(v); // index 0: the running one
    CHECK(contains(rows, "FOLD \xC2\xB7 30 min"));
    CHECK(rows.back().find("remove") != std::string::npos); // Martin: stop is delete
    CHECK(rows.back().find("Backspace") != std::string::npos);
    CHECK(rows.back().find("time") == std::string::npos); // its time is set
}

static void testARecentTimerStartsAgain()
{
    View v = timerList();
    v.recents = {{"OVEN", 40}};
    const auto rows = gina::render(v);
    CHECK(contains(rows, "OVEN \xC2\xB7 40 min"));
    CHECK(rows.back().find("start") != std::string::npos);
}

static void testTheTimerModeHasNoScale()
{
    View v = timerList();
    v.connected = true;
    v.battery = 80;
    const auto rows = gina::render(v);
    CHECK(rows[0].find("TIMER") != std::string::npos);
    CHECK(rows[0].find("GINA") == std::string::npos);
    CHECK(rows[0].find("free brew") == std::string::npos);
}

static void testTheTopBarCountsDown()
{
    View v = choosing();
    v.timers = {{"FOLD", 1800, 750.0}, {"BULK", 10800, 9660.0}};
    v.wallNow = 0.0;
    CHECK(gina::render(v)[0].find("FOLD 12:30 \xC2\xB7 BULK 2:41:00") != std::string::npos);
    v.cols = 60;
    const std::string narrow = gina::render(v)[0];
    CHECK(narrow.find("FOLD 12:30") != std::string::npos);
    CHECK(narrow.find("BULK") == std::string::npos);
}

// The final review: "let go of the scale to save its battery" left no room
// for the countdowns at 100 columns, just after a timer woke the saver.
static void testTheCountdownsComeBeforeTheLinkStatus()
{
    View v = choosing();
    v.connected = false;
    v.hasReading = false;
    v.scaleName = "GINA1379";
    v.battery = 80;
    v.brews = 123;
    v.streak = 4;
    v.timers = {{"FOLD", 1800, 750.0}, {"BULK", 10800, 9660.0}};
    v.wallNow = 0.0;
    v.cols = 100;
    for (const char *link : {"let go of the scale to save its battery", "looking for scales"})
    {
        v.link = link;
        CHECK(gina::render(v)[0].find("FOLD 12:30") != std::string::npos);
    }
    v.cols = 80;
    CHECK(gina::render(v)[0].find("FOLD 12:30") != std::string::npos);
}

static void testHelpHasTheTimerCommands()
{
    View v = brewing();
    v.overlay = Overlay::Help;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "/timer"));
    CHECK(contains(rows, "/ntfy"));
    CHECK(contains(rows, "/sonos test"));
    CHECK(contains(rows, "[da|en] <title>[: message]"));
    CHECK(contains(rows, "/set voice en"));
    CHECK(contains(rows, "/stopwatch"));
    CHECK(contains(rows, "/quit")); // still all of it on the screen
}

static void testADoneTimerFillsTheScreen()
{
    View v = doneScreen();
    auto rows = gina::render(v);
    CHECK(inkedRows(rows, 1, v.rows - 1) >= 5); // the step, big
    CHECK(contains(rows, "is done"));
    CHECK(contains(rows, "30 min, started 14:05"));
    CHECK(rows.back().find("any key") != std::string::npos);
    v.done.late = true;
    CHECK(contains(gina::render(v), "WHILE THE CONSOLE WAS OFF"));
}

// A timer's message, said on the speakers, is on the screen too, under its
// name: who's in the kitchen sees what it was for.
static void testADoneTimerShowsItsMessage()
{
    View v = doneScreen();
    v.done.step = "SKOLE";
    v.done.message = "Nu skal I gå i skole";
    for (auto [c, r] : {std::pair{100, 30}, std::pair{80, 24}})
    {
        v.cols = c;
        v.rows = r;
        const auto rows = gina::render(v);
        CHECK(contains(rows, "Nu skal I gå i skole"));
        CHECK(contains(rows, "is done"));
        CHECK(static_cast<int>(rows.size()) == r);
    }
    v.cols = 40;
    v.rows = 12;
    checkSize(v); // too small for it: still the screen's size
}

static void testTheSaverShowsTheCountdowns()
{
    View v = brewing();
    v.phase = Phase::Done;
    v.saver = true;
    v.saverClock = "14:05";
    v.saverT = 3.0;
    v.saverTimers = "FOLD 12:30";
    CHECK(contains(gina::render(v), "FOLD 12:30"));
    v.season = gina::Season::Christmas;
    CHECK(contains(gina::render(v), "FOLD 12:30"));
}

// Every season on the timer's lists too: snow settles on them while they
// stand still, an arrow sets off New Year's rockets, and the catching game
// is offered on the top list (the timer list's left and right set the time).
static void testSnowSettlesOnTheTimerList()
{
    View v = timerList();
    v.season = gina::Season::Christmas;
    v.animT = 60.0; // Santa is away
    v.mode = textkit::Mode::ANSI256;
    v.timerIndex = 1;
    std::vector<int> weights;
    for (double still : {0.0, 20.0, 120.0})
    {
        v.sizeStillS = still;
        weights.push_back(snowLying(gina::render(v)));
    }
    CHECK(weights[0] == 0);
    CHECK(weights[1] > weights[0]);
    CHECK(weights[2] > weights[1]);
}

static void testAMoveOnTheNewListsSetsOffRockets()
{
    for (View v : {activities(), timerList()})
    {
        v.season = gina::Season::Christmas;
        v.picks = 1;
        int shown = 0;
        for (double t = 0.0; t < gina::NY_PICK_SHOW_S; t += 0.1)
        {
            v.pickedAgoS = t;
            v.newYear = true;
            shown += rocketCells(v);
        }
        CHECK(shown > 100);
    }
}

static void testCatchThePresentsOnTheActivityList()
{
    View v = activities();
    v.season = gina::Season::Christmas;
    CHECK(contains(gina::render(v), "catch the presents"));
    View t = timerList();
    t.season = gina::Season::Christmas;
    CHECK(!contains(gina::render(t), "catch the presents"));
}

// Martin: "reduce the space between the list options abit" and "increase
// the font size a little for the time text". The timer list sits closer than
// the sizes, with one blank row between entries, and its times are bright
// (a terminal has no size between a line and the big font).
static void testTheTimerListIsCloseAndItsTimesBright()
{
    View v = timerList();
    v.timers = {{"FOLD", 2700, 2700.0}};
    v.wallNow = 0.0;
    v.timerIndex = 0; // FOLD, then NEW TIMER under it
    const auto rows = gina::render(v);
    int chosenLabel = -1;
    int next = -1;
    for (int i = 0; i < static_cast<int>(rows.size()); ++i)
    {
        const auto &r = rows[static_cast<std::size_t>(i)];
        if (chosenLabel < 0 && r.find("FOLD \xC2\xB7 45 min") != std::string::npos)
        {
            chosenLabel = i;
        }
        if (chosenLabel >= 0 && next < 0 && r.find("NEW TIMER") != std::string::npos)
        {
            next = i;
        }
    }
    CHECK(chosenLabel > 0 && next > chosenLabel);
    CHECK(next - chosenLabel <= 2); // one blank row between them at most
    v.mode = textkit::Mode::ANSI256;
    bool bright = false;
    for (const auto &r : gina::render(v))
    {
        bright = bright ||
                 (r.find("45 min") != std::string::npos && r.find("38;5;231") != std::string::npos);
    }
    CHECK(bright);
}

// The baking mode (docs/superpowers/specs/2026-12-19-baking-mode-design.md).
static void testWhatsOnHasBaking()
{
    View v = activities();
    v.activityIndex = 2;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "recipes and their steps"));
    CHECK(contains(rows, "timers and a stopwatch"));
}

static void testTheBakingListHasSourdough()
{
    View v = quiet();
    v.timerMode = true;
    v.kitchenTitle = "BAKING";
    v.bakingList = true;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "WHAT ARE WE BAKING?"));
    CHECK(contains(rows, "by baker's percentages"));
    CHECK(rows.front().find("BAKING") != std::string::npos);
    CHECK(rows.back().find("open") != std::string::npos);
}

// MUSIC (docs/superpowers/specs/2026-12-20-music-design.md).
static View musicList()
{
    View v = quiet();
    v.timerMode = true;
    v.kitchenTitle = "MUSIC";
    v.musicList = true;
    // Names too long for the big font: plain text, so the test can read them.
    v.favorites = {{"Kevin MacLeod Royalty-Free Fantasy Music Playlist", "YouTube Music"},
                   {"Jazz for a long dinner with friends and family", "YouTube Music"}};
    return v;
}

static void testWhatsOnHasMusic()
{
    View v = activities();
    v.activityIndex = 3;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "your Sonos favorites and playlists"));
    CHECK(contains(rows, "recipes and their steps"));
}

static void testTheMusicListShowsTheFavorites()
{
    const View v = musicList();
    const auto rows = gina::render(v);
    CHECK(contains(rows, "WHAT ARE WE PLAYING?"));
    CHECK(contains(rows, "KEVIN MACLEOD ROYALTY-FREE FANTASY MUSIC PLAYLIST"));
    CHECK(contains(rows, "JAZZ FOR A LONG DINNER"));
    CHECK(contains(rows, "STOP"));
    CHECK(rows.front().find("MUSIC") != std::string::npos);
    CHECK(rows.back().find(" play") != std::string::npos);
    CHECK(rows.back().find(" volume") != std::string::npos);
    checkSize(v);
}

static void testOnStopTheHintSaysStop()
{
    View v = musicList();
    v.musicIndex = 2;
    const auto rows = gina::render(v);
    CHECK(rows.back().find(" stop") != std::string::npos);
    CHECK(rows.back().find(" play") == std::string::npos);
}

static void testTheMusicListWhileLooking()
{
    View v = musicList();
    v.favorites.clear();
    v.musicLooking = true;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "WHAT ARE WE PLAYING?"));
    CHECK(contains(rows, "asking the speakers for the favorites and playlists"));
    CHECK(rows.back().find(" ask again") == std::string::npos); // it is asking
    checkSize(v);
}

static void testNoFavoritesSaysHowToSaveOne()
{
    View v = musicList();
    v.favorites.clear();
    const auto rows = gina::render(v);
    CHECK(contains(rows, "No Sonos favorites or playlists yet"));
    CHECK(contains(rows, "Save a favorite or make a playlist in the Sonos app"));
    // Saved one since? Space asks the speakers again.
    CHECK(rows.back().find(" ask again") != std::string::npos);
}

static void testAMusicProblemShows()
{
    View v = musicList();
    v.favorites.clear();
    v.musicProblem = "no Sonos speaker answered on the network";
    const auto rows = gina::render(v);
    CHECK(contains(rows, "no Sonos speaker answered on the network"));
    CHECK(!contains(rows, "No Sonos favorites or playlists yet"));
}

// Lower case, an accent, & and an emoji: shouted, and never wider than the
// screen, big or not.
static void testAFavoriteTheFontCantDraw()
{
    View v = musicList();
    v.favorites = {{"Café del Mar \xE2\x98\x95 & friends", "TuneIn"}, {"Jazz", ""}};
    checkSize(v);
    v.favorites.push_back({std::string(150, 'x'), ""}); // wider than the screen
    checkSize(v);
    v.musicIndex = 1;
    checkSize(v);
}

// The review: Danish letters vanished from the list ("Børn" as "B RN"),
// and an emoji made a row wider than the terminal.
static void testDanishNamesKeepTheirLetters()
{
    View v = musicList();
    v.favorites = {{"Børnesange fra København og Århus og Ølstykke", ""},
                   {"Christmas Hits \xF0\x9F\x8E\x84\xF0\x9F\x8E\x85 for the whole family", ""}};
    const auto rows = gina::render(v);
    CHECK(contains(rows, "BØRNESANGE FRA KØBENHAVN OG ÅRHUS OG ØLSTYKKE"));
    CHECK(contains(rows, "CHRISTMAS HITS FOR THE WHOLE FAMILY"));
    for (const std::string &r : rows)
    {
        CHECK(r.find('\xF0') == std::string::npos); // no four-byte letter: no emoji
    }
}

// The big font's size comes from the widest name as drawn, not its bytes:
// ÆØÅ take two bytes each and made a short name look the widest.
static void testTheWidestNameAsDrawnSetsTheSize()
{
    View v = musicList();
    const std::string shortOne = "ÆØÅÆØÅÆØÅ";
    const std::string longOne = "MMMMMMMMMMMMMMMMM";
    CHECK(shortOne.size() > longOne.size());
    CHECK(gina::hugeWidth(shortOne, 1) <= v.cols - 8);
    CHECK(gina::hugeWidth(longOne, 1) > v.cols - 8);
    v.favorites = {{shortOne, ""}, {longOne, ""}};
    // Too wide for the font at any size: all of it as text.
    CHECK(contains(gina::render(v), longOne));
}

static void testHelpHasMusic()
{
    View v = brewing();
    v.overlay = Overlay::Help;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "/music"));
    CHECK(contains(rows, "the Sonos favorites and playlists"));
    CHECK(contains(rows, "/check"));
    CHECK(contains(rows, "/quit")); // still all of it on the screen
}

static void testSourdoughShowsTheAmountsAndTheSteps()
{
    View v = sourdough();
    v.bake.folds = 2;
    v.doughIndex = 1; // WATER
    const auto rows = gina::render(v);
    CHECK(contains(rows, "SOURDOUGH"));
    // Martin, of the amounts in big digits: "The font is too large. Bring
    // back the original font size, like it was." The recipe is one line of
    // plain text under the headline, and nowhere in digits three rows tall.
    const std::string line =
        "500 g flour \xC2\xB7 375 g water \xC2\xB7 100 g sourdough \xC2\xB7 10 g salt";
    CHECK(rows[2].find(line) != std::string::npos);
    CHECK(!contains(rows, textkit::bigDigits("500").front()));
    CHECK(contains(rows, "water \xC2\xB7 375 g"));
    CHECK(contains(rows, "flour"));
    CHECK(rows.back().find("Left Right") != std::string::npos);
    CHECK(rows.back().find("type") != std::string::npos);
    v.doughIndex = 4; // COIL FOLD
    const auto steps = gina::render(v);
    CHECK(contains(steps, "1 h \xC2\xB7 2 done"));
    CHECK(contains(steps, "the folds are done"));
    CHECK(steps.back().find("Left Right") == std::string::npos);
    CHECK(steps.back().find("start") != std::string::npos);
}

static void testARunningStepShowsItsCountdown()
{
    View v = sourdough();
    v.wallNow = 1000.0;
    v.timers = {{"COIL FOLD 2", 3600, 1000.0 + 2472.0}};
    v.doughIndex = 4;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "COIL FOLD 2 \xC2\xB7 1 h"));
    CHECK(rows.front().find("COIL FOLD 2 41:12") != std::string::npos); // the top bar
    CHECK(rows.back().find("Backspace") != std::string::npos);
}

static void testHelpNamesTheDough()
{
    View v = quiet();
    v.overlay = Overlay::Help;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "/flour"));
    CHECK(contains(rows, "/ntfy test"));
    CHECK(contains(rows, "/quit")); // the last line still fits
}

// The pizza mode (docs/superpowers/specs/2026-12-22-pizza-mode-design.md).
// The biggest size _text is drawn at in the big font; 0 when it isn't.
static int bigScale(const std::vector<std::string> &_rows, const std::string &_text)
{
    for (int scale = 3; scale >= 1; --scale)
    {
        if (containsBig(_rows, _text, scale))
        {
            return scale;
        }
    }
    return 0;
}

// DOUGHS: the iPhone app's doughs, inside WHAT ARE WE BAKING?.
static View doughsUp()
{
    View v = quiet();
    v.timerMode = true;
    v.kitchenTitle = "BAKING";
    v.bakingList = true;
    v.phoneLevel = 1;
    v.phoneKnown = true;
    v.wallNow = 1000.0;
    const auto said = kitchen::parseDoughs(
        "doughs\t1\t1\t1\n"
        "dough\tnow\tFOCACCIA\tbulk 2 h 05 of 5 h 00\n"
        "title\tFOCACCIA \xC2\xB7 NOW\n"
        "sub\t500 g flour \xC2\xB7 80 % water\n"
        "step\tBREAD FOLD 2\n"
        "bulk\t50\t2 h 05 of 5 h 00\n"
        "graph\t25\t28\t24.0,24.0,26.0,26.0,26.5,26.5,29.5,29.5,-,-,-,-,-,-,-,-\n"
        "mark\t0\t0\tFOLD 1\tdone\n"
        "mark\t7\t7\tnow\tnow\n"
        "hour\t0\t14:25\n"
        "hour\t11\t17:40\n"
        "fact\tbox\tnow 29.5\xC2\xB0, average 26.5\xC2\xB0\n"
        "dough\twaiting\tROLLS\tin the fridge 3 h 20\n"
        "title\tROLLS \xC2\xB7 WAITING\n"
        "sub\t600 g flour \xC2\xB7 75 % water\n"
        "mark\t63\t58\tFRIDGE\tfridge\n"
        "fact\tbulk\t5 h 15, aimed at 5 h 00\n"
        "fact\tfolds\t3\n"
        "dough\tbakes\tBREAD\t28 Dec \xC2\xB7 4 of 5 stars\n");
    CHECK(said.has_value());
    v.phoneDoughs = *said;
    return v;
}

static void testTheBakingListLeadsToTheDoughs()
{
    View v = quiet();
    v.timerMode = true;
    v.kitchenTitle = "BAKING";
    v.bakingList = true;
    v.bakingIndex = gina::BAKING_DOUGHS;
    const auto rows = gina::render(v);
    CHECK(bigScale(rows, "DOUGHS") > 0);
    CHECK(contains(rows, "now, waiting and the bakes"));
    CHECK(rows.back().find("open") != std::string::npos);
}

static void testTheDoughsAreListedByStage()
{
    View v = doughsUp();
    const auto rows = gina::render(v);
    CHECK(static_cast<int>(rows.size()) == v.rows);
    CHECK(contains(rows, "DOUGHS"));
    CHECK(contains(rows, "1 now \xC2\xB7 1 waiting \xC2\xB7 1 bake"));
    CHECK(bigScale(rows, "FOCACCIA") > 0);
    CHECK(contains(rows, "NOW \xC2\xB7 bulk 2 h 05 of 5 h 00"));
    CHECK(contains(rows, "ROLLS"));
    CHECK(rows.back().find("open") != std::string::npos);
    // Its running step's countdown, from the timers.
    v.timers = {{"BREAD FOLD 2", 3600, 1000.0 + 760.0}};
    CHECK(contains(gina::render(v), "NOW \xC2\xB7 FOLD 2 in 12:40 \xC2\xB7 bulk 2 h 05 of 5 h 00"));
    v.phoneIndex = 1;
    const auto second = gina::render(v);
    CHECK(bigScale(second, "ROLLS") > 0);
    CHECK(contains(second, "WAITING \xC2\xB7 in the fridge 3 h 20"));
}

static void testNoDoughsSaysHowOneGetsHere()
{
    View v = doughsUp();
    v.phoneDoughs = {};
    const auto none = gina::render(v);
    CHECK(contains(none, "No doughs yet."));
    CHECK(contains(none, "iPhone app"));
    CHECK(none.back().find("open") == std::string::npos);
    v.phoneKnown = false;
    CHECK(contains(gina::render(v), "asking for the doughs"));
    // A dough's own screen with no dough left: the same.
    v.phoneLevel = 2;
    CHECK(contains(gina::render(v), "asking for the doughs"));
}

static void testADoughHasItsGraph()
{
    View v = doughsUp();
    v.phoneLevel = 2;
    v.timers = {{"BREAD FOLD 2", 3600, 1000.0 + 760.0}};
    const auto rows = gina::render(v);
    CHECK(static_cast<int>(rows.size()) == v.rows);
    CHECK(contains(rows, "FOCACCIA \xC2\xB7 NOW"));
    CHECK(contains(rows, "500 g flour \xC2\xB7 80 % water"));
    CHECK(contains(rows, "28\xC2\xB0") && contains(rows, "25\xC2\xB0"));
    CHECK(contains(rows, "\xE2\x96\x80") || contains(rows, "\xE2\x96\x84")); // the curve
    // From 26.5 to 29.5 in one column: joined by whole cells, not two loose dots.
    CHECK(contains(rows, "\xE2\x96\x88"));
    CHECK(contains(rows, "FOLD 1") && contains(rows, "now"));
    CHECK(contains(rows, "14:25") && contains(rows, "17:40"));
    CHECK(contains(rows, "FOLD 2 IN") && containsBig(rows, "12:40", 1));
    CHECK(contains(rows, "2 h 05 of 5 h 00"));
    CHECK(contains(rows, "now 29.5\xC2\xB0, average 26.5\xC2\xB0"));
    CHECK(rows.back().find("the next one") != std::string::npos);
    CHECK(rows.back().find("back") != std::string::npos);
    // Its timer over or gone: no countdown.
    v.timers.clear();
    CHECK(!contains(gina::render(v), "FOLD 2 IN"));

    // One without the box's temperatures still has its steps and facts.
    v.phoneIndex = 1;
    const auto rolls = gina::render(v);
    CHECK(contains(rolls, "ROLLS \xC2\xB7 WAITING"));
    CHECK(contains(rolls, "the box has no temperatures for this one"));
    CHECK(contains(rolls, "FRIDGE"));
    CHECK(contains(rolls, "5 h 15, aimed at 5 h 00"));
    // In every size it is the screen's size, and never more.
    for (int rows_ : {12, 16, 24, 30})
    {
        for (int index : {0, 1, 2})
        {
            v.rows = rows_;
            v.phoneIndex = index;
            const auto all = gina::render(v);
            CHECK(static_cast<int>(all.size()) == rows_);
        }
    }
}

static void testTheBakingListHasPizza()
{
    View v = quiet();
    v.timerMode = true;
    v.kitchenTitle = "BAKING";
    v.bakingList = true;
    const auto first = gina::render(v);
    CHECK(contains(first, "WHAT ARE WE BAKING?"));
    CHECK(contains(first, "by baker's percentages"));
    CHECK(contains(first, "by the dough ball"));
    CHECK(bigScale(first, "SOURDOUGH") > bigScale(first, "PIZZA")); // the chosen one is the big one
    v.bakingIndex = 1;
    const auto second = gina::render(v);
    CHECK(bigScale(second, "PIZZA") > bigScale(second, "SOURDOUGH"));
    CHECK(contains(second, "by the dough ball"));
    CHECK(second.front().find("BAKING") != std::string::npos);
    CHECK(second.back().find("Up Down") != std::string::npos);
    CHECK(second.back().find("open") != std::string::npos);
    checkSize(v);
}

static void testPizzaShowsTheRecipeAndItsLines()
{
    View v = pizza();
    v.pizzaIndex = 1; // WEIGHT
    const auto rows = gina::render(v);
    CHECK(contains(rows, "PIZZA"));
    // The recipe, on its line under the headline.
    CHECK(rows[2].find("543 g flour \xC2\xB7 337 g water \xC2\xB7 163 g sourdough \xC2\xB7 "
                       "1.1 g dry yeast \xC2\xB7 16 g salt") != std::string::npos);
    CHECK(!contains(rows, textkit::bigDigits("543").front()));
    CHECK(contains(rows, "each \xC2\xB7 1060 g of dough"));
    CHECK(contains(rows, "balls"));
    CHECK(contains(rows, "water \xC2\xB7 337 g"));
    CHECK(bigScale(rows, "265 g") > 0);
    CHECK(rows.front().find("BAKING") != std::string::npos); // the top bar
    v.pizzaIndex = 3;                                        // RISING
    const auto rising = gina::render(v);
    CHECK(bigScale(rising, "HYBRID") > 0);
    CHECK(contains(rising, "163 g sourdough \xC2\xB7 1.1 g dry yeast"));
    v.pizzaDough.rising = kitchen::Rising::DryYeast;
    const auto dry = gina::render(v);
    CHECK(bigScale(dry, "DRY YEAST") > 0);
    CHECK(contains(dry,
                   "641 g flour \xC2\xB7 398 g water \xC2\xB7 1.9 g dry yeast \xC2\xB7 19 g salt"));
    CHECK(!contains(dry, "sourdough"));
}

// The line costs the list nothing: its letters are the size they are on a
// list alone, on the kitchen's screen and on smaller ones.
static void testTheRecipesLineLeavesTheListItsSize()
{
    const std::string line =
        "500 g flour \xC2\xB7 375 g water \xC2\xB7 100 g sourdough \xC2\xB7 10 g salt";
    View v = sourdough();
    v.doughIndex = 3; // FIRST STRETCH, the widest
    for (const auto &size : {std::pair<int, int>{100, 30}, {90, 30}, {100, 18}})
    {
        v.cols = size.first;
        v.rows = size.second;
        const auto rows = gina::render(v);
        CHECK(rows[2].find(line) != std::string::npos);
        CHECK(containsBig(rows, "FIRST STRETCH", 1));
    }
    View p = pizza();
    p.pizzaIndex = 0; // BALLS
    CHECK(containsBig(gina::render(p), "4", 2));
    p.cols = 60; // narrower than the hybrid's five ingredients: what fits of them
    CHECK(contains(gina::render(p), "543 g flour \xC2\xB7 337 g water"));
}

// With the line under the headline, every row is the screen's width.
static void testTheRecipesLineFitsEveryScreen()
{
    for (const auto &size : {std::pair<int, int>{100, 30},
                             {120, 40},
                             {200, 50},
                             {96, 30},
                             {90, 28},
                             {80, 24},
                             {60, 20}})
    {
        View s = sourdough();
        s.bake.flourG = 5000; // the most: four digits everywhere but the salt
        s.bake.waterPct = 120;
        View p = pizza();
        p.pizzaDough = {20, 500, 50, kitchen::Rising::Hybrid}; // the most flour
        for (View *v : {&s, &p})
        {
            v->cols = size.first;
            v->rows = size.second;
            for (int line = 0; line < 4; ++line)
            {
                v->doughIndex = line;
                v->pizzaIndex = line;
                checkSize(*v);
            }
        }
    }
}

// Left and right change the line; Enter, Space and a tap do nothing, so
// the hint offers neither.
static void testPizzasHintIsTheArrows()
{
    const int lines = static_cast<int>(kitchen::pizzaLines(pizza().pizzaDough).size());
    CHECK(lines == 7); // the hybrid: every line there is
    for (int line = 0; line < lines; ++line)
    {
        View v = pizza();
        v.pizzaIndex = line;
        const std::string hint = gina::render(v).back();
        CHECK(hint.find("Up Down") != std::string::npos);
        CHECK(hint.find("Left Right") != std::string::npos);
        CHECK(hint.find("change") != std::string::npos);
        CHECK(hint.find("Esc") != std::string::npos);
        CHECK(hint.find("Space") == std::string::npos);
        CHECK(hint.find("type") == std::string::npos);
        CHECK(hint.find("start") == std::string::npos);
    }
}

static void testOneBallIsABall()
{
    View v = pizza();
    v.pizzaDough.balls = 1;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "ball"));
    CHECK(!contains(rows, "balls"));
    CHECK(contains(rows, "each \xC2\xB7 265 g of dough"));
}

static void testPizzaFitsSmallScreens()
{
    View v = pizza();
    v.pizzaDough = {20, 500, 50, kitchen::Rising::Hybrid}; // the widest recipe: 78 columns
    checkSize(v);
    for (const auto &size : {std::pair<int, int>{80, 24}, {60, 20}, {40, 12}})
    {
        v.cols = size.first;
        v.rows = size.second;
        for (int line = 0; line < 7; ++line)
        {
            v.pizzaIndex = line;
            checkSize(v);
        }
    }
    // Five ingredients don't fit down the side of 24 rows: the line, whole.
    v.cols = 80;
    v.rows = 24;
    CHECK(contains(gina::render(v), "5459 g flour \xC2\xB7 2729 g water \xC2\xB7 1638 g sourdough "
                                    "\xC2\xB7 10.9 g dry yeast \xC2\xB7 164 g salt"));
}

// Under RISING: what it uses of the flour, and the salt, each a line to set
// with its percent big and its weight under it.
static void testPizzasSharesAreLinesToSet()
{
    View v = pizza(); // the hybrid
    const auto at = [&](int _line)
    {
        v.pizzaIndex = _line;
        return gina::render(v);
    };
    CHECK(bigScale(at(4), "30 %") > 0);
    CHECK(contains(at(4), "sourdough \xC2\xB7 163 g"));
    CHECK(bigScale(at(5), "0.20 %") > 0);
    CHECK(contains(at(5), "dry yeast \xC2\xB7 1.1 g"));
    CHECK(bigScale(at(6), "3.0 %") > 0);
    CHECK(contains(at(6), "salt \xC2\xB7 16 g"));
    // Only what the rising uses.
    v.pizzaDough.rising = kitchen::Rising::Sourdough;
    CHECK(bigScale(at(4), "20 %") > 0);
    CHECK(contains(at(4), "sourdough \xC2\xB7 115 g"));
    CHECK(bigScale(at(5), "3.0 %") > 0);
    CHECK(!contains(at(5), "dry yeast"));
    v.pizzaDough.rising = kitchen::Rising::DryYeast;
    CHECK(bigScale(at(4), "0.30 %") > 0);
    CHECK(contains(at(4), "dry yeast \xC2\xB7 1.9 g"));
    CHECK(bigScale(at(5), "3.0 %") > 0);
    // Its own shares, as set.
    v.pizzaDough.dryYeastShare = 6;
    v.pizzaDough.saltShare = 280;
    CHECK(bigScale(at(4), "0.06 %") > 0);
    CHECK(contains(at(4), "dry yeast \xC2\xB7 0.39 g"));
    CHECK(bigScale(at(5), "2.8 %") > 0);
    // A cursor past the last line (the hybrid has one more) stands on the last.
    CHECK(bigScale(at(6), "2.8 %") > 0);
    checkSize(v);
}

// The water is a share of the flour weighed. With sourdough in the dough
// the line also says what the dough comes to.
static void testPizzasWaterSaysWhatTheDoughComesTo()
{
    View v = pizza(); // the hybrid: 30 % of sourdough
    v.pizzaIndex = 2;
    CHECK(contains(gina::render(v), "water \xC2\xB7 337 g \xC2\xB7 67 % counting the sourdough"));
    v.pizzaDough.rising = kitchen::Rising::Sourdough;
    CHECK(contains(gina::render(v), "water \xC2\xB7 355 g \xC2\xB7 65 % counting the sourdough"));
    v.pizzaDough.rising = kitchen::Rising::DryYeast;
    const auto dry = gina::render(v);
    CHECK(contains(dry, "water \xC2\xB7 398 g"));
    CHECK(!contains(dry, "counting"));
}

// The numbers set the list's size, whatever the rising is called: its name
// is drawn a size down when that is what fits.
static void testPizzasNumbersAreAlwaysBig()
{
    for (const kitchen::Rising r :
         {kitchen::Rising::Sourdough, kitchen::Rising::DryYeast, kitchen::Rising::Hybrid})
    {
        View v = pizza();
        v.pizzaDough.rising = r;
        v.pizzaIndex = 1; // WEIGHT
        CHECK(bigScale(gina::render(v), "265 g") == 2);
        v.pizzaIndex = 3; // RISING
        const auto rows = gina::render(v);
        const std::string name = kitchen::risingName(r);
        CHECK(bigScale(rows, name) == (r == kitchen::Rising::Hybrid ? 2 : 1));
        checkSize(v);
    }
}

// The season dresses PIZZA as it does SOURDOUGH: snow settles on it while
// it stands still, and left and right are never the catching game's there.
static void testSnowSettlesOnPizza()
{
    View v = pizza();
    v.season = gina::Season::Christmas;
    v.animT = 60.0; // Santa is away
    v.mode = textkit::Mode::ANSI256;
    v.pizzaIndex = 1;
    std::vector<int> weights;
    for (double still : {0.0, 20.0, 120.0})
    {
        v.sizeStillS = still;
        weights.push_back(snowLying(gina::render(v)));
    }
    CHECK(weights[0] == 0);
    CHECK(weights[1] > weights[0]);
    CHECK(weights[2] > weights[1]);
    CHECK(!contains(gina::render(v), "catch the presents"));
}

// Under a recipe's amounts the snow settles on the list, as it does on a
// list alone, and never on the amounts: they are there to be read. The same
// for the snow an arrow shakes off. On every line of both recipes.
static void testTheSnowLiesOnTheListNotOnTheRecipe()
{
    struct Recipe
    {
        View v;
        int lines;
        std::vector<kitchen::Part> parts;
    };
    std::vector<Recipe> recipes;
    {
        View v = sourdough();
        recipes.push_back(
            {v, 2 + kitchen::BAKE_STEPS, kitchen::amountsParts(v.bake.flourG, v.bake.waterPct)});
    }
    for (kitchen::Rising r :
         {kitchen::Rising::Sourdough, kitchen::Rising::DryYeast, kitchen::Rising::Hybrid})
    {
        View v = pizza();
        v.pizzaDough.rising = r;
        recipes.push_back({v, static_cast<int>(kitchen::pizzaLines(v.pizzaDough).size()),
                           kitchen::pizzaParts(v.pizzaDough)});
    }
    for (const Recipe &recipe : recipes)
    {
        // The row the amounts are on: the line under the headline.
        const std::string first = recipe.parts.front().grams + " g " + recipe.parts.front().name;
        const int ends = gina::render(recipe.v)[2].find(first) != std::string::npos ? 2 : -1;
        CHECK(ends == 2);
        for (int line = 0; line < recipe.lines; ++line)
        {
            View v = recipe.v;
            v.season = gina::Season::Christmas;
            v.animT = 60.0; // Santa is away
            v.mode = textkit::Mode::ANSI256;
            v.doughIndex = line;
            v.pizzaIndex = line;
            v.sizeStillS = 300.0;
            std::vector<int> at;
            snowLying(gina::render(v), &at);
            View plain = v;
            plain.season = gina::Season::None;
            plain.animate = false;
            plain.mode = textkit::Mode::NONE;
            const auto bare = gina::render(plain);
            int onTheList = 0;
            for (int a : at)
            {
                const auto row = static_cast<std::size_t>(a / 1000);
                const auto col = static_cast<std::size_t>(a % 1000);
                if (cellsOf(bare[row])[col] != " ")
                {
                    continue; // a label's own point, as bright as the snow
                }
                CHECK(a / 1000 > ends); // never on the amounts
                onTheList += a / 1000 > ends ? 1 : 0;
                const std::string below = cellsOf(bare[row + 1])[col];
                CHECK(below == "\xE2\x96\x88" || below == "\xE2\x96\x80"); // █ or ▀: a glyph's top
            }
            CHECK(onTheList > 0);
            // An arrow: what comes off the list is what lay on it.
            v.sizeStillS = 0.0;
            v.shakenIndex = line;
            v.shakenStoodS = 300.0;
            v.shakenAgoS = 0.02; // barely off yet
            const auto falling = snowFalling(gina::render(v));
            CHECK(!falling.empty());
            CHECK(std::all_of(falling.begin(), falling.end(),
                              [&](int _f) { return _f / 1000 > ends; }));
        }
    }
}

// Left and right set SOURDOUGH's amounts and PIZZA's: the help says
// BAKING's, in a line that still fits the screen.
static void testHelpCoversBakingsAmounts()
{
    View v = quiet();
    v.overlay = Overlay::Help;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "NEW TIMER's time, BAKING's amounts"));
    CHECK(contains(rows, "catch the presents")); // the whole line, to its end
    CHECK(contains(rows, "/quit"));
}

// The weather (docs/superpowers/specs/2026-12-20-weather-design.md).
static const std::string WEATHER = "5\xC2\xB0 \xC2\xB7 overcast";

static int countOf(const std::string &_s, const std::string &_what)
{
    int n = 0;
    for (std::size_t at = _s.find(_what); at != std::string::npos; at = _s.find(_what, at + 1))
    {
        ++n;
    }
    return n;
}

static bool endsWith(const std::string &_s, const std::string &_end)
{
    return _s.size() >= _end.size() && _s.compare(_s.size() - _end.size(), _end.size(), _end) == 0;
}

static void testTheWeatherIsInTheTopBar()
{
    View v = timerList();
    CHECK(gina::render(v)[0].find("overcast") == std::string::npos);
    v.weather = WEATHER;
    std::string top = gina::render(v)[0];
    CHECK(endsWith(top, " " + WEATHER + " "));
    CHECK(textkit::displayWidth(top) == 100);

    View coffee = quiet(); // the right side is the game's: the weather after it
    coffee.weather = WEATHER;
    top = gina::render(coffee)[0];
    CHECK(endsWith(top, "free brew  \xC2\xB7  " + WEATHER + " "));
    CHECK(textkit::displayWidth(top) == 100);
}

// The garland fills what's left, after the weather.
static void testTheWeatherAtChristmas()
{
    View v = timerList();
    v.season = gina::Season::Christmas;
    v.weather = WEATHER;
    CHECK(endsWith(gina::render(v)[0], " " + WEATHER + " "));
}

static void testTheWeatherGivesWayToTheTimers()
{
    View one = timerList();
    one.wallNow = 1000.0;
    one.timers = {{"FOLD 1", 1800, 1060.0}};
    one.weather = WEATHER;
    CHECK(countOf(gina::render(one)[0], "FOLD") == 1);
    CHECK(countOf(gina::render(one)[0], "overcast") == 1);

    bool shown = false;
    bool hidden = false;
    for (int cols = 40; cols <= 100; ++cols)
    {
        for (int n = 0; n <= 6; ++n)
        {
            View v = timerList();
            v.cols = cols;
            v.wallNow = 1000.0;
            for (int i = 0; i < n; ++i)
            {
                v.timers.push_back({"FOLD " + std::to_string(i + 1), 1800, 1060.0 + 600.0 * i});
            }
            const std::string without = gina::render(v)[0];
            v.weather = WEATHER;
            const std::string with = gina::render(v)[0];
            CHECK(countOf(with, "FOLD") == countOf(without, "FOLD"));
            CHECK(textkit::displayWidth(with) == cols);
            (with.find("overcast") != std::string::npos ? shown : hidden) = true;
        }
    }
    CHECK(shown && hidden);
}

static void testTheWeatherGivesWayToTheWeightAndTheLink()
{
    bool shown = false;
    bool hidden = false;
    for (int cols = 30; cols <= 100; ++cols)
    {
        for (int n = 0; n <= 3; ++n)
        {
            for (bool connected : {true, false})
            {
                View v = quiet();
                v.cols = cols;
                v.choosingSize = true; // the weight in the top bar
                v.connected = connected;
                v.link = connected ? "" : "looking for GINA1379";
                v.wallNow = 1000.0;
                for (int i = 0; i < n; ++i)
                {
                    v.timers.push_back({"PIZZA", 600, 1060.0 + 60.0 * i});
                }
                const std::string without = gina::render(v)[0];
                v.weather = WEATHER;
                const std::string with = gina::render(v)[0];
                CHECK(countOf(with, "135.4 g") == countOf(without, "135.4 g"));
                CHECK(countOf(with, "looking for") == countOf(without, "looking for"));
                CHECK(countOf(with, "PIZZA") == countOf(without, "PIZZA"));
                CHECK(textkit::displayWidth(with) == cols);
                (with.find("overcast") != std::string::npos ? shown : hidden) = true;
            }
        }
    }
    CHECK(shown && hidden);
    View v = quiet();
    v.choosingSize = true;
    v.weather = WEATHER;
    CHECK(countOf(gina::render(v)[0], "135.4 g") == 1); // at 100, room for both
    CHECK(countOf(gina::render(v)[0], "overcast") == 1);
}

// The proofing box (docs/superpowers/specs/2026-12-26-proofing-box-design.md).
static const std::string BOX = "proof 26.9\xC2\xB0";

static void testTheProofingBoxIsInTheTopBar()
{
    View v = timerList();
    CHECK(gina::render(v)[0].find("proof") == std::string::npos);
    v.proofing = BOX;
    CHECK(endsWith(gina::render(v)[0], " " + BOX + " "));
    v.weather = WEATHER; // after the box
    std::string top = gina::render(v)[0];
    CHECK(endsWith(top, " " + BOX + "  \xC2\xB7  " + WEATHER + " "));
    CHECK(textkit::displayWidth(top) == 100);

    View coffee = quiet();
    coffee.proofing = BOX;
    CHECK(endsWith(gina::render(coffee)[0], "free brew  \xC2\xB7  " + BOX + " "));
}

// Out of its range it is yellow, and nothing else in the bar is.
static void testAProofingBoxGoneColdIsYellow()
{
    View v = timerList();
    v.mode = textkit::Mode::ANSI256;
    v.proofing = "proof 24.2\xC2\xB0 cold";
    v.weather = WEATHER;
    const std::string calm = gina::render(v)[0];
    v.proofingWrong = true;
    const std::string wrong = gina::render(v)[0];
    CHECK(countOf(calm, "38;5;226m") == 0);
    CHECK(countOf(wrong, "38;5;226m" + v.proofing) == 1);
    CHECK(countOf(wrong, "38;5;226m") == 1);
}

// Narrower and narrower: the weather goes first, then the box, and never a
// timer or the weight for either.
static void testTheProofingBoxGivesWayAfterTheWeather()
{
    bool both = false;
    bool boxOnly = false;
    bool neither = false;
    for (int cols = 30; cols <= 100; ++cols)
    {
        for (int n = 0; n <= 3; ++n)
        {
            View v = quiet();
            v.cols = cols;
            v.choosingSize = true; // the weight in the top bar
            v.wallNow = 1000.0;
            for (int i = 0; i < n; ++i)
            {
                v.timers.push_back({"PIZZA", 600, 1060.0 + 60.0 * i});
            }
            const std::string without = gina::render(v)[0];
            v.proofing = BOX;
            const std::string alone = gina::render(v)[0];
            v.weather = WEATHER;
            const std::string with = gina::render(v)[0];
            CHECK(countOf(with, "135.4 g") == countOf(without, "135.4 g"));
            CHECK(countOf(with, "PIZZA") == countOf(without, "PIZZA"));
            CHECK(countOf(with, BOX) == countOf(alone, BOX)); // the weather never costs the box
            CHECK(textkit::displayWidth(with) == cols);
            const bool box = countOf(with, BOX) == 1;
            const bool weather = countOf(with, "overcast") == 1;
            both = both || (box && weather);
            boxOnly = boxOnly || (box && !weather);
            neither = neither || (!box && !weather);
        }
    }
    CHECK(both && boxOnly && neither);
}

// Where _text in the big font at _scale best matches the screen: its top
// left, and the share of its lit cells found there.
struct BigMatch
{
    int row = -1;
    int col = -1;
    double share = 0.0;
};

static BigMatch bigAt(const std::vector<std::vector<std::string>> &_g, const std::string &_text,
                      int _scale)
{
    const auto big = gridOf(gina::hugeNumber(_text, _scale));
    int lit = 0;
    for (const auto &row : big)
    {
        for (const std::string &c : row)
        {
            lit += c != " " ? 1 : 0;
        }
    }
    BigMatch best;
    const int h = static_cast<int>(big.size());
    const int w = static_cast<int>(big.front().size());
    for (int r = 0; lit > 0 && r + h <= static_cast<int>(_g.size()); ++r)
    {
        for (int c = 0; c + w <= static_cast<int>(_g[static_cast<std::size_t>(r)].size()); ++c)
        {
            int n = 0;
            for (int i = 0; i < h; ++i)
            {
                for (int j = 0; j < w; ++j)
                {
                    const std::string &want =
                        big[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)];
                    n += want != " " && cellAt(_g, r + i, c + j) == want ? 1 : 0;
                }
            }
            const double share = static_cast<double>(n) / lit;
            if (share > best.share)
            {
                best = {r, c, share};
            }
        }
    }
    return best;
}

// Of the columns where _text's top pixel is lit, placed at _at, the share
// with snow on the row above: a lower half block.
static double snowOn(const std::vector<std::vector<std::string>> &_g, const std::string &_text,
                     int _scale, BigMatch _at)
{
    const auto big = gridOf(gina::hugeNumber(_text, _scale));
    int tops = 0;
    int snowy = 0;
    for (std::size_t j = 0; j < big.front().size(); ++j)
    {
        const std::string &c = big.front()[j];
        if (c == "\xE2\x96\x80" || c == "\xE2\x96\x88") // upper half, full
        {
            ++tops;
            snowy +=
                cellAt(_g, _at.row - 1, _at.col + static_cast<int>(j)) == "\xE2\x96\x84" ? 1 : 0;
        }
    }
    return tops == 0 ? 0.0 : static_cast<double>(snowy) / tops;
}

// At Christmas the screensaver's sky says MERRY CHRISTMAS: the words in the
// big font, MERRY over CHRISTMAS, right of the star and clear of its rays at
// their longest, red and green, with snow lying on them.
static void testTheSkySaysMerryChristmas()
{
    const View v = christmasNight(21);
    const auto g = gridOf(gina::render(v));
    const BigMatch merry = bigAt(g, "MERRY", 1);
    const BigMatch christmas = bigAt(g, "CHRISTMAS", 1);
    CHECK(merry.share >= 0.9);
    CHECK(christmas.share >= 0.9);
    CHECK(merry.row == 5); // its snow two rows under the line that says what wakes it
    CHECK(christmas.row == merry.row + gina::hugeRows(1) + 1);
    const int merryMiddle = merry.col + gina::hugeWidth("MERRY", 1) / 2;
    const int christmasMiddle = christmas.col + gina::hugeWidth("CHRISTMAS", 1) / 2;
    CHECK(std::abs(merryMiddle - christmasMiddle) <= 1);
    const auto star = starAt(g);
    CHECK(star.first >= 0);
    CHECK(christmas.col > star.second + 17 + 2);
    CHECK(christmas.col + gina::hugeWidth("CHRISTMAS", 1) <= v.cols);
    CHECK(snowOn(g, "MERRY", 1, merry) >= 0.8);
    CHECK(snowOn(g, "CHRISTMAS", 1, christmas) >= 0.8);
    View coloured = v;
    coloured.mode = textkit::Mode::ANSI256;
    const auto rows = gina::render(coloured);
    CHECK(rows[5].find("\x1b[38;5;196m") != std::string::npos);             // MERRY's top: red
    CHECK(rows[5].find("\x1b[38;5;46m") != std::string::npos);              // and green
    CHECK(rows[4].find("\x1b[38;5;231m\xE2\x96\x84") != std::string::npos); // white snow on it
    checkSize(v);
}

// On Christmas Eve the star bursts, its rays flaring to their longest; the
// words leave it all of that.
static void testTheGreetingLeavesTheStarItsFlare()
{
    View v = christmasNight(24);
    v.saverT = 80.75; // a burst's flare at its height, Santa away
    const auto g = gridOf(gina::render(v));
    const auto star = starAt(g);
    CHECK(star.first >= 0);
    int right = 0;
    while (cellAt(g, star.first, star.second + 1 + right) == "-")
    {
        ++right;
    }
    CHECK(right == 17);
    CHECK(bigAt(g, "MERRY", 1).share >= 0.9);
}

// From 27 December the New Year has the sky: no words.
static void testNoGreetingFromNewYear()
{
    View v = christmasNight(28);
    v.newYear = true;
    CHECK(bigAt(gridOf(gina::render(v)), "MERRY", 1).share < 0.5);
}

// A sky with no room for them has no words, and the scene as before.
static void testNoGreetingWithoutRoom()
{
    View narrow = christmasNight(21);
    narrow.cols = 80;
    CHECK(bigAt(gridOf(gina::render(narrow)), "MERRY", 1).share < 0.5);
    checkSize(narrow);
    View low = christmasNight(21);
    low.rows = 18;
    CHECK(bigAt(gridOf(gina::render(low)), "MERRY", 1).share < 0.5);
    checkSize(low);
}

// On a big screen, the words twice the size.
static void testABigGreetingOnABigScreen()
{
    View v = christmasNight(21);
    v.cols = 200;
    v.rows = 50;
    CHECK(bigAt(gridOf(gina::render(v)), "CHRISTMAS", 2).share >= 0.9);
    checkSize(v);
}

// The snow falls behind the words, so they read whole: with Santa away,
// every lit cell of them is there, whatever the moment.
static void testTheSnowFallsBehindTheGreeting()
{
    View v = christmasNight(21);
    for (double t = 15.5; t < 44.0; t += 0.7) // Santa crosses in the first 14 s of every 45
    {
        v.saverT = t;
        CHECK(bigAt(gridOf(gina::render(v)), "CHRISTMAS", 1).share == 1.0);
    }
}

// A timer on the screensaver has its line under the one that says what
// wakes it; the words stay where they are, under both.
static void testAGreetingUnderTheTimers()
{
    View v = christmasNight(21);
    v.saverTimers = "FOLD 1  12:00";
    const BigMatch merry = bigAt(gridOf(gina::render(v)), "MERRY", 1);
    CHECK(merry.share >= 0.9);
    CHECK(merry.row == 5);
}

// SCALE (docs/superpowers/specs/2026-12-21-scale-mode-design.md): the weight
// of the scale in use, and nothing else.
static View scaleView()
{
    View v = quiet();
    v.scale = true;
    v.phase = Phase::WaitingForDose; // weighing: no brew, no dose
    v.dose.reset();
    v.elapsed = 0.0;
    v.net = 123.4;
    v.water = 123.4;
    return v;
}

// Where _text's big rows end, in columns from the left, found by its first
// inked row; -1 when it isn't there.
static int bigRightEdge(const std::vector<std::string> &_rows, const std::string &_text, int _scale)
{
    std::string first;
    for (const std::string &g : gina::hugeNumber(_text, _scale))
    {
        if (g.find_first_not_of(' ') != std::string::npos)
        {
            first = g;
            break;
        }
    }
    for (const std::string &r : _rows)
    {
        const auto at = first.empty() ? std::string::npos : r.find(first);
        if (at != std::string::npos)
        {
            return textkit::displayWidth(r.substr(0, at)) + gina::hugeWidth(_text, _scale);
        }
    }
    return -1;
}

static void testWhatsOnHasScale()
{
    View v = activities();
    v.activityIndex = 4;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "just the weight"));
    CHECK(contains(rows, "your Sonos favorites and playlists"));
}

static void testTheScaleShowsTheWeight()
{
    const View v = scaleView();
    const auto rows = gina::render(v);
    CHECK(containsBig(rows, "123.4", 2));
    CHECK(contains(std::vector<std::string>(rows.begin() + 1, rows.end()), "SCALE"));
    // The top bar names the scale in use, and has no weight or brews of its own.
    CHECK(rows.front().find("GINA1379") != std::string::npos);
    CHECK(rows.front().find("123.4 g") == std::string::npos);
    CHECK(rows.front().find("free brew") == std::string::npos);
    CHECK(rows.back().find("tare") != std::string::npos);
    CHECK(rows.back().find("back") != std::string::npos);
    checkSize(v);
}

// Sized for 8888.8, and right-aligned in that: from 5 g to over a kilogram the
// digits stay one size and the point stays put; below zero too.
static void testTheScaleKeepsItsSizeAndPoint()
{
    int edge = -2;
    for (const double g : {5.0, 1234.5, -12.3})
    {
        View v = scaleView();
        v.net = g;
        const auto rows = gina::render(v);
        char text[16];
        std::snprintf(text, sizeof text, "%.1f", g);
        CHECK(containsBig(rows, text, 2));
        if (g > 0.0)
        {
            const int at = bigRightEdge(rows, text, 2);
            CHECK(at > 0);
            CHECK(edge == -2 || at == edge);
            edge = at;
        }
    }
}

// No scale: say so, and show no weight as if it were live.
static void testTheScaleWithoutAScale()
{
    View v = scaleView();
    v.connected = false;
    v.link = "looking for GINA1379";
    const auto rows = gina::render(v);
    const std::vector<std::string> body(rows.begin() + 1, rows.end());
    CHECK(contains(body, "looking for GINA1379"));
    CHECK(contains(body, "d chooses the scale"));
    CHECK(!containsBig(rows, "123.4", 2));
    CHECK(!contains(rows, "123.4"));
    checkSize(v);
}

static void testTheScaleBeforeAReading()
{
    View v = scaleView();
    v.hasReading = false;
    const auto rows = gina::render(v);
    // The dash stands where the weight will end, not just anywhere.
    const int weightEnds = bigRightEdge(gina::render(scaleView()), "123.4", 2);
    CHECK(weightEnds > 0);
    CHECK(bigRightEdge(rows, "-", 2) == weightEnds);
    CHECK(!containsBig(rows, "123.4", 2));
    CHECK(!contains(rows, "123.4"));
}

static void testTheScaleOnSmallScreens()
{
    View v = scaleView();
    v.cols = 80;
    v.rows = 24;
    checkSize(v);
    auto rows = gina::render(v);
    CHECK(rows.back().find("tare") != std::string::npos);
    bool big = false;
    for (int s = 1; s <= 4; ++s)
    {
        big = big || containsBig(rows, "123.4", s);
    }
    CHECK(big);
    v.cols = 40;
    v.rows = 10;
    checkSize(v);
    rows = gina::render(v);
    CHECK(contains(rows, "123.4 g"));
}

int main()
{
    testWhatsOnHasScale();
    testTheScaleShowsTheWeight();
    testTheScaleKeepsItsSizeAndPoint();
    testTheScaleWithoutAScale();
    testTheScaleBeforeAReading();
    testTheScaleOnSmallScreens();
    testTheWeatherIsInTheTopBar();
    testTheWeatherAtChristmas();
    testTheWeatherGivesWayToTheTimers();
    testTheWeatherGivesWayToTheWeightAndTheLink();
    testTheProofingBoxIsInTheTopBar();
    testAProofingBoxGoneColdIsYellow();
    testTheProofingBoxGivesWayAfterTheWeather();
    testWhatsOnHasBaking();
    testTheBakingListHasSourdough();
    testWhatsOnHasMusic();
    testTheMusicListShowsTheFavorites();
    testOnStopTheHintSaysStop();
    testTheMusicListWhileLooking();
    testNoFavoritesSaysHowToSaveOne();
    testAMusicProblemShows();
    testAFavoriteTheFontCantDraw();
    testHelpHasMusic();
    testDanishNamesKeepTheirLetters();
    testTheWidestNameAsDrawnSetsTheSize();
    testSourdoughShowsTheAmountsAndTheSteps();
    testARunningStepShowsItsCountdown();
    testHelpNamesTheDough();
    testTheBakingListHasPizza();
    testTheBakingListLeadsToTheDoughs();
    testTheDoughsAreListedByStage();
    testNoDoughsSaysHowOneGetsHere();
    testADoughHasItsGraph();
    testPizzaShowsTheRecipeAndItsLines();
    testTheRecipesLineLeavesTheListItsSize();
    testPizzasSharesAreLinesToSet();
    testPizzasWaterSaysWhatTheDoughComesTo();
    testPizzasNumbersAreAlwaysBig();
    testTheRecipesLineFitsEveryScreen();
    testPizzasHintIsTheArrows();
    testOneBallIsABall();
    testPizzaFitsSmallScreens();
    testSnowSettlesOnPizza();
    testTheSnowLiesOnTheListNotOnTheRecipe();
    testHelpCoversBakingsAmounts();
    testTheTimerListIsCloseAndItsTimesBright();
    testSnowSettlesOnTheTimerList();
    testAMoveOnTheNewListsSetsOffRockets();
    testCatchThePresentsOnTheActivityList();
    testTheActivityListComesFirst();
    testTheTimerListHasNoSteps();
    testMMutesOnTheTimerList();
    testAMutedTimerHasASpeakerCrossedOut();
    testAPhoneNotToldIsSaid();
    testANewTimerOfYourOwnIsOnTheList();
    testAStopwatchCountsUpEverywhere();
    testARunningTimerCountsDownOnTheList();
    testARecentTimerStartsAgain();
    testTheTimerModeHasNoScale();
    testTheTopBarCountsDown();
    testADoneTimerFillsTheScreen();
    testADoneTimerShowsItsMessage();
    testTheCountdownsComeBeforeTheLinkStatus();
    testHelpHasTheTimerCommands();
    testTheSaverShowsTheCountdowns();
    testSnowSettlesOnTheSizesWhileTheyStandStill();
    testTheSnowFallsOffWhenTheSizeChanges();
    testANumberThatChangesKeepsTheSnowThatStillHasATop();
    testTheDayOfDecemberHangsOnAPine();
    testTheStarShinesBrighterEveryDayToChristmasEve();
    testThreeWiseMenRideToTheStar();
    testOnChristmasEveTheStarShinesOnThem();
    testOnChristmasEveTheBabyLiesInTheManger();
    testFromChristmasEveTheStarBursts();
    testTheSkySaysMerryChristmas();
    testTheGreetingLeavesTheStarItsFlare();
    testNoGreetingFromNewYear();
    testNoGreetingWithoutRoom();
    testABigGreetingOnABigScreen();
    testAGreetingUnderTheTimers();
    testTheSnowFallsBehindTheGreeting();
    testAFamilyFellsAChristmasTree();
    testSantaComesADifferentWayEachTime();
    testSantaGoesThroughWormholesPastWords();
    testTheSkyIsFullOfTwinklingStars();
    testSantaDropsAPresentAsHeGoesOver();
    testAToyComesOutOfEveryPresent();
    testPresentsDontPileUp();
    testCatchThePresentsAtChristmas();
    testSomePinesHaveStarsThatBlinkOnTheirOwnTimers();
    testTheScreensaverStandsInTheSameForest();
    testChristmasNeverCoversAWord();
    testChristmasGoesOverTheSwirlNotTheNumbers();
    testAForestOfSnowyPinesAlongTheBottom();
    testSantaFliesOverOnceInAWhile();
    testTheReindeerGallopAcrossTheSky();
    testRudolphsNoseGlows();
    testStardustTrailsTheSleigh();
    testSantaFliesOverTheScreensaver();
    testTheSceneNeedsRoom();
    testItSnowsOnEveryScreenAtChristmas();
    testTheBannerWearsAGarlandAtChristmas();
    testTheGarlandSaysMerryChristmas();
    testWhatIsLeftIsBigUnderTheBand();
    testTheBigFiguresKeepOneSizeThroughABrew();
    testTheBigFiguresMoveWithTheScreen();
    testTheBandRunsTheWholeWidth();
    testTheBigFiguresGiveWayOnASmallScreen();
    testTheBannerDoesNotShiftWhenTheScaleConnects();
    testTelemetryHasTheFiguresTheBannerDropped();
    testTheBatteryScreenIsABarAcrossTheScreen();
    testTheBatteryScreenSaysWhenNothingIsKnown();
    testAnOldBatteryLevelLooksOld();
    testTheBatteryScreenStaysOffTheDarkScreen();
    testTheBatteryScreenListsTheAirPodsHeard();
    testASingleBatteryRow();
    testNothingHeardSaysHowToHearSome();
    testANameUnknownSaysScale();
    testCalibratingStartsWithAnEmptyScale();
    testCalibratingShowsTheKnownWeightAgainstTheReading();
    testCalibratingSaysWhatChanged();
    testCalibratingSaysWhenItCannot();
    testCalibratingOffersTheScalesOwnFactorBack();
    testCalibratingFitsSmallScreens();
    testSettingsAndHelpSayHowToCalibrateAndSeeTheBattery();
    testTheScaleScreenListsWhatIsInRange();
    testTheScaleScreenSaysItIsLooking();
    testTheScaleScreenNamesTheConnectedScaleApartFromTheList();
    testSettingsSayHowToChooseAScale();
    testTheProfilesMenuIsARollingList();
    testTheChristmasScreensaver();
    testEveryScreenIsExactlyTheTerminalsSize();
    testTheHeaderNamesTheLink();
    testTheZoneIsSpelledOut();
    testTheStepsShowWhereYouAre();
    testTheDoseIsChecked();
    testWhileDosingTheScreenAsksForCoffee();
    testTheWeightFillsTheScreen();
    testTheTimerIsStillThere();
    testOverlays();
    testTheCommandLineShowsWhatIsTyped();
    testAnUnfinishedButFullyPouredBrewCounts();
    testTheScreensaverIsABouncingClock();
    testEverySettingIsDescribed();
    testTheSaverSaysWhatWakesIt();
    testTheFinishWindowIsJudged();
    testTheGameShowsTheStreak();
    testThePourGoalIsOnScreen();
    testTheChaseRacesTheWater();
    testTheChaseKeepsTheScreenStill();
    testFireworksAreDrawnOverTheScreen();
    testTheBrewCountIsKept();
    testAsleepTheScreenIsBlank();
    testTheFooterSaysWhatAKeyDoes();
    testHelpHasSpaceAndNoQToQuit();
    testAnAbandonedBrewSaysSo();
    testTheNewSettingsAreDescribed();
    testTheQuietScreenIsTheDefault();
    testTheQuietScreenIsJustNumbers();
    testTheQuietScreenShowsTheDoseUnderTheClock();
    testTheQuietScreenKeepsTheProfileStep();
    testTheQuietFooterIsTheNextKey();
    testTheQuietScreenOnlyAnswersCommands();
    testTheQuietScreenSaysNothingAtTheEnd();
    testTheColoursSurviveThePisConsole();
    testTheClockIsGreenInTheFinishWindow();
    testHelpNamesTheFullScreen();
    testTheQuietBandShrinksWithWhatIsLeft();
    testTheCoffeeHasItsGaugeToo();
    testTheSheenSweepsWhileTheClockRuns();
    testTheSwirlTurnsBehindTheNumbers();
    testItSnowsOnTheBrewAtChristmas();
    testTheAnimatedScreenIsExactlyTheTerminalsSize();
    testTheSizeScreenOffersBothSizes();
    testRatioIsTheLastSize();
    testTheChosenSizeStandsOut();
    testTheChosenSizeRollsToTheMiddle();
    testTheSizeScreenMovesToo();
    testAListsSheenIsAShadeOfGrey();
    testHelpAndTheSaverComeBeforeTheSizeScreen();
    testTheFirstScreenAsksWhoIsBrewing();
    testTheGuidesSizeScreenSpellsItOut();
    testAGuideCardSaysOneThing();
    testTheGuideSpeaksOnTheBrewScreen();
    testTheTopBarShowsTheWeightOffTheBrewScreen();
    testRocketsOverChristmasAtNewYear();
    testRocketsOverTheScreensaverAtNewYear();
    testAMoveSetsOffRocketsAtNewYear();
    testFireworksSpellHappyNewYear();
    testRocketsNeverCoverAWord();
    return ginatest::summary("screen");
}
