/*
 * What a phone may ask of the timers, and what is turned away.
 */

#include "check.hpp"
#include "kitchen/inbox.hpp"

using kitchen::parsePhoneRequest;
using kitchen::PhoneRequest;

static void testAStartAndAStop()
{
    const auto start = parsePhoneRequest("start 1200 2200 PIZZA OVEN\n", 1000.0);
    CHECK(start.has_value());
    if (start)
    {
        CHECK(start->kind == PhoneRequest::Start);
        CHECK(start->title == "PIZZA OVEN");
        CHECK(start->lengthS == 1200);
        NEAR(start->endsAt, 2200.0, 1e-9);
    }
    const auto stop = parsePhoneRequest("stop 2200 PIZZA OVEN", 1000.0);
    CHECK(stop && stop->kind == PhoneRequest::Stop && stop->title == "PIZZA OVEN");
    const auto mute = parsePhoneRequest("mute 2200 COIL FOLD 1", 1000.0); // a bake's too
    CHECK(mute && mute->kind == PhoneRequest::Mute && mute->title == "COIL FOLD 1");
    const auto unmute = parsePhoneRequest("unmute 2200 PIZZA", 1000.0);
    CHECK(unmute && unmute->kind == PhoneRequest::Unmute);
    // Sent late: it has run a while already.
    CHECK(parsePhoneRequest("start 1200 1100 PIZZA", 1000.0).has_value());
}

static void testWhatIsTurnedAway()
{
    const char *bad[] = {
        "",
        "hello",
        "start",
        "start 1200",
        "start 1200 2200",
        "start 1200 2200  ",
        "start x 2200 PIZZA",
        "start 0 2200 PIZZA",
        "start 90000 2200 PIZZA",
        "start 1200 900 PIZZA",          // over
        "start 1200 9000 PIZZA",         // further off than it is long
        "start 1200 2200 pizza",         // not as a title is written
        "start 1200 2200 PIZZA: say it", // no messages from the network
        "start 1200 2200 PIZZA [mute]",
        "start 1200 2200 A TITLE MUCH TOO LONG FOR IT",
        "start 1200 2200 COIL FOLD 1", // the bake's own
        "stop 2200 COIL FOLD 1",
        "stop 900 PIZZA",
        "mute 900 PIZZA",
        "stop 999999999 PIZZA",
        "stop PIZZA",
        "rm 1 2 PIZZA",
    };
    for (const char *line : bad)
    {
        if (parsePhoneRequest(line, 1000.0))
        {
            std::printf("  taken: %s\n", line);
        }
        CHECK(!parsePhoneRequest(line, 1000.0));
    }
}

static void testTheTimerMeant()
{
    kitchen::Timers t;
    t.start("PIZZA", 600, 1000.4);
    t.start("PIZZA", 1200, 1000.4);
    const auto r = parsePhoneRequest("stop 2200 PIZZA", 1000.0);
    CHECK(r.has_value());
    if (r)
    {
        CHECK(kitchen::timerMeant(t.all(), *r) == std::optional<std::size_t>(1));
        t.stop(1);
        CHECK(!kitchen::timerMeant(t.all(), *r));
    }
}

int main()
{
    testAStartAndAStop();
    testWhatIsTurnedAway();
    testTheTimerMeant();
    return ginatest::summary("inbox");
}
