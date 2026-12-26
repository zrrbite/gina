#pragma once

/*
 * The weather in the top bar (docs/superpowers/specs/2026-12-20-weather-design.md).
 * tools/weather.py asks Open-Meteo; this reads what it says, words it for
 * the screen, and says when to ask again, so all of it can be tested.
 */

#include "kitchen/ask.hpp"

#include <optional>
#include <string>

namespace kitchen
{

// What it's like outside, now.
struct Weather
{
    double celsius = 0.0;
    int code = -1; // WMO's weather code, as Open-Meteo gives it
    bool day = true;
};

// The script's line, "<degrees C>\t<code>\t<1 or 0>": the first line, and
// nothing but those three. Anything else, a temperature that isn't a
// number or one past 70 either side, is none.
std::optional<Weather> parseWeather(const std::string &_out);

// The script's second line, where it found the weather for ("Odense, South
// Denmark, Denmark"), as plain text on one line; "" when it has none.
std::string weatherPlace(const std::string &_out);

// The code in a word or two, lower case: "overcast", "light rain". Clear
// skies are "sunny" by day and "clear" by night. "" for a code it doesn't
// know.
std::string weatherWords(int _code, bool _day);

// The top bar's text: "5° · overcast", whole degrees (never -0), or "5°"
// when the code has no words.
std::string weatherText(const Weather &_w);

// When to ask: every 15 minutes, and 5 minutes after a failure. A reading is
// shown for an hour after it came.
struct WeatherSchedule : AskSchedule
{
    WeatherSchedule() : AskSchedule(900.0, 300.0, 3600.0) {}
};

} // namespace kitchen
