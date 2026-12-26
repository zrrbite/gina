#pragma once

/*
 * The console's settings, and their file: one "key = value" per line.
 *
 * Keys as the file and /set spell them:
 *   auto-start       on | off      start the clock on the first water
 *   start-threshold  grams         how much water counts as the first
 *   dose-min         grams         \  the accepted coffee dose
 *   dose-max         grams         /  (a free brew; a profile has its own)
 *   water            grams         a free brew's target
 *   tolerance        grams         green within this either side of a target
 *   calibration      device | n    counts per kg: the Gina's own, or local
 *   profile          none | name   the profile to start with
 *   saver-after      minutes       the screensaver after this long unused; 0 never
 *   saver-disconnect on | off      let go of the Gina in the screensaver too
 *                                  (saves her battery; then only a tap wakes it)
 *   sleep-after      minutes       screen off after this long unused; 0 never
 *   theme            seasonal | christmas | new-year | none   what every
 *                                  screen dresses for: the season the
 *                                  calendar says (Christmas, a rocket now
 *                                  and then from the 20th, and at New Year
 *                                  Christmas with fireworks), one chosen,
 *                                  or none (the screensaver is
 *                                  the clock all year). An old file's
 *                                  saver = seasonal | clock reads as it
 *   guide            on | off      ask "Barista or Wife" before each brew, and
 *                                  guide the Wife through it (off: straight to
 *                                  the sizes)
 *   backlight        auto | none | path   what to switch off: auto is the
 *                                  single entry under /sys/class/backlight
 *   pour-goal        m:ss-m:ss | off   the window to have all the water in,
 *                                  for fireworks, whatever the brew's size. One
 *                                  time alone is a window of 15 s from it: that
 *                                  is how files from before the window read. They
 *                                  also have a pour-margin, which is ignored
 *   finish-goal      m:ss-m:ss | off   the window to finish the brew in
 *   scale            none | id     the scale to connect to: its Bluetooth address,
 *                                  or on a Mac the identifier the Mac gave it.
 *                                  Set by picking one on the "which scale?" screen
 *   scale-name       none | name   what that scale calls itself ("GINA1379")
 *   ntfy             none | topic  the ntfy.sh topic a timer's push goes to:
 *                                  letters, digits, - and _, up to 64
 *   sonos            none | all | names   the Sonos speakers that chime when
 *                                  a timer ends, as Sonos names them, a comma
 *                                  between ("Kitchen, Living Room")
 *   voice            da | en       the voice an alarm is spoken in when its
 *                                  timer doesn't say (dk or en) and its
 *                                  message doesn't tell; English by default
 *                                  (dk is taken for da)
 *   weather          none | town   the town the top bar's weather is for, as
 *                                  Open-Meteo's place search knows it, or
 *                                  lat,lon; up to 64
 *   proofing         none | host[:port]   the computer that serves the proofing
 *                                  box's temperature, for the top bar; port
 *                                  8081 unless it says; up to 64
 */

#include "gina/pourgoal.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace gina
{

// What the screens dress for (the theme key).
enum class Theme
{
    Seasonal, // what the calendar says
    Christmas,
    NewYear,
    None
};

// The theme _step along from _t, round and round: the settings screen's
// arrows.
Theme nextTheme(Theme _t, int _step);

struct Settings
{
    bool autoStart = true;
    double startThresholdG = 2.0;
    double doseMinG = 15.0;
    double doseMaxG = 16.0;
    double waterG = 250.0;
    double toleranceG = 2.0;
    uint32_t countsPerKg = 0; // 0: use the Gina's own factor
    std::string profile;      // empty: a free brew
    double saverAfterMin = 2.0;
    bool saverDisconnect = true;
    bool guide = false; // the Barista-or-Wife first screen and its guide
    Theme theme = Theme::Seasonal;
    double sleepAfterMin = 5.0;
    std::string backlight = "auto";
    PourWindow pour{105.0, 120.0}; // 1:45-2:00; 0 and 0 are off
    double finishFromS = 180.0;    // 3:00-3:15; 0 and 0 are off
    double finishToS = 195.0;
    std::string scale;        // empty: none chosen yet
    std::string scaleName;    // for the screen; the link goes by the id
    std::string ntfy;         // empty: no push when a timer ends
    std::string sonos;        // empty: no chime on the speakers when one does
    std::string voice = "en"; // "en" or "da"
    std::string weather;      // empty: no weather in the top bar
    std::string proofing;     // empty: no proofing box in the top bar
};

const std::vector<std::string> &settingKeys();

// The value of one key as the file spells it.
std::string settingValue(const Settings &_s, const std::string &_key);

// Set one key from text. On failure returns false, leaves _s unchanged and
// says why in _error.
bool setSetting(Settings &_s, const std::string &_key, const std::string &_value,
                std::string &_error);

std::string formatSettings(const Settings &_s);

// Unknown keys and bad values are skipped, each reported in _errors if given;
// everything else still applies. A broken line must not lose the rest.
Settings parseSettings(const std::string &_text, std::vector<std::string> *_errors = nullptr);

} // namespace gina
