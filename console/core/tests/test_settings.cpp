/*
 * The settings file and /set.
 */

#include "check.hpp"
#include "gina/settings.hpp"

#include <algorithm>
#include <string>
#include <vector>

using gina::Settings;

static void testDefaultsAreTheOneRecipe()
{
    const Settings s;
    CHECK(s.autoStart);
    CHECK(s.doseMinG == 15.0 && s.doseMaxG == 16.0 && s.waterG == 250.0);
    CHECK(s.countsPerKg == 0);
    CHECK(s.profile.empty());
}

static void testTheFileRoundTrips()
{
    Settings s;
    s.autoStart = false;
    s.toleranceG = 3.5;
    s.countsPerKg = 21900;
    s.profile = "Pour-over";
    const Settings back = gina::parseSettings(gina::formatSettings(s));
    CHECK(!back.autoStart);
    CHECK(back.toleranceG == 3.5);
    CHECK(back.countsPerKg == 21900);
    CHECK(back.profile == "Pour-over");
}

static void testEveryKeyIsInTheFile()
{
    const std::string text = gina::formatSettings(Settings());
    for (const std::string &k : gina::settingKeys())
    {
        CHECK(text.find(k + " = ") != std::string::npos);
    }
    CHECK(gina::settingKeys().size() == 23);
}

static void testSetAcceptsGoodValues()
{
    Settings s;
    std::string err;
    CHECK(gina::setSetting(s, "auto-start", "off", err));
    CHECK(!s.autoStart);
    CHECK(gina::setSetting(s, "auto-start", "on", err));
    CHECK(s.autoStart);
    CHECK(gina::setSetting(s, "water", "260", err));
    CHECK(s.waterG == 260.0);
    CHECK(gina::setSetting(s, "calibration", "21900", err));
    CHECK(s.countsPerKg == 21900);
    CHECK(gina::setSetting(s, "calibration", "device", err));
    CHECK(s.countsPerKg == 0);
    CHECK(gina::setSetting(s, "profile", "Full immersion", err));
    CHECK(s.profile == "Full immersion");
    CHECK(gina::setSetting(s, "profile", "none", err));
    CHECK(s.profile.empty());
}

static void testTheScreenTimeoutSettings()
{
    Settings s;
    CHECK(s.sleepAfterMin == 5.0 && s.backlight == "auto");
    std::string err;
    CHECK(gina::setSetting(s, "sleep-after", "0", err)); // never
    CHECK(s.sleepAfterMin == 0.0);
    CHECK(gina::setSetting(s, "sleep-after", "1.5", err));
    CHECK(s.sleepAfterMin == 1.5);
    CHECK(!gina::setSetting(s, "sleep-after", "-1", err));
    CHECK(!gina::setSetting(s, "sleep-after", "soon", err));
    CHECK(gina::setSetting(s, "backlight", "none", err));
    CHECK(s.backlight == "none");
    CHECK(gina::setSetting(s, "backlight", "/sys/class/backlight/rpi_backlight", err));
    CHECK(s.backlight == "/sys/class/backlight/rpi_backlight");
    CHECK(gina::setSetting(s, "backlight", "auto", err));
    CHECK(!gina::setSetting(s, "backlight", "bright", err)); // not a path
    CHECK(gina::settingValue(s, "sleep-after") == "1.5");
    CHECK(gina::settingValue(s, "backlight") == "auto");
}

static void testThePourGoal()
{
    Settings s;
    CHECK(s.pour.fromS == 105.0 && s.pour.toS == 120.0);
    CHECK(gina::settingValue(s, "pour-goal") == "1:45-2:00");
    std::string err;
    CHECK(gina::setSetting(s, "pour-goal", "2:10-2:30", err));
    CHECK(s.pour.fromS == 130.0 && s.pour.toS == 150.0);
    CHECK(gina::setSetting(s, "pour-goal", "95", err)); // one time, in plain seconds
    CHECK(gina::settingValue(s, "pour-goal") == "1:35-1:50");
    CHECK(gina::setSetting(s, "pour-goal", "off", err));
    CHECK(!s.pour.on() && gina::settingValue(s, "pour-goal") == "off");
    CHECK(!gina::setSetting(s, "pour-goal", "soon", err));
    CHECK(!gina::setSetting(s, "pour-goal", "1:75", err));      // not a time
    CHECK(!gina::setSetting(s, "pour-goal", "2:00-1:45", err)); // backwards
}

