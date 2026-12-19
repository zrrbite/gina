/*
 * Which advertisements are scales the console can read, and the list of
 * those in range.
 */

#include "check.hpp"
#include "gina/scales.hpp"

#include <optional>
#include <string>
#include <vector>

using gina::decodeScale;
using gina::FoundScales;
using gina::sameUuid;
using gina::ScaleModel;
using gina::scaleModelFor;
using gina::scaleModelWith;
using gina::ScaleReading;

static const ScaleModel &model(const std::string &_id)
{
    for (const ScaleModel &m : gina::scaleModels())
    {
        if (_id == m.id)
        {
            return m;
        }
    }
    CHECK(false);
    return gina::scaleModels().front();
}

static std::optional<ScaleReading> decode(const std::string &_id, const std::vector<uint8_t> &_b)
{
    return decodeScale(model(_id), _b.data(), _b.size());
}

// Grams for a weight reading of a scale with a fixed factor.
static double grams(const ScaleModel &_m, const ScaleReading &_r)
{
    return (static_cast<double>(_r.value) - gina::ZERO_COUNTS) * 1000.0 / _m.countsPerKg;
}

static const char *const GINA_SERVICE = "91341521-bac2-42d9-bbb3-942f7a10976c";

static void testAGinaIsKnownByItsName()
{
    const auto *m = scaleModelFor("GINA1379", {});
    CHECK(m != nullptr);
    if (m != nullptr)
    {
        CHECK(std::string(m->id) == "gina");
        CHECK(std::string(m->name) == "Goat Story Gina");
    }
    CHECK(scaleModelFor("Gina0042", {}) != nullptr); // whatever the case
}

static void testAGinaIsKnownByItsService()
{
    CHECK(scaleModelFor("", {GINA_SERVICE}) != nullptr);
    CHECK(scaleModelFor("renamed", {"180f", "91341521-BAC2-42D9-BBB3-942F7A10976C"}) != nullptr);
}

static void testAnythingElseIsNotAScale()
{
    CHECK(scaleModelFor("Kitchen speaker", {}) == nullptr);
    CHECK(scaleModelFor("", {}) == nullptr);
    CHECK(scaleModelFor("Regina's phone", {"180f"}) == nullptr); // the name has to start with it
}

static void testUuidsCompareInEitherLengthAndCase()
{
    CHECK(sameUuid("2A9D", "2a9d"));
    CHECK(sameUuid("2a9d", "00002A9D-0000-1000-8000-00805F9B34FB"));
    CHECK(sameUuid("91341522-BAC2-42D9-BBB3-942F7A10976C", "91341522-bac2-42d9-bbb3-942f7a10976c"));
    CHECK(!sameUuid("2a9d", "2a19"));
    CHECK(!sameUuid("2a9d", "00002a9d-0000-1000-8000-00805f9b34fc")); // not the Bluetooth base
    CHECK(!sameUuid("", ""));
}

static void testAStandardWeightScaleIsKnownByItsService()
{
    const auto *m = scaleModelFor("Whatever", {"180f", "181D"});
    CHECK(m != nullptr && std::string(m->id) == "standard");
    // No name of its own: an empty prefix must not make everything a scale.
    CHECK(scaleModelFor("Whatever", {"180f"}) == nullptr);
}

// FFF0 is on half the gadgets ever made, so a Decent Scale goes by its name.
static void testADecentScaleIsKnownByItsNameAlone()
{
    const auto *m = scaleModelFor("Decent Scale", {});
    CHECK(m != nullptr && std::string(m->id) == "decent");
    CHECK(scaleModelFor("Lamp", {"fff0"}) == nullptr);
}

// A saved scale is connected to without an advertisement to go by: what it
// is shows in the characteristics it has.
static void testAConnectedScaleIsKnownByItsWeightCharacteristic()
{
    const auto *g = scaleModelWith({"2a00", "91341522-BAC2-42D9-BBB3-942F7A10976C", "2A19"});
    CHECK(g != nullptr && std::string(g->id) == "gina");
    const auto *d = scaleModelWith({"0000fff4-0000-1000-8000-00805f9b34fb", "36f5"});
    CHECK(d != nullptr && std::string(d->id) == "decent");
    const auto *s = scaleModelWith({"2A9D"});
    CHECK(s != nullptr && std::string(s->id) == "standard");
    CHECK(scaleModelWith({"2a00", "2a19"}) == nullptr);
}

static void testTheGinaSendsCountsAndHasItsOwnFactor()
{
    const auto r = decode("gina", {0x40, 0x69, 0x00, 0x00});
    CHECK(r && r->kind == ScaleReading::Kind::Weight && r->value == 26944);
    CHECK(!decode("gina", {0x40, 0x69, 0x00}));
    CHECK(model("gina").countsPerKg == 0); // read from the scale
    CHECK(std::string(model("gina").calibrationUuid) == "91341523-bac2-42d9-bbb3-942f7a10976c");
    CHECK(model("gina").start.empty());
}

