#pragma once

/*
 * The console's screens, as a pure function: a View in, exactly _rows strings
 * of exactly _cols display columns out. Everything the screen shows is in the
 * View, so a screen can be tested without a terminal, a Gina or a clock.
 */

#include "catchgame.hpp"
#include "gina/nearby.hpp"
#include "gina/profile.hpp"
#include "gina/session.hpp"
#include "gina/settings.hpp"
#include "gina/tap.hpp"
#include "gina/zone.hpp"
#include "kitchen/doughs.hpp"
#include "kitchen/music.hpp"
#include "kitchen/pizza.hpp"
#include "kitchen/sourdough.hpp"
#include "kitchen/timers.hpp"
#include "saver.hpp"
#include "textkit/row.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace gina
{

// At Christmas: Santa comes over every SANTA_EVERY_S, and each present he
// drops lies on the snow PRESENT_LIES_S after it lands, then goes.
constexpr double SANTA_EVERY_S = 45.0;
constexpr double PRESENT_LIES_S = 60.0;

enum class Overlay
{
    None,
    Help,
    Settings,
    Profiles,
    Devices,   // "which scale?": the compatible scales in range
    Calibrate, // the scale against a known weight
    Telemetry  // the figures about the scale and its link
};

// WHAT ARE WE BAKING?'s recipes, by their place on the list.
constexpr int BAKING_SOURDOUGH = 0;
constexpr int BAKING_PIZZA = 1;
constexpr int BAKING_DOUGHS = 2; // not a recipe: the iPhone app's doughs
constexpr int BAKING_RECIPES = 3;

struct View
{
    int cols = 80;
    int rows = 24;
    textkit::Mode mode = textkit::Mode::NONE;

    // The scale: whether it is connected, what it is called (empty before
    // one is chosen), and, while it isn't connected, what the link is doing:
    // "scanning for a Gina", "disconnected, looking again", ...
    bool connected = false;
    std::string scaleName;
    std::string link;
    double readingsPerS = 0.0;   // weight readings arriving, for the telemetry
    int battery = -1;            // percent, or -1 before it is known
    bool batteryOld = false;     // it is from an earlier connection,
    double batteryAgeS = 0.0;    // and this long ago
    uint32_t countsPerKg = 0;    // the factor in use
    std::string calibrationFrom; // "device", "local" or "default"

    Phase phase = Phase::WaitingForZero;
    bool hasReading = false;
    double net = 0.0;
    double water = 0.0;
    std::optional<double> dose;
    bool doseInRange = false;
    double doseMinG = 15.0;
    double doseMaxG = 16.0;
    double minDoseG = 3.0;
    bool autoStart = true;

    double elapsed = 0.0;
    double target = 250.0;
    double toleranceG = 2.0;

    const Profile *profile = nullptr; // nullptr: a free brew
    std::size_t stepIndex = 0;
    bool waitingForTap = false;

    Overlay overlay = Overlay::None;
    // "Which scale?": what the scan has found, where the marker is, and, when
    // the console can't look for scales here, why.
    struct Device
    {
        std::string name; // as advertised ("GINA1379")
    };
    std::vector<Device> devices;
    int deviceCursor = 0;
    double deviceScroll = -1.0; // where the list has rolled to; < 0: at the marker
    std::string deviceProblem;
    std::string deviceConnected; // the scale in use, still connected; it isn't in devices
    // Calibrating: the scale emptied and zeroed, then a known weight on it
    // and its weight typed in, then what came of it. The reading is net.
    struct Calibrate
    {
        int step = 0;         // 0: empty the scale; 1: the known weight is on; 2: done
        std::string known;    // the known weight as typed, "209.5"
        std::string problem;  // why Space did nothing, or why it can't be done at all
        bool blocked = false; // the problem is final: nothing to do here but go back
        uint32_t before = 0;  // step 2: the factor that was replaced
        double wasG = 0.0;    // step 2: what the scale read for the known weight
    };
    Calibrate calibrate;
    // b is held: the battery has the whole screen, over whatever was on it.
    bool batteryScreen = false;
    // AirPods heard nearby lately, newest first, and the time their ages are
    // counted to: on the battery screen, under the scale's battery.
    std::vector<HeardPods> heard;
    double heardNow = 0.0;
    int profileCursor = -1;      // the profiles menu's marker: 0 the free brew, then
                                 // the profiles in order; -1: on the one in use
    double profileScroll = -1.0; // where that list has rolled to; < 0: at the marker
    Settings settings;           // for the settings overlay
    std::string settingsPath;

    int brews = 0;  // finished brews, ever, on this console
    int streak = 0; // on-time pours in a row, up to now
    int bestStreak = 0;
    std::optional<double> closestS; // the pour time nearest the goal, ever
    PourWindow pour;                // the window to have all the water in
    double finishFromS = 0.0;       // the window to finish the brew in; 0 and 0: none
    double finishToS = 0.0;
    std::optional<double> pouredAt; // when the water was all in, this brew
    double fireworksT = -1.0;       // seconds into the fireworks; < 0: none
    bool fireworksSmall = false;    // the short show: on target, not on time
    bool asleep = false;            // the screen is off: draw nothing
    bool saver = false;             // the screensaver: a bouncing clock
    double saverT = 0.0;            // seconds into the screensaver
    std::string saverClock;         // the time of day for it, "14:05"
    Season season = Season::None;   // what the screensaver wears
    int decemberDay = 0;            // the day of the month in December, 1-31; 0 otherwise
    double rocketsPerS = 0.0;       // rockets going up a second over Christmas (newyear.hpp)
    double wordsT = -1.0;           // seconds into HAPPY NEW YEAR (newyear.hpp); < 0: none
    bool newYear = false;           // 27 December to New Year's Day, or the theme says so
    CatchView catchGame;            // the catching game, at Christmas
    bool saverConnected = true;     // still connected: a cup wakes it
    bool abandoned = false;         // the last brew was ended for lack of anyone
    std::string hint;               // the key for what comes next; empty when none is needed
    bool touch = false;             // a touchscreen is on: a tap does what Enter does

    // The quiet screen (the default) is the numbers; verbose (v) has every
    // word: what to do, the facts beside the clock, every message.
    bool verbose = false;
    KeyCue cue; // the quiet footer's key for what comes next

    // Before each brew: which size, chosen with the arrows.
    struct Size
    {
        double waterG;
        double doseMinG;
        double doseMaxG;
        std::string blurb;    // in the guide: what it amounts to, "one big mug"
        bool byRatio = false; // RATIO: the water follows the coffee (gina/recipe.hpp)
    };
    bool choosingSize = false;
    bool firstScreen = false; // nothing comes before this screen: Esc has nowhere to go
    std::vector<Size> sizes;
    int sizeIndex = 0;
    double sizeScroll = -1.0; // where the list has rolled to; < 0: at sizeIndex
    // At Christmas snow settles on the sizes while the list stands still, and
    // falls off when an arrow moves it.
    double sizeStillS = 0.0;   // how long the list has stood still; 0 while it moves
    int shakenIndex = -1;      // where it stood before an arrow moved it; -1: nowhere
    double shakenStoodS = 0.0; // how long it had stood there
    double shakenAgoS = 0.0;   // seconds since that arrow
    // At New Year an arrow that moves a list sets off fireworks over it.
    double pickedAgoS = 1e9; // seconds since an arrow last moved the sizes or who's brewing
    int picks = 0;           // how many it has, so each move is a show of its own

    // First of all: who is brewing. "Barista" is the numbers; "Wife" is the
    // guide, which says what to do at every step.
    bool choosingMode = false;
    int modeIndex = 0;        // 0 Barista, 1 Wife
    double modeScroll = -1.0; // as sizeScroll
    bool wife = false;        // the guide is on: bigger words everywhere
    std::string card;         // a guide card before the brew; empty: none
    int cardNumber = 0;       // 1-based, of cardCount
    int cardCount = 0;
    std::string guide; // the guide's line on the brew screen

    // Above coffee and the timer: which of them (docs: the timer mode).
    bool choosingActivity = false;
    int activityIndex = 0;        // 0 coffee, 1 the timer, 2 baking, 3 music, 4 the scale
    double activityScroll = -1.0; // as sizeScroll
    bool scale = false;           // SCALE: the weight, nothing else
    // The timer mode, or baking: no scale in the top bar, and this word.
    bool timerMode = false;
    std::string kitchenTitle = "TIMER"; // TIMER, BAKING or MUSIC
    // Baking (docs: the baking mode).
    bool bakingList = false;    // WHAT ARE WE BAKING?: SOURDOUGH or PIZZA
    int bakingIndex = 0;        // BAKING_SOURDOUGH, BAKING_PIZZA or BAKING_DOUGHS
    double bakingScroll = -1.0; // as sizeScroll
    // DOUGHS, inside WHAT ARE WE BAKING?: the iPhone app's doughs, by where
    // they are (kitchen/doughs.hpp). 0: the recipes are up; 1: the list of
    // the doughs; 2: one of them, with its graph.
    int phoneLevel = 0;
    kitchen::Doughs phoneDoughs;
    bool phoneKnown = false;   // false: asked, no answer yet
    int phoneIndex = 0;        // which of phoneDoughs.all
    double phoneScroll = -1.0; // as sizeScroll
    bool sourdough = false;     // the recipe and its steps
    int doughIndex = 0;         // 0 FLOUR, 1 WATER, then 2 + kitchen::BakeStep
    double doughScroll = -1.0;
    kitchen::Bake bake;
    // PIZZA (docs: the pizza mode): the recipe and the lines that set it.
    bool pizza = false;
    int pizzaIndex = 0; // which of kitchen::pizzaLines(): 0 BALLS ... 3 RISING, then its shares
    double pizzaScroll = -1.0;
    kitchen::Pizza pizzaDough;
    // A recipe's number that changes where it stands (BALLS from 3 to 1)
    // keeps the snow over what is still a top, throws off the snow over
    // what is gone, and starts bare where a top is new. For that: the
    // numbers as they stood before each change, the latest first.
    struct NumbersWere
    {
        kitchen::Bake bake;
        kitchen::Pizza pizza;
        double agoS = 0.0; // seconds since they changed
    };
    std::vector<NumbersWere> numbersWere;
    // MUSIC (docs/superpowers/specs/2026-12-20-music-design.md).
    bool musicList = false; // WHAT ARE WE PLAYING?: the favorites, then STOP
    std::vector<kitchen::Favorite> favorites;
    bool musicLooking = false; // the speakers asked, no answer yet
    std::string musicProblem;  // why there's no list; empty when there is one
    int musicIndex = 0;        // 0 ... favorites.size(); the last is STOP
    double musicScroll = -1.0;
    bool timerList = false; // running, then recent, then the steps
    int timerIndex = 0;
    double timerScroll = -1.0;
    std::vector<kitchen::Timer> timers; // running, soonest first; the top bar's too
    std::vector<kitchen::RecentTimer> recents;
    std::optional<kitchen::Stopwatch> stopwatch; // counting up, if one runs
    std::string stopwatchSince;                  // when it started, "09:12"
    int newMinutes = 25;                         // NEW TIMER's time, as the arrows left it
    bool newMuted = false;                       // and whether m made it a muted one
    double wallNow = 0.0;                        // Unix seconds, for the countdowns
    // The top bar's weather, "5° · overcast"; empty: none (docs/superpowers/
    // specs/2026-12-20-weather-design.md).
    std::string weather;
    // The proofing box's temperature there, "proof 26.9°", and whether it is
    // something to see to; empty: none (docs/superpowers/
    // specs/2026-12-26-proofing-box-design.md).
    std::string proofing;
    bool proofingWrong = false;
    // A timer that has ended, over everything until a key puts it away.
    bool showDone = false;
    kitchen::TimerDone done;
    std::string doneStarted; // "14:05"
    std::string saverTimers; // the screensaver's line: the countdowns

    // The sheen and the swirl on the quiet screen while the clock runs.
    bool animate = false;
    double animT = 0.0; // seconds, for the sheen
    double swirl = 0.0; // the swirl's phase, faster as the water goes in faster

    std::string message; // the last command's answer
    bool messageIsError = false;
    bool messageAnswersCommand = false; // typed, so the quiet screen shows it too
    bool commandActive = false;
    std::string command; // the line being typed, with its "/"
};

std::vector<std::string> render(const View &_v);

} // namespace gina