// A file from when the goal was one time with a margin.
static void testAnOldPourGoalBecomesTheWindow()
{
    std::vector<std::string> errors;
    const Settings s = gina::parseSettings("pour-goal = 1:45\npour-margin = 5\n", &errors);
    CHECK(errors.empty());
    CHECK(gina::settingValue(s, "pour-goal") == "1:45-2:00");
    CHECK(gina::formatSettings(s).find("pour-margin") == std::string::npos);
}

static void testTheSaverSetting()
{
    Settings s;
    CHECK(s.saverAfterMin == 2.0 && s.sleepAfterMin == 5.0);
    std::string err;
    CHECK(gina::setSetting(s, "saver-after", "1", err));
    CHECK(s.saverAfterMin == 1.0 && gina::settingValue(s, "saver-after") == "1");
    CHECK(gina::setSetting(s, "saver-after", "0", err));
    CHECK(!gina::setSetting(s, "saver-after", "-2", err));
}

static void testTheSaverCanLetGoOfTheGina()
{
    Settings s;
    CHECK(s.saverDisconnect && gina::settingValue(s, "saver-disconnect") == "on");
    std::string err;
    CHECK(gina::setSetting(s, "saver-disconnect", "off", err));
    CHECK(!s.saverDisconnect && gina::settingValue(s, "saver-disconnect") == "off");
    CHECK(!gina::setSetting(s, "saver-disconnect", "sometimes", err));
}

static void testTheFinishWindow()
{
    Settings s;
    CHECK(gina::settingValue(s, "finish-goal") == "3:00-3:15");
    std::string err;
    CHECK(gina::setSetting(s, "finish-goal", "2:50-3:20", err));
    CHECK(s.finishFromS == 170.0 && s.finishToS == 200.0);
    CHECK(gina::setSetting(s, "finish-goal", "off", err));
    CHECK(gina::settingValue(s, "finish-goal") == "off");
    CHECK(!gina::setSetting(s, "finish-goal", "3:15-3:00", err)); // backwards
    CHECK(!gina::setSetting(s, "finish-goal", "3:00", err));      // one end only
    CHECK(!gina::setSetting(s, "finish-goal", "soon-later", err));
}

static void testSetRejectsBadValuesAndChangesNothing()
{
    Settings s;
    std::string err;
    CHECK(!gina::setSetting(s, "auto-start", "maybe", err));
    CHECK(s.autoStart && !err.empty());
    err.clear();
    CHECK(!gina::setSetting(s, "water", "lots", err));
    CHECK(s.waterG == 250.0 && !err.empty());
    err.clear();
    CHECK(!gina::setSetting(s, "tolerance", "-1", err));
    CHECK(s.toleranceG == 2.0 && !err.empty());
    err.clear();
    CHECK(!gina::setSetting(s, "dose-min", "17", err)); // above dose-max
    CHECK(s.doseMinG == 15.0 && !err.empty());
    err.clear();
    CHECK(!gina::setSetting(s, "colour", "blue", err));
    CHECK(!err.empty());
}

static void testABrokenLineDoesNotLoseTheRest()
{
    std::vector<std::string> errors;
    const Settings s = gina::parseSettings("# a comment\n"
                                           "\n"
                                           "auto-start = off\n"
                                           "sparkle = yes\n"
                                           "water = lots\n"
                                           "tolerance = 1.5\n",
                                           &errors);
    CHECK(!s.autoStart);
    CHECK(s.toleranceG == 1.5);
    CHECK(s.waterG == 250.0);
    CHECK(errors.size() == 2);
}