// The packets and their weights are the examples on decentespresso.com/decentscale_api.
static void testADecentScalePacketIsTenthsOfAGram()
{
    const ScaleModel &m = model("decent");
    CHECK(m.countsPerKg == 10000);
    const auto a = decode("decent", {0x03, 0xCE, 0x00, 0x65, 0x00, 0x00, 0xA8});
    CHECK(a && a->kind == ScaleReading::Kind::Weight);
    if (a)
    {
        NEAR(grams(m, *a), 10.1, 1e-9);
    }
    // Firmware 1.2 on: ten bytes, with the time in the middle. Changing (CA) counts too.
    const auto b = decode("decent", {0x03, 0xCA, 0x2B, 0xAC, 0x01, 0x02, 0x07, 0x00, 0x00, 0x4A});
    CHECK(b.has_value());
    if (b)
    {
        NEAR(grams(m, *b), 1118.0, 1e-9);
    }
    // Signed: something lifted off after a tare reads below zero.
    const auto c = decode("decent", {0x03, 0xCE, 0xFF, 0x9C, 0x00, 0x00, 0x00});
    CHECK(c.has_value());
    if (c)
    {
        NEAR(grams(m, *c), -10.0, 1e-9);
    }
    CHECK(!decode("decent", {0x03, 0xCE, 0x00}));                         // too short
    CHECK(!decode("decent", {0x03, 0x0F, 0x01, 0x00, 0x00, 0xFE, 0x00})); // a tare's answer
    CHECK(!decode("decent", {0x04, 0xCE, 0x00, 0x65, 0x00, 0x00, 0xA8})); // not a Decent
}

// The answer to the display command carries the battery; FF is USB power.
static void testADecentScaleReportsItsBatteryWhenAsked()
{
    const auto r = decode("decent", {0x03, 0x0A, 0x00, 0x00, 0x64, 0x02, 0x6F});
    CHECK(r && r->kind == ScaleReading::Kind::Battery && r->value == 100);
    CHECK(!decode("decent", {0x03, 0x0A, 0x00, 0x00, 0xFF, 0x0A, 0xC7}));
}

// It weighs nothing until it is written to. Display on, heartbeat off: with
// the heartbeat on it would hang up on a console that doesn't keep sending.
static void testADecentScaleIsStartedWithOneCommand()
{
    const ScaleModel &m = model("decent");
    CHECK(sameUuid(m.commandUuid, "36f5"));
    CHECK((m.start == std::vector<uint8_t>{0x03, 0x0A, 0x01, 0x01, 0x00, 0x00, 0x09}));
    uint8_t x = 0;
    for (std::size_t i = 0; i + 1 < m.start.size(); ++i)
    {
        x ^= m.start[i];
    }
    CHECK(!m.start.empty() && x == m.start.back());
}

// Our own scale (docs/scale-protocol.md): known by its service, and once
// connected by its weight characteristic.
static void testOurScaleIsKnownByItsService()
{
    const auto *a = scaleModelFor("SCALE-1A2B", {"47d40001-99aa-4f88-926c-dbf4d93e78b8"});
    CHECK(a != nullptr && std::string(a->id) == "own");
    const auto *b = scaleModelWith({"47D40002-99AA-4F88-926C-DBF4D93E78B8"});
    CHECK(b != nullptr && std::string(b->id) == "own");
    CHECK(model("own").start.empty()); // it streams once subscribed
    CHECK(model("own").countsPerKg == 10000);
}

// The console keeps its own zero, so it reads the gross weight, bytes 9-12,
// which no tare moves. The frames are the page's examples.
static void testOurScaleReadsTheGrossWeight()
{
    const ScaleModel &m = model("own");
    // Net 15.0 g, 1.000 s, settled, gross 215.0 g.
    const auto a = decode(
        "own", {0x98, 0x3a, 0x00, 0x00, 0xe8, 0x03, 0x00, 0x00, 0x01, 0xd8, 0x47, 0x03, 0x00});
    CHECK(a && a->kind == ScaleReading::Kind::Weight);
    if (a)
    {
        NEAR(grams(m, *a), 215.0, 1e-9);
    }
    // A tare from the button (net -5.0 g) doesn't move it.
    const auto b = decode(
        "own", {0x78, 0xec, 0xff, 0xff, 0xe8, 0x03, 0x00, 0x00, 0x01, 0xd8, 0x47, 0x03, 0x00});
    CHECK(b.has_value());
    if (b)
    {
        NEAR(grams(m, *b), 215.0, 1e-9);
    }
    // Below the power-on zero: the server lifted off.
    const auto c = decode(
        "own", {0x00, 0x00, 0x00, 0x00, 0xe8, 0x03, 0x00, 0x00, 0x00, 0xf4, 0xcf, 0xff, 0xff});
    CHECK(c.has_value());
    if (c)
    {
        NEAR(grams(m, *c), -12.3, 1e-9);
    }
    CHECK(!decode("own", {0x98, 0x3a, 0x00, 0x00, 0xe8, 0x03, 0x00, 0x00, 0x01, 0xd8, 0x47, 0x03}));
}

