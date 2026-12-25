/*
 * The brew as told to a phone: every value a line, and none for what isn't
 * there yet.
 */

#include "check.hpp"
#include "gina/live.hpp"

using gina::formatLive;
using gina::LiveBrew;
using gina::Phase;
using gina::Zone;

static bool has(const std::string &_text, const std::string &_line)
{
    return ("\n" + _text).find("\n" + _line + "\n") != std::string::npos;
}

static bool hasKey(const std::string &_text, const std::string &_key)
{
    return ("\n" + _text).find("\n" + _key + " ") != std::string::npos;
}

static void testAFreeBrewUnderWay()
{
    LiveBrew b;
    b.phase = Phase::Brewing;
    b.netG = 157.64;
    b.waterG = 142.04;
    b.targetG = 250.0;
    b.doseG = 15.6;
    b.elapsedS = 62.25;
    b.battery = 80;
    b.pour = {105.0, 120.0};
    const std::string t = formatLive(b);
    CHECK(has(t, "phase brewing"));
    CHECK(has(t, "netG 157.6"));
    CHECK(has(t, "waterG 142.0"));
    CHECK(has(t, "targetG 250.0"));
    CHECK(has(t, "doseG 15.6"));
    CHECK(has(t, "zone under"));
    CHECK(has(t, "battery 80"));
    CHECK(has(t, "pourFromS 105.0") && has(t, "pourToS 120.0"));
    CHECK(!hasKey(t, "profile") && !hasKey(t, "step") && !hasKey(t, "now"));
    CHECK(!hasKey(t, "pouredS") && !hasKey(t, "abandoned"));
    CHECK(!hasKey(t, "batteryLow") && !hasKey(t, "batteryOld"));
    b.batteryLow = b.batteryOld = true;
    CHECK(has(formatLive(b), "batteryLow 1") && has(formatLive(b), "batteryOld 1"));
    b.battery = -1;
    CHECK(!hasKey(formatLive(b), "batteryLow") && !hasKey(formatLive(b), "batteryOld"));
}

static void testWhatIsNotKnownHasNoLine()
{
    const std::string t = formatLive(LiveBrew());
    CHECK(has(t, "phase none"));
    CHECK(!hasKey(t, "doseG") && !hasKey(t, "battery") && !hasKey(t, "pourToS"));
}

static void testARecipesStep()
{
    LiveBrew b;
    b.phase = Phase::Done;
    b.zone = Zone::Over;
    b.pouredS = 104.0;
    b.abandoned = true;
    b.profile = "Pour-over";
    b.step = 1;
    b.steps = 5;
    b.now = "Pour to 150 g\nby 1:15";
    const std::string t = formatLive(b);
    CHECK(has(t, "phase done") && has(t, "zone over") && has(t, "abandoned 1"));
    CHECK(has(t, "pouredS 104.0"));
    CHECK(has(t, "profile Pour-over") && has(t, "step 1") && has(t, "steps 5"));
    CHECK(has(t, "now Pour to 150 g by 1:15")); // still one line
    CHECK(!hasKey(t, "then"));
}

int main()
{
    testAFreeBrewUnderWay();
    testWhatIsNotKnownHasNoLine();
    testARecipesStep();
    return ginatest::summary("live");
}