static void testValuesReadBackAsTheFileSpellsThem()
{
    Settings s;
    CHECK(gina::settingValue(s, "auto-start") == "on");
    CHECK(gina::settingValue(s, "calibration") == "device");
    CHECK(gina::settingValue(s, "profile") == "none");
    CHECK(gina::settingValue(s, "water") == "250");
    s.toleranceG = 2.5;
    CHECK(gina::settingValue(s, "tolerance") == "2.5");
}

// The Barista-or-Wife first screen, and the guide behind it, are there but
// switched off until someone wants them.
static void testTheGuideIsOffUntilAskedFor()
{
    Settings s;
    CHECK(!s.guide && gina::settingValue(s, "guide") == "off");
    std::string err;
    CHECK(gina::setSetting(s, "guide", "on", err));
    CHECK(s.guide && gina::settingValue(s, "guide") == "on");
    CHECK(!gina::setSetting(s, "guide", "maybe", err));
    const auto &keys = gina::settingKeys();
    CHECK(std::find(keys.begin(), keys.end(), "guide") != keys.end());
}

// Every screen dresses for the season the calendar says, or for the one
// chosen, or for none: then the screensaver is the clock all year.
static void testTheThemeFollowsTheCalendarOrIsChosen()
{
    using gina::Theme;
    Settings s;
    CHECK(s.theme == Theme::Seasonal && gina::settingValue(s, "theme") == "seasonal");
    std::string err;
    CHECK(gina::setSetting(s, "theme", "new-year", err));
    CHECK(s.theme == Theme::NewYear && gina::settingValue(s, "theme") == "new-year");
    CHECK(gina::setSetting(s, "theme", "Christmas", err));
    CHECK(s.theme == Theme::Christmas && gina::settingValue(s, "theme") == "christmas");
    CHECK(gina::setSetting(s, "theme", "none", err));
    CHECK(s.theme == Theme::None && gina::settingValue(s, "theme") == "none");
    CHECK(!gina::setSetting(s, "theme", "easter", err));
    CHECK(s.theme == Theme::None);
    const auto &keys = gina::settingKeys();
    CHECK(std::find(keys.begin(), keys.end(), "theme") != keys.end());
}

// The settings screen steps through the themes with the arrows, round and
// round.
static void testTheThemesGoRound()
{
    using gina::Theme;
    Theme t = Theme::Seasonal;
    std::vector<Theme> seen;
    for (int i = 0; i < 4; ++i)
    {
        t = gina::nextTheme(t, 1);
        seen.push_back(t);
    }
    CHECK((seen ==
           std::vector<Theme>{Theme::Christmas, Theme::NewYear, Theme::None, Theme::Seasonal}));
    CHECK(gina::nextTheme(Theme::Seasonal, -1) == Theme::None);
    CHECK(gina::nextTheme(Theme::NewYear, -1) == Theme::Christmas);
}

// A file from before the theme says saver = seasonal or saver = clock; it
// reads as the theme, and is saved as one.
static void testAnOldSaverLineIsTheTheme()
{
    std::vector<std::string> errors;
    CHECK(gina::parseSettings("saver = clock\n", &errors).theme == gina::Theme::None);
    CHECK(gina::parseSettings("saver = seasonal\n", &errors).theme == gina::Theme::Seasonal);
    CHECK(errors.empty());
    const std::string text = gina::formatSettings(gina::parseSettings("saver = clock\n"));
    CHECK(text.find("theme = none") != std::string::npos);
    CHECK(text.find("saver =") == std::string::npos);
    const auto &keys = gina::settingKeys();
    CHECK(std::find(keys.begin(), keys.end(), "saver") == keys.end());
}

