/*
 * The brew history: one row per finished brew, and the count from it.
 */

#include "check.hpp"
#include "gina/history.hpp"

using gina::BrewRecord;

static BrewRecord pourOver()
{
    BrewRecord r;
    r.when = "2026-11-28 16:50";
    r.profile = "Pour-over";
    r.doseG = 15.4;
    r.waterG = 251.0;
    r.seconds = 127.4;
    return r;
}

static void testARowSaysWhatWasBrewed()
{
    CHECK(gina::historyHeader() == "when,profile,dose_g,water_g,seconds\n");
    CHECK(gina::formatRecord(pourOver()) == "2026-11-28 16:50,Pour-over,15.4,251.0,127\n");
    BrewRecord free = pourOver();
    free.profile.clear();
    CHECK(gina::formatRecord(free) == "2026-11-28 16:50,free brew,15.4,251.0,127\n");
}

static void testACommaInAProfileNameCantSplitTheRow()
{
    BrewRecord r = pourOver();
    r.profile = "Mine, slow";
    CHECK(gina::formatRecord(r) == "2026-11-28 16:50,Mine; slow,15.4,251.0,127\n");
}

static void testTheCountIsTheRows()
{
    const std::string one = gina::formatRecord(pourOver());
    CHECK(gina::countBrews("") == 0);
    CHECK(gina::countBrews(gina::historyHeader()) == 0);
    CHECK(gina::countBrews(gina::historyHeader() + one + one + one) == 3);
    CHECK(gina::countBrews(gina::historyHeader() + one + "\n\n" + one) == 2); // blank lines
    CHECK(gina::countBrews(one + one) == 2); // a file that lost its header
}

int main()
{
    testARowSaysWhatWasBrewed();
    testACommaInAProfileNameCantSplitTheRow();
    testTheCountIsTheRows();
    return ginatest::summary("history");
}
