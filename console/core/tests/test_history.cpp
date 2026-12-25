/*
 * The brew history: one row per finished brew, and the count from it.
 */

#include "check.hpp"
#include "gina/history.hpp"

using gina::BrewRecord;

constexpr gina::PourWindow GOAL{105.0, 120.0};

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
    CHECK(gina::historyHeader() == "when,profile,dose_g,water_g,seconds,pour_s,on_time\n");
    CHECK(gina::formatRecord(pourOver()) == "2026-11-28 16:50,Pour-over,15.4,251.0,127,,\n");
    BrewRecord free = pourOver();
    free.profile.clear();
    free.pourS = 103.4;
    free.onTime = true;
    CHECK(gina::formatRecord(free) == "2026-11-28 16:50,free brew,15.4,251.0,127,103,yes\n");
    free.onTime = false;
    CHECK(gina::formatRecord(free) == "2026-11-28 16:50,free brew,15.4,251.0,127,103,no\n");
}

static void testACommaInAProfileNameCantSplitTheRow()
{
    BrewRecord r = pourOver();
    r.profile = "Mine, slow";
    CHECK(gina::formatRecord(r) == "2026-11-28 16:50,Mine; slow,15.4,251.0,127,,\n");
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

static BrewRecord poured(double _s, std::optional<bool> _onTime)
{
    BrewRecord r = pourOver();
    r.pourS = _s;
    r.onTime = _onTime;
    return r;
}

static std::string file(const std::vector<BrewRecord> &_rs)
{
    std::string text = gina::historyHeader();
    for (const auto &r : _rs)
    {
        text += gina::formatRecord(r);
    }
    return text;
}

static void testRowsReadBackAsTheyWereWritten()
{
    const auto rs = gina::parseHistory(file({poured(103.0, true), pourOver()}));
    CHECK(rs.size() == 2);
    CHECK(rs[0].profile == "Pour-over" && rs[0].doseG == 15.4 && rs[0].waterG == 251.0);
    CHECK(rs[0].pourS && *rs[0].pourS == 103.0 && rs[0].onTime == true);
    CHECK(!rs[1].pourS && !rs[1].onTime);
}

static void testRowsFromBeforeTheGameStillCount()
{
    // The first version wrote five columns.
    const std::string old = "when,profile,dose_g,water_g,seconds\n"
                            "2026-11-28 16:49,free brew,15.4,251.0,138\n";
    const auto rs = gina::parseHistory(old);
    CHECK(rs.size() == 1 && !rs[0].pourS);
    CHECK(gina::brewStats(rs, GOAL).brews == 1);
}

static void testTheStreakIsOnTimeInARowUpToNow()
{
    const auto stats = gina::brewStats({poured(104, true), poured(103, true), poured(130, false),
                                        poured(106, true), poured(105, true), poured(101, true)},
                                       GOAL);
    CHECK(stats.brews == 6);
    CHECK(stats.onTime == 5);
    CHECK(stats.streak == 3);
    CHECK(stats.bestStreak == 3);
    CHECK(stats.closestS && *stats.closestS == 106);
}

static void testAMissEndsTheStreak()
{
    const auto stats =
        gina::brewStats({poured(104, true), poured(103, true), poured(120, false)}, GOAL);
    CHECK(stats.streak == 0);
    CHECK(stats.bestStreak == 2);
    // A brew that never got all its water in breaks it too.
    CHECK(gina::brewStats({poured(104, true), pourOver()}, GOAL).streak == 0);
}

static void testABrewNobodyFinishedButFullyPouredCounts()
{
    BrewRecord r = poured(104, true);
    r.seconds = -1; // its drawdown was never marked
    const std::string row = gina::formatRecord(r);
    CHECK(row == "2026-11-28 16:50,Pour-over,15.4,251.0,,104,yes\n");
    const auto rs = gina::parseHistory(gina::historyHeader() + row);
    CHECK(rs.size() == 1 && rs[0].seconds < 0 && rs[0].onTime == true);
    CHECK(gina::brewStats(rs, GOAL).brews == 1 && gina::brewStats(rs, GOAL).streak == 1);
}

static void testNoPoursNoClosest()
{
    CHECK(!gina::brewStats({pourOver()}, GOAL).closestS);
}

static void testADoseNobodyWeighedIsLeftBlank()
{
    // Space with the coffee already in: the brew counts, its dose is unknown.
    BrewRecord r = pourOver();
    r.doseG.reset();
    const std::string row = gina::formatRecord(r);
    CHECK(row == "2026-11-28 16:50,Pour-over,,251.0,127,,\n");
    const auto rs = gina::parseHistory(gina::historyHeader() + row);
    CHECK(rs.size() == 1 && !rs[0].doseG && rs[0].waterG == 251.0);
    CHECK(gina::brewStats(rs, GOAL).brews == 1);
}

int main()
{
    testRowsReadBackAsTheyWereWritten();
    testRowsFromBeforeTheGameStillCount();
    testTheStreakIsOnTimeInARowUpToNow();
    testAMissEndsTheStreak();
    testNoPoursNoClosest();
    testABrewNobodyFinishedButFullyPouredCounts();
    testARowSaysWhatWasBrewed();
    testACommaInAProfileNameCantSplitTheRow();
    testTheCountIsTheRows();
    testADoseNobodyWeighedIsLeftBlank();
    return ginatest::summary("history");
}