// Bluetooth's own Weight Measurement (0x2A9D): flags, then 5 g or 0.01 lb steps.
static void testAStandardWeightMeasurementInEitherUnit()
{
    const ScaleModel &m = model("standard");
    const auto si = decode("standard", {0x00, 0x32, 0x00}); // 50 x 5 g
    CHECK(si && si->kind == ScaleReading::Kind::Weight);
    if (si)
    {
        NEAR(grams(m, *si), 250.0, 1e-9);
    }
    const auto lb = decode("standard", {0x01, 0x64, 0x00}); // 1.00 lb
    CHECK(lb.has_value());
    if (lb)
    {
        NEAR(grams(m, *lb), 453.6, 0.05);
    }
    // A time stamp and the rest may follow; only the weight is read.
    CHECK(decode("standard", {0x02, 0x32, 0x00, 0xEA, 0x07, 11, 30, 7, 0, 0}).has_value());
    CHECK(!decode("standard", {0x00, 0x32}));
}

static void testFoundScalesAreListedInTheOrderTheyTurnedUp()
{
    const auto *gina = scaleModelFor("GINA1379", {});
    FoundScales f;
    CHECK(f.list(0.0).empty());
    f.found("id-b", "GINA2222", gina, 1.0);
    f.found("id-a", "GINA1111", gina, 2.0);
    f.found("id-b", "GINA2222", gina, 3.0); // heard again: no second row
    const auto l = f.list(3.0);
    CHECK(l.size() == 2);
    if (l.size() == 2)
    {
        CHECK(l[0].id == "id-b" && l[0].name == "GINA2222" && l[0].model == gina);
        CHECK(l[1].id == "id-a");
    }
}

static void testANameIsKeptWhenALaterAdvertisementHasNone()
{
    const auto *gina = scaleModelFor("GINA1379", {});
    FoundScales f;
    f.found("id", "GINA1379", gina, 1.0);
    f.found("id", "", gina, 2.0);
    CHECK(f.list(2.0).at(0).name == "GINA1379");
    f.found("id2", "", gina, 2.0);
    f.found("id2", "GINA7", gina, 2.5); // and one that arrives later is taken
    CHECK(f.list(2.5).at(1).name == "GINA7");
}

// A minute, not seconds: from across the flat the Gina was heard at 44, 66
// and 82 s into a scan (2026-11-30), and a list that drops her in between
// can't be picked from.
static void testAScaleNotHeardFromDropsOff()
{
    const auto *gina = scaleModelFor("GINA1379", {});
    FoundScales f;
    f.found("gone", "GINA1", gina, 0.0);
    f.found("here", "GINA2", gina, 30.0);
    CHECK(f.list(22.0).size() == 2); // 22 s between advertisements is normal
    CHECK(f.list(60.0).size() == 2); // the edge still counts
    const auto l = f.list(60.1);
    CHECK(l.size() == 1 && l[0].id == "here");
    f.found("gone", "GINA1", gina, 61.0); // back again
    CHECK(f.list(61.0).size() == 2);
    f.clear();
    CHECK(f.list(61.0).empty());
}

int main()
{
    testAGinaIsKnownByItsName();
    testAGinaIsKnownByItsService();
    testAnythingElseIsNotAScale();
    testUuidsCompareInEitherLengthAndCase();
    testAStandardWeightScaleIsKnownByItsService();
    testADecentScaleIsKnownByItsNameAlone();
    testAConnectedScaleIsKnownByItsWeightCharacteristic();
    testTheGinaSendsCountsAndHasItsOwnFactor();
    testADecentScalePacketIsTenthsOfAGram();
    testADecentScaleReportsItsBatteryWhenAsked();
    testADecentScaleIsStartedWithOneCommand();
    testAStandardWeightMeasurementInEitherUnit();
    testOurScaleIsKnownByItsService();
    testOurScaleReadsTheGrossWeight();
    testFoundScalesAreListedInTheOrderTheyTurnedUp();
    testANameIsKeptWhenALaterAdvertisementHasNone();
    testAScaleNotHeardFromDropsOff();
    return ginatest::summary("scales");
}
