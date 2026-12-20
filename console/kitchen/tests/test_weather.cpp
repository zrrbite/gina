/*
 * The weather in the top bar: what tools/weather.py says, the words for
 * it, and when to ask (docs/superpowers/specs/2026-12-20-weather-design.md).
 */

#include "check.hpp"
#include "kitchen/weather.hpp"

static void testTheScriptsLine()
{
    const auto w = kitchen::parseWeather("4.9\t3\t0\n");
    CHECK(w.has_value() && w->celsius == 4.9 && w->code == 3 && !w->day);
    const auto cold = kitchen::parseWeather("-12\t71\t1");
    CHECK(cold.has_value() && cold->celsius == -12.0 && cold->code == 71 && cold->day);
}

static void testAnythingElseIsNoWeather()
{
    for (const char *out :
         {"", "\n", "4.9\t3", "x\t3\t0", "4.9\tx\t0", "4.9\t3\tx", "nan\t3\t0", "inf\t3\t0",
          "200\t3\t0", "-71\t3\t0", "no place called Skagenx\n", "4.9\t3\t0\textra", "4.9 3 0"})
    {
        CHECK(!kitchen::parseWeather(out).has_value());
    }
}

// The script's second line: where it found, for the console to say.
static void testThePlaceItFound()
{
    CHECK(kitchen::weatherPlace("4.9\t3\t0\nOdense, South Denmark, Denmark\n") ==
          "Odense, South Denmark, Denmark");
    CHECK(kitchen::weatherPlace("4.9\t3\t0\n55.40,10.39") == "55.40,10.39");
    CHECK(kitchen::weatherPlace("4.9\t3\t0\nN\xC3\xB8rre Snede\n") == "N\xC3\xB8rre Snede");
    CHECK(kitchen::weatherPlace("4.9\t3\t0\nOdense\tFyn\r\n") == "Odense Fyn"); // no tabs
    CHECK(kitchen::weatherPlace("4.9\t3\t0\n").empty());
    CHECK(kitchen::weatherPlace("4.9\t3\t0").empty());
    CHECK(kitchen::weatherPlace("").empty());
}

static void testTheWords()
{
    CHECK(kitchen::weatherWords(0, true) == "sunny");
    CHECK(kitchen::weatherWords(0, false) == "clear");
    CHECK(kitchen::weatherWords(1, true) == "mostly sunny");
    CHECK(kitchen::weatherWords(1, false) == "mostly clear");
    CHECK(kitchen::weatherWords(2, true) == "partly cloudy");
    CHECK(kitchen::weatherWords(3, false) == "overcast");
    CHECK(kitchen::weatherWords(45, true) == "fog");
    CHECK(kitchen::weatherWords(48, true) == "freezing fog");
    CHECK(kitchen::weatherWords(51, true) == "light drizzle");
    CHECK(kitchen::weatherWords(53, true) == "drizzle");
    CHECK(kitchen::weatherWords(56, true) == "freezing drizzle");
    CHECK(kitchen::weatherWords(61, true) == "light rain");
    CHECK(kitchen::weatherWords(63, true) == "rain");
    CHECK(kitchen::weatherWords(65, true) == "heavy rain");
    CHECK(kitchen::weatherWords(66, true) == "freezing rain");
    CHECK(kitchen::weatherWords(71, true) == "light snow");
    CHECK(kitchen::weatherWords(73, true) == "snow");
    CHECK(kitchen::weatherWords(75, true) == "heavy snow");
    CHECK(kitchen::weatherWords(77, true) == "snow grains");
    CHECK(kitchen::weatherWords(80, true) == "showers");
    CHECK(kitchen::weatherWords(82, true) == "heavy showers");
    CHECK(kitchen::weatherWords(85, true) == "snow showers");
    CHECK(kitchen::weatherWords(95, true) == "thunder");
    CHECK(kitchen::weatherWords(96, true) == "thunder and hail");
    CHECK(kitchen::weatherWords(99, false) == "thunder and hail");
    for (int unknown : {-1, 4, 5, 50, 100})
    {
        CHECK(kitchen::weatherWords(unknown, true).empty());
    }
}

static void testTheText()
{
    CHECK(kitchen::weatherText({4.9, 3, false}) == "5\xC2\xB0 \xC2\xB7 overcast");
    CHECK(kitchen::weatherText({-0.4, 0, false}) == "0\xC2\xB0 \xC2\xB7 clear"); // never -0
    CHECK(kitchen::weatherText({-0.5, 71, true}) == "-1\xC2\xB0 \xC2\xB7 light snow");
    CHECK(kitchen::weatherText({0.5, 0, true}) == "1\xC2\xB0 \xC2\xB7 sunny");
    CHECK(kitchen::weatherText({12.0, 5, true}) == "12\xC2\xB0"); // a code without words
}

static void testItAsksAtTheStartThenEveryFifteenMinutes()
{
    kitchen::WeatherSchedule s;
    CHECK(s.due(0.0));
    CHECK(!s.fresh(0.0));
    s.asked(0.0);
    CHECK(!s.due(0.0));
    CHECK(!s.due(5000.0)); // one at a time: not again while it's out
    s.answered(10.0, true);
    CHECK(s.fresh(10.0));
    CHECK(!s.due(909.0));
    CHECK(s.due(910.0));
    CHECK(s.fresh(3609.0));
    CHECK(!s.fresh(3610.0)); // an hour old: gone
}

static void testAFailureTriesAgainSooner()
{
    kitchen::WeatherSchedule s;
    s.asked(0.0);
    s.answered(10.0, true);
    s.asked(910.0);
    s.answered(920.0, false);
    CHECK(!s.due(1219.0));
    CHECK(s.due(1220.0));
    CHECK(s.fresh(3609.0)); // the last good reading still counts
    CHECK(!s.fresh(3610.0));
}

static void testANewPlaceAsksAtOnce()
{
    kitchen::WeatherSchedule s;
    s.asked(0.0);
    s.answered(10.0, true);
    s.asked(910.0); // out, for the old place
    s.reset();
    CHECK(s.due(911.0));
    CHECK(!s.fresh(911.0));
}

int main()
{
    testTheScriptsLine();
    testAnythingElseIsNoWeather();
    testThePlaceItFound();
    testTheWords();
    testTheText();
    testItAsksAtTheStartThenEveryFifteenMinutes();
    testAFailureTriesAgainSooner();
    testANewPlaceAsksAtOnce();
    return ginatest::summary("weather");
}