// The ntfy.sh topic a timer's push goes to: none until one is set, and only
// letters, digits, - and _, so it is safe in a URL and in curl's arguments.
static void testTheNtfyTopicIsASetting()
{
    gina::Settings s;
    std::string err;
    CHECK(s.ntfy.empty() && gina::settingValue(s, "ntfy") == "none");
    CHECK(gina::setSetting(s, "ntfy", " gina-Dough_7 ", err));
    CHECK(s.ntfy == "gina-Dough_7");
    CHECK(gina::parseSettings(gina::formatSettings(s)).ntfy == "gina-Dough_7");
    for (const char *bad : {"a b", "a/b", "a#b", "$(x)", "a?b=c"})
    {
        err.clear();
        CHECK(!gina::setSetting(s, "ntfy", bad, err));
        CHECK(!err.empty());
    }
    CHECK(!gina::setSetting(s, "ntfy", std::string(65, 'a'), err));
    CHECK(gina::setSetting(s, "ntfy", std::string(64, 'a'), err));
    CHECK(gina::setSetting(s, "ntfy", "none", err));
    CHECK(s.ntfy.empty());
}

// The Sonos speakers that chime when a timer ends, by the names Sonos gives
// them, or all: none until set. One line of the file, so not a newline.
static void testTheSonosSpeakersAreASetting()
{
    gina::Settings s;
    std::string err;
    CHECK(s.sonos.empty() && gina::settingValue(s, "sonos") == "none");
    CHECK(gina::setSetting(s, "sonos", " Kitchen, Living Room ", err));
    CHECK(s.sonos == "Kitchen, Living Room");
    CHECK(gina::settingValue(s, "sonos") == "Kitchen, Living Room");
    CHECK(gina::parseSettings(gina::formatSettings(s)).sonos == "Kitchen, Living Room");
    CHECK(gina::setSetting(s, "sonos", "K\xC3\xB8kken", err)); // Danish names too
    CHECK(gina::setSetting(s, "sonos", "all", err));
    CHECK(s.sonos == "all");
    err.clear();
    CHECK(!gina::setSetting(s, "sonos", "Kitchen\nntfy = x", err));
    CHECK(!err.empty());
    CHECK(s.sonos == "all");
    CHECK(!gina::setSetting(s, "sonos", std::string(129, 'a'), err));
    CHECK(gina::setSetting(s, "sonos", std::string(128, 'a'), err));
    CHECK(gina::setSetting(s, "sonos", "none", err));
    CHECK(s.sonos.empty());
}

// Which scale to connect to: none until one is picked on the "which scale?"
// screen, then its id (an address, or the Mac's identifier) and its name.
static void testTheChosenScaleIsASetting()
{
    gina::Settings s;
    std::string err;
    CHECK(s.scale.empty() && gina::settingValue(s, "scale") == "none");
    CHECK(gina::settingValue(s, "scale-name") == "none");
    CHECK(gina::setSetting(s, "scale", " AA:BB:CC:DD:EE:FF ", err));
    CHECK(s.scale == "AA:BB:CC:DD:EE:FF");
    CHECK(gina::setSetting(s, "scale-name", "GINA1379", err));
    CHECK(s.scaleName == "GINA1379");
    const gina::Settings back = gina::parseSettings(gina::formatSettings(s));
    CHECK(back.scale == "AA:BB:CC:DD:EE:FF" && back.scaleName == "GINA1379");
    CHECK(gina::setSetting(s, "scale", "none", err));
    CHECK(s.scale.empty());
    CHECK(gina::setSetting(s, "scale-name", "none", err));
    CHECK(s.scaleName.empty());
}

// The voice an alarm is spoken in when nothing else says: English unless
// set, or Danish.
static void testTheDefaultVoiceIsASetting()
{
    gina::Settings s;
    std::string err;
    // Martin: "default alarm message is english" ("Foccacia" was said in
    // Danish).
    CHECK(s.voice == "en" && gina::settingValue(s, "voice") == "en");
    CHECK(gina::setSetting(s, "voice", "DA", err) && s.voice == "da");
    CHECK(gina::parseSettings(gina::formatSettings(s)).voice == "da");
    CHECK(!gina::setSetting(s, "voice", "de", err) && !err.empty() && s.voice == "da");
    CHECK(gina::setSetting(s, "voice", "en", err) && s.voice == "en");
    // dk, as a timer says it, is da too (the review: refused before).
    CHECK(gina::setSetting(s, "voice", "en", err) && gina::setSetting(s, "voice", "DK", err) &&
          s.voice == "da");
}

