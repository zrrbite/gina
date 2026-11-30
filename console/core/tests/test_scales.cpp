/*
 * Which advertisements are scales the console can read, and the list of
 * those in range.
 */

#include "check.hpp"
#include "gina/scales.hpp"

using gina::FoundScales;
using gina::scaleModelFor;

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
    testFoundScalesAreListedInTheOrderTheyTurnedUp();
    testANameIsKeptWhenALaterAdvertisementHasNone();
    testAScaleNotHeardFromDropsOff();
    return ginatest::summary("scales");
}
