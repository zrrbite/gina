/*
 * The phone's doughs on the console: what tools/doughs.py says, and where a
 * temperature goes on the graph.
 */

#include "check.hpp"
#include "kitchen/doughs.hpp"

using kitchen::Dough;

static const char *SAID =
    "doughs\t1\t1\t2\n"
    "dough\tnow\tFOCACCIA\tbulk 2 h 05 of 5 h 00 \xC2\xB7 1 fold done\n"
    "title\tFOCACCIA \xC2\xB7 NOW\n"
    "sub\t500 g flour \xC2\xB7 80 % water \xC2\xB7 begun 14:25\n"
    "step\tBREAD FOLD 2\n"
    "bulk\t41\tbulk 2 h 05 of 5 h 00\n"
    "graph\t25\t28\t24.20,25.10~26.00,-,27.50\n"
    "mark\t0\t0\tSTRETCH\tdone\n"
    "mark\t2\t1\tnow\tnow\n"
    "mark\t3\t3\tfold 2\tnext\n"
    "hour\t0\t14:25\n"
    "fact\tbox\tnow 26.4\xC2\xB0, average 26.3\xC2\xB0\n"
    "something\tnew\n"
    "dough\twaiting\tROLLS\tin the fridge 3 h 20\n"
    "mark\t3\t0\tFRIDGE\tfridge\n"
    "dough\tbakes\tBREAD\t28 Dec\n"
    "graph\t28\t25\t1,2\n"
    "graph\t25\t28\t1,warm\n"
    "graph\t25\t28\t3~2\n"
    "graph\t25\t28\t1~2~3\n"
    "bulk\t141\tx\n"
    "dough\tbakes\tPIZZA\t27 Dec\n";

static void testWhatTheScriptSays()
{
    const auto d = kitchen::parseDoughs(SAID);
    CHECK(d.has_value() && d->now == 1 && d->waiting == 1 && d->bakes == 2 && d->all.size() == 4);
    const Dough &f = d->all[0];
    CHECK(f.stage == Dough::Stage::Now && f.name == "FOCACCIA");
    CHECK(f.label == "bulk 2 h 05 of 5 h 00 \xC2\xB7 1 fold done");
    CHECK(f.title == "FOCACCIA \xC2\xB7 NOW" && f.step == "BREAD FOLD 2");
    CHECK(f.sub == "500 g flour \xC2\xB7 80 % water \xC2\xB7 begun 14:25");
    CHECK(f.bulkPct == 41 && f.bulkText == "bulk 2 h 05 of 5 h 00");
    CHECK(f.low == 25.0 && f.high == 28.0 && f.temps.size() == 4);
    CHECK(f.temps[0]->coldest == 24.2 && f.temps[0]->warmest == 24.2 && !f.temps[2].has_value());
    CHECK(f.temps[1]->coldest == 25.1 && f.temps[1]->warmest == 26.0 && f.temps[3]->warmest == 27.5);
    CHECK(f.marks.size() == 3 && f.marks[1].col == 2 && f.marks[1].left == 1);
    CHECK(f.marks[2].text == "fold 2" && f.marks[2].kind == Dough::Mark::Kind::Next);
    CHECK(f.marks[1].text == "now" && f.marks[1].kind == Dough::Mark::Kind::Now);
    CHECK(f.hours.size() == 1 && f.hours[0].text == "14:25");
    CHECK(f.facts.size() == 1 && f.facts[0].name == "box");
    const Dough &r = d->all[1];
    CHECK(r.stage == Dough::Stage::Waiting && r.temps.empty() && r.step.empty() && r.bulkPct < 0);
    CHECK(r.marks.size() == 1 && r.marks[0].kind == Dough::Mark::Kind::Fridge);
    // A graph or a bulk that can't be: left out, the dough stays.
    CHECK(d->all[2].stage == Dough::Stage::Bakes && d->all[2].temps.empty() &&
          d->all[2].bulkPct < 0);
    CHECK(d->all[3].name == "PIZZA");
}

static void testAnythingElseIsNoDoughs()
{
    for (const char *out : {"", "\n", "doughs", "doughs\t1\t2", "doughs\t1\t2\tx", "doughs\t-1\t0\t0",
                            "dough\tnow\tA\tb\n", "Traceback (most recent call last):\n"})
    {
        CHECK(!kitchen::parseDoughs(out).has_value());
    }
    const auto none = kitchen::parseDoughs("doughs\t0\t0\t0\n");
    CHECK(none.has_value() && none->all.empty());
    // A dough's line before any dough is nobody's.
    CHECK(kitchen::parseDoughs("doughs\t0\t0\t0\ntitle\tX\n")->all.empty());
}

static void testTheWords()
{
    CHECK(kitchen::stageName(Dough::Stage::Now) == "NOW");
    CHECK(kitchen::stageName(Dough::Stage::Waiting) == "WAITING");
    CHECK(kitchen::stageName(Dough::Stage::Bakes) == "BAKES");
    CHECK(kitchen::doughsLine({1, 2, 14, {}}) == "1 now \xC2\xB7 2 waiting \xC2\xB7 14 bakes");
    CHECK(kitchen::doughsLine({0, 0, 1, {}}) == "0 now \xC2\xB7 0 waiting \xC2\xB7 1 bake");
    CHECK(kitchen::doughsLine({}) == "no doughs yet");
}

static void testWhereATemperatureIsDrawn()
{
    Dough d;
    d.low = 25.0;
    d.high = 28.0;
    // With nothing read: a degree under the range, and its own top.
    kitchen::DoughSpan span = kitchen::doughSpan(d);
    CHECK(span.bottom == 24.0 && span.top == 28.0);
    // What shows as 28.0 is in the range; over it, there is room above.
    d.temps = {Dough::Reading{25.4, 28.04}};
    CHECK(kitchen::doughSpan(d).top == 28.0);
    d.temps = {Dough::Reading{25.4, 28.1}};
    CHECK(kitchen::doughSpan(d).top == 29.0);
    d.temps = {Dough::Reading{23.4, 24.0}, std::nullopt, Dough::Reading{26.0, 29.2}};
    span = kitchen::doughSpan(d);
    CHECK(span.bottom == 22.0 && span.top == 30.0);
    CHECK(kitchen::doughHalf(30.0, span, 19) == 0);
    CHECK(kitchen::doughHalf(22.0, span, 19) == 18);
    CHECK(kitchen::doughHalf(26.0, span, 19) == 9);
    CHECK(kitchen::doughHalf(99.0, span, 19) == 0 && kitchen::doughHalf(-9.0, span, 19) == 18);
    CHECK(kitchen::doughHalf(26.5, span, 1) == 0 && kitchen::doughHalf(26.5, {1.0, 1.0}, 8) == 0);
}

int main()
{
    testWhatTheScriptSays();
    testAnythingElseIsNoDoughs();
    testTheWords();
    testWhereATemperatureIsDrawn();
    return ginatest::summary("doughs");
}