// The town the top bar's weather is for, as Open-Meteo's place search knows
// it, or lat,lon: none until set. One line of the file, so not a newline.
static void testTheWeatherIsForATown()
{
    gina::Settings s;
    std::string err;
    CHECK(s.weather.empty() && gina::settingValue(s, "weather") == "none");
    CHECK(gina::setSetting(s, "weather", " Odense ", err));
    CHECK(s.weather == "Odense");
    CHECK(gina::settingValue(s, "weather") == "Odense");
    CHECK(gina::parseSettings(gina::formatSettings(s)).weather == "Odense");
    CHECK(gina::setSetting(s, "weather", "N\xC3\xB8rre Snede", err)); // Danish names too
    CHECK(gina::setSetting(s, "weather", "55.40,10.39", err));
    CHECK(gina::parseSettings(gina::formatSettings(s)).weather == "55.40,10.39");
    err.clear();
    CHECK(!gina::setSetting(s, "weather", "Odense\nsonos = all", err));
    CHECK(!err.empty());
    CHECK(s.weather == "55.40,10.39");
    CHECK(!gina::setSetting(s, "weather", std::string(65, 'a'), err));
    CHECK(gina::setSetting(s, "weather", std::string(64, 'a'), err));
    CHECK(gina::setSetting(s, "weather", "none", err));
    CHECK(s.weather.empty());
}

// The computer the proofing box's temperature comes from: a name or an
// address, and maybe a port.
static void testTheProofingBoxIsOnAComputer()
{
    gina::Settings s;
    std::string err;
    CHECK(s.proofing.empty() && gina::settingValue(s, "proofing") == "none");
    for (const char *good : {"kitchen-mac.local", "localhost", "192.0.2.7:9000", "pi:8081"})
    {
        CHECK(gina::setSetting(s, "proofing", good, err));
        CHECK(s.proofing == good);
        CHECK(gina::parseSettings(gina::formatSettings(s)).proofing == good);
    }
    for (const char *bad : {"http://pi", "pi/x", "pi:", "pi:0", "pi:65536", "pi:123456", "pi:x",
                            ":8081", "-pi", "a b", "a@b", "pi\nsonos = all"})
    {
        err.clear();
        CHECK(!gina::setSetting(s, "proofing", bad, err));
        CHECK(!err.empty());
        CHECK(s.proofing == "pi:8081");
    }
    CHECK(!gina::setSetting(s, "proofing", std::string(65, 'a'), err));
    CHECK(gina::setSetting(s, "proofing", "none", err));
    CHECK(s.proofing.empty());
}

int main()
{
    testTheProofingBoxIsOnAComputer();
    testTheWeatherIsForATown();
    testTheChosenScaleIsASetting();
    testTheNtfyTopicIsASetting();
    testTheSonosSpeakersAreASetting();
    testTheThemeFollowsTheCalendarOrIsChosen();
    testTheThemesGoRound();
    testAnOldSaverLineIsTheTheme();
    testTheGuideIsOffUntilAskedFor();
    testDefaultsAreTheOneRecipe();
    testTheFileRoundTrips();
    testEveryKeyIsInTheFile();
    testSetAcceptsGoodValues();
    testTheScreenTimeoutSettings();
    testThePourGoal();
    testAnOldPourGoalBecomesTheWindow();
    testTheFinishWindow();
    testTheSaverSetting();
    testTheSaverCanLetGoOfTheGina();
    testSetRejectsBadValuesAndChangesNothing();
    testABrokenLineDoesNotLoseTheRest();
    testValuesReadBackAsTheFileSpellsThem();
    testTheDefaultVoiceIsASetting();
    return ginatest::summary("settings");
}
