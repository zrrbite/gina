/*
 * A pizza dough, worked out from its balls: the recipe as shares of the
 * flour, the three risings, the arrows' steps and its file.
 */

#include "check.hpp"
#include "kitchen/pizza.hpp"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

using kitchen::Pizza;
using kitchen::Rising;

static const std::string DOT = " \xC2\xB7 ";

// As many columns as it takes on the screen: a dot is two bytes, one column.
static int columns(const std::string &_s)
{
    int n = 0;
    for (const char c : _s)
    {
        n += (static_cast<unsigned char>(c) & 0xC0) != 0x80 ? 1 : 0;
    }
    return n;
}

static void testTheRecipeIsSharesOfTheFlour()
{
    Pizza p; // 4 balls of 265 g, 62 % water, SOURDOUGH
    CHECK(kitchen::doughG(p) == 1060);
    CHECK(kitchen::pizzaLine(p) ==
          "573 g flour" + DOT + "355 g water" + DOT + "115 g sourdough" + DOT + "17 g salt");
    p.rising = Rising::DryYeast;
    CHECK(kitchen::pizzaLine(p) ==
          "641 g flour" + DOT + "398 g water" + DOT + "1.9 g dry yeast" + DOT + "19 g salt");
    p.rising = Rising::Hybrid;
    CHECK(kitchen::pizzaLine(p) == "543 g flour" + DOT + "337 g water" + DOT + "163 g sourdough" +
                                       DOT + "1.1 g dry yeast" + DOT + "16 g salt");
}

// The recipe an ingredient at a time, as the screen's column has it: only
// what the rising uses, the yeast in tenths of a gram.
static void testTheRecipeIsAlsoAListOfParts()
{
    const auto text = [](const Pizza &_p)
    {
        std::string out;
        for (const kitchen::Part &part : kitchen::pizzaParts(_p))
        {
            out += part.grams + "=" + part.name + ";";
        }
        return out;
    };
    CHECK(text({4, 265, 62, Rising::Sourdough}) == "573=flour;355=water;115=sourdough;17=salt;");
    CHECK(text({4, 265, 62, Rising::DryYeast}) == "641=flour;398=water;1.9=dry yeast;19=salt;");
    CHECK(text({4, 265, 62, Rising::Hybrid}) ==
          "543=flour;337=water;163=sourdough;1.1=dry yeast;16=salt;");
    for (const Rising r : {Rising::Sourdough, Rising::DryYeast, Rising::Hybrid})
    {
        const Pizza p{7, 240, 68, r};
        CHECK(kitchen::partsLine(kitchen::pizzaParts(p)) == kitchen::pizzaLine(p));
    }
}

// The moderate recipe of the fermentation notes: 550 g flour, 340 g water,
// 165 g liquid levain, 1.1 g instant dry yeast, 16 g salt, in four balls.
static void testTheHybridIsTheNotesRecipe()
{
    const kitchen::PizzaAmounts a = kitchen::pizzaAmounts({4, 268, 62, Rising::Hybrid});
    CHECK(a.flourG == 549);
    CHECK(a.waterG == 340);
    CHECK(a.sourdoughG == 165);
    CHECK(a.yeastDg == 11);
    CHECK(a.saltG == 16);
}

static void testARisingLeavesOutWhatItDoesNotUse()
{
    CHECK(kitchen::pizzaAmounts({4, 265, 62, Rising::Sourdough}).yeastDg == 0);
    CHECK(kitchen::pizzaAmounts({4, 265, 62, Rising::DryYeast}).sourdoughG == 0);
}

static void testTheSmallestAndTheLargestDough()
{
    // Under a gram the yeast is to the hundredth: it never reads 0.0 g.
    CHECK(kitchen::pizzaLine({1, 100, 62, Rising::DryYeast}) ==
          "60 g flour" + DOT + "38 g water" + DOT + "0.18 g dry yeast" + DOT + "2 g salt");
    const std::string most = kitchen::pizzaLine({20, 500, 100, Rising::Hybrid});
    CHECK(most == "4288 g flour" + DOT + "4288 g water" + DOT + "1286 g sourdough" + DOT +
                      "8.6 g dry yeast" + DOT + "129 g salt");
    CHECK(columns(most) < 80);
    // The widest recipe has the least water: the most flour, and four digits
    // of all it can have four of.
    const std::string widest = kitchen::pizzaLine({20, 500, 50, Rising::Hybrid});
    CHECK(widest == "5459 g flour" + DOT + "2729 g water" + DOT + "1638 g sourdough" + DOT +
                        "10.9 g dry yeast" + DOT + "164 g salt");
    CHECK(columns(widest) == 78);
}

// Whatever the lines are set to, nothing in the recipe comes to nothing, and
// its line is never wider than 78 columns: every line at each end of its
// range, with every other.
static void testNoDoughHasAPartOfNothingOrALineTooWide()
{
    int widest = 0;
    int doughs = 0;
    bool nothing = false;
    for (int ends = 0; ends < 64; ++ends) // a bit a line: its low end or its high
    {
        const auto end = [&](int _bit, int _low, int _high)
        { return (ends >> _bit) & 1 ? _high : _low; };
        for (const Rising r : {Rising::Sourdough, Rising::DryYeast, Rising::Hybrid})
        {
            Pizza p{end(0, kitchen::PIZZA_BALLS_MIN, kitchen::PIZZA_BALLS_MAX),
                    end(1, kitchen::PIZZA_BALL_MIN_G, kitchen::PIZZA_BALL_MAX_G),
                    end(2, kitchen::PIZZA_WATER_MIN_PCT, kitchen::PIZZA_WATER_MAX_PCT), r};
            p.saltShare = end(3, kitchen::PIZZA_SALT_MIN, kitchen::PIZZA_SALT_MAX);
            p.sourdoughShare = p.hybridSourdoughShare =
                end(4, kitchen::PIZZA_SOURDOUGH_MIN, kitchen::PIZZA_SOURDOUGH_MAX);
            p.dryYeastShare = p.hybridDryYeastShare =
                end(5, kitchen::PIZZA_DRY_YEAST_MIN, kitchen::PIZZA_DRY_YEAST_MAX);
            ++doughs;
            widest = std::max(widest, columns(kitchen::pizzaLine(p)));
            for (const kitchen::Part &part : kitchen::pizzaParts(p))
            {
                nothing = nothing || part.grams.find_first_not_of("0.") == std::string::npos;
            }
        }
    }
    CHECK(doughs == 192);
    CHECK(!nothing);
    CHECK(widest <= 78);
    // The least there can be of each: one small ball, everything else at its most.
    Pizza least{1, 100, 100, Rising::Hybrid};
    least.saltShare = kitchen::PIZZA_SALT_MAX;
    least.hybridSourdoughShare = kitchen::PIZZA_SOURDOUGH_MAX;
    least.hybridDryYeastShare = kitchen::PIZZA_DRY_YEAST_MIN;
    CHECK(kitchen::pizzaLine(least) == "39 g flour" + DOT + "39 g water" + DOT + "20 g sourdough" +
                                           DOT + "0.02 g dry yeast" + DOT + "2 g salt");
}

// The shares of the sourdough, the dry yeast and the salt are the dough's
// own, and the sums use them.
static void testTheSharesAreInTheSums()
{
    Pizza p; // SOURDOUGH
    p.sourdoughShare = 2500;
    p.saltShare = 250;
    CHECK(kitchen::pizzaLine(p) ==
          "559 g flour" + DOT + "347 g water" + DOT + "140 g sourdough" + DOT + "14 g salt");
    // Each rising has its own: the HYBRID's are as they were, the salt is shared.
    p.rising = Rising::Hybrid;
    CHECK(kitchen::pizzaLine(p) == "544 g flour" + DOT + "338 g water" + DOT + "163 g sourdough" +
                                       DOT + "1.1 g dry yeast" + DOT + "14 g salt");
    CHECK(kitchen::sourdoughOf(p) == 3000 && kitchen::dryYeastOf(p) == 20);
    p.rising = Rising::Sourdough;
    CHECK(kitchen::sourdoughOf(p) == 2500 && kitchen::dryYeastOf(p) == 0);
    // The long rise in the notes: a little yeast, to the hundredth of a gram.
    Pizza slow{4, 265, 62, Rising::DryYeast};
    slow.dryYeastShare = 6;
    CHECK(kitchen::dryYeastOf(slow) == 6 && kitchen::sourdoughOf(slow) == 0);
    CHECK(kitchen::pizzaLine(slow) ==
          "642 g flour" + DOT + "398 g water" + DOT + "0.39 g dry yeast" + DOT + "19 g salt");
    CHECK(kitchen::pizzaAmounts(slow).yeastCg == 39);
}

// The water is a share of the flour weighed. With sourdough in it the dough
// is wetter than that: half the sourdough is water, half flour.
static void testTheDoughIsWetterWithSourdoughInIt()
{
    CHECK(kitchen::doughHydrationPct({4, 265, 62, Rising::Sourdough}) == 65);
    CHECK(kitchen::doughHydrationPct({4, 265, 62, Rising::Hybrid}) == 67);
    CHECK(kitchen::doughHydrationPct({4, 265, 62, Rising::DryYeast}) == 62);
    Pizza p{4, 265, 62, Rising::Sourdough};
    p.sourdoughShare = 5000; // (62 + 25) / (100 + 25)
    CHECK(kitchen::doughHydrationPct(p) == 70);
}

static void testAShareIsWrittenAsItsPercent()
{
    CHECK(kitchen::shareText(2000, 0) == "20");
    CHECK(kitchen::shareText(300, 1) == "3.0");
    CHECK(kitchen::shareText(30, 2) == "0.30");
    CHECK(kitchen::shareText(5, 2) == "0.05");
    CHECK(kitchen::shareText(100, 2) == "1.00");
    // Typed into the file between the arrows' steps: as exact as it is.
    CHECK(kitchen::shareText(2050, 0) == "20.5");
    CHECK(kitchen::shareText(305, 1) == "3.05");
}

// Under RISING: what it uses, and the salt.
static void testTheLinesAreWhatTheRisingUses()
{
    using L = kitchen::PizzaLine;
    CHECK(kitchen::pizzaLines({4, 265, 62, Rising::Sourdough}) ==
          (std::vector<L>{L::Balls, L::Weight, L::Water, L::Rising, L::Sourdough, L::Salt}));
    CHECK(kitchen::pizzaLines({4, 265, 62, Rising::DryYeast}) ==
          (std::vector<L>{L::Balls, L::Weight, L::Water, L::Rising, L::DryYeast, L::Salt}));
    CHECK(kitchen::pizzaLines({4, 265, 62, Rising::Hybrid}) ==
          (std::vector<L>{L::Balls, L::Weight, L::Water, L::Rising, L::Sourdough, L::DryYeast,
                          L::Salt}));
}

static void testWhatTheRisingAdds()
{
    CHECK(kitchen::risingName(Rising::Sourdough) == "SOURDOUGH");
    CHECK(kitchen::risingName(Rising::DryYeast) == "DRY YEAST");
    CHECK(kitchen::risingName(Rising::Hybrid) == "HYBRID");
    CHECK(kitchen::risingAdds({4, 265, 62, Rising::Sourdough}) == "115 g sourdough");
    CHECK(kitchen::risingAdds({4, 265, 62, Rising::DryYeast}) == "1.9 g dry yeast");
    CHECK(kitchen::risingAdds({4, 265, 62, Rising::Hybrid}) ==
          "163 g sourdough" + DOT + "1.1 g dry yeast");
}

// One arrow press on a line: 0 BALLS, 1 WEIGHT, 2 WATER, 3 RISING.
static Pizza pressed(Pizza _p, int _line, int _dir)
{
    kitchen::adjustPizza(_p, _line, _dir);
    return _p;
}

static void testTheArrowsStepAndStop()
{
    const Pizza p{};
    CHECK(pressed(p, 0, +1).balls == 5);
    CHECK(pressed(p, 0, -1).balls == 3);
    CHECK(pressed({20, 265, 62, Rising::Sourdough}, 0, +1).balls == 20);
    CHECK(pressed({1, 265, 62, Rising::Sourdough}, 0, -1).balls == 1);
    CHECK(pressed(p, 1, +1).ballG == 270);
    CHECK(pressed(p, 1, -1).ballG == 260);
    CHECK(pressed({4, 268, 62, Rising::Sourdough}, 1, +1).ballG == 270); // off the grid
    CHECK(pressed({4, 268, 62, Rising::Sourdough}, 1, -1).ballG == 265);
    CHECK(pressed({4, 500, 62, Rising::Sourdough}, 1, +1).ballG == 500);
    CHECK(pressed({4, 100, 62, Rising::Sourdough}, 1, -1).ballG == 100);
    CHECK(pressed(p, 2, +1).waterPct == 63);
    CHECK(pressed(p, 2, -1).waterPct == 61);
    CHECK(pressed({4, 265, 100, Rising::Sourdough}, 2, +1).waterPct == 100);
    CHECK(pressed({4, 265, 50, Rising::Sourdough}, 2, -1).waterPct == 50);
}

// The shares' lines: SOURDOUGH has its sourdough (4) and the salt (5), DRY
// YEAST its yeast (4) and the salt (5), the HYBRID both (4, 5) and the salt (6).
static void testTheSharesStepAndStop()
{
    const Pizza sour{4, 265, 62, Rising::Sourdough};
    CHECK(pressed(sour, 4, +1).sourdoughShare == 2100);
    CHECK(pressed(sour, 4, -1).sourdoughShare == 1900);
    Pizza p = sour;
    p.sourdoughShare = kitchen::PIZZA_SOURDOUGH_MAX;
    CHECK(pressed(p, 4, +1).sourdoughShare == 5000);
    p.sourdoughShare = kitchen::PIZZA_SOURDOUGH_MIN;
    CHECK(pressed(p, 4, -1).sourdoughShare == 500);
    p.sourdoughShare = 2050; // off the grid
    CHECK(pressed(p, 4, +1).sourdoughShare == 2100);
    CHECK(pressed(p, 4, -1).sourdoughShare == 2000);
    CHECK(pressed(sour, 5, +1).saltShare == 310);
    CHECK(pressed(sour, 5, -1).saltShare == 290);
    p = sour;
    p.saltShare = kitchen::PIZZA_SALT_MAX;
    CHECK(pressed(p, 5, +1).saltShare == 400);
    p.saltShare = kitchen::PIZZA_SALT_MIN;
    CHECK(pressed(p, 5, -1).saltShare == 150);
    p.saltShare = 305;
    CHECK(pressed(p, 5, +1).saltShare == 310);
    CHECK(pressed(p, 5, -1).saltShare == 300);

    // The dry yeast: by 0.05 %, and below 0.1 % by 0.01 %.
    Pizza dry{4, 265, 62, Rising::DryYeast};
    CHECK(pressed(dry, 4, +1).dryYeastShare == 35);
    CHECK(pressed(dry, 4, -1).dryYeastShare == 25);
    const auto yeast = [&](int _share, int _dir)
    {
        dry.dryYeastShare = _share;
        return pressed(dry, 4, _dir).dryYeastShare;
    };
    CHECK(yeast(10, -1) == 9);
    CHECK(yeast(9, +1) == 10);
    CHECK(yeast(10, +1) == 15);
    CHECK(yeast(7, +1) == 8);
    CHECK(yeast(7, -1) == 6);
    CHECK(yeast(12, +1) == 15); // off the grid
    CHECK(yeast(12, -1) == 10);
    CHECK(yeast(kitchen::PIZZA_DRY_YEAST_MIN, -1) == 5);
    CHECK(yeast(kitchen::PIZZA_DRY_YEAST_MAX, +1) == 100);
    CHECK(pressed(dry, 5, +1).saltShare == 310); // the salt comes after the yeast
}

// The HYBRID's lines change the HYBRID's shares, and nobody else's.
static void testEachRisingRemembersItsShares()
{
    const Pizza hybrid{4, 265, 62, Rising::Hybrid};
    const Pizza more = pressed(hybrid, 4, +1);
    CHECK(more.hybridSourdoughShare == 3100 && more.sourdoughShare == 2000);
    const Pizza yeastier = pressed(hybrid, 5, +1);
    CHECK(yeastier.hybridDryYeastShare == 25 && yeastier.dryYeastShare == 30);
    CHECK(pressed(hybrid, 6, +1).saltShare == 310);
    const Pizza sour = pressed({4, 265, 62, Rising::Sourdough}, 4, +1);
    CHECK(sour.sourdoughShare == 2100 && sour.hybridSourdoughShare == 3000);
    const Pizza dry = pressed({4, 265, 62, Rising::DryYeast}, 4, +1);
    CHECK(dry.dryYeastShare == 35 && dry.hybridDryYeastShare == 20);
    // Round the risings and back: SOURDOUGH's own is still there.
    Pizza round = sour;
    for (int i = 0; i < 3; ++i)
    {
        kitchen::adjustPizza(round, 3, +1);
    }
    CHECK(round.rising == Rising::Sourdough && kitchen::sourdoughOf(round) == 2100);
}

static void testTheRisingGoesRound()
{
    Pizza p;
    kitchen::adjustPizza(p, 3, +1);
    CHECK(p.rising == Rising::DryYeast);
    kitchen::adjustPizza(p, 3, +1);
    CHECK(p.rising == Rising::Hybrid);
    kitchen::adjustPizza(p, 3, +1);
    CHECK(p.rising == Rising::Sourdough);
    kitchen::adjustPizza(p, 3, -1);
    CHECK(p.rising == Rising::Hybrid);
    kitchen::adjustPizza(p, 3, -1);
    CHECK(p.rising == Rising::DryYeast);
}

// Everything an arrow can change, as one text.
static std::string all(const Pizza &_p)
{
    return kitchen::formatPizza(_p);
}

static void testAnArrowChangesOnlyItsLine()
{
    for (const Rising r : {Rising::Sourdough, Rising::DryYeast, Rising::Hybrid})
    {
        const Pizza p{4, 265, 62, r};
        const int lines = static_cast<int>(kitchen::pizzaLines(p).size());
        std::set<std::string> seen;
        for (int line = 0; line < lines; ++line)
        {
            const Pizza q = pressed(p, line, +1);
            CHECK(all(q) != all(p));           // it changes something,
            CHECK(seen.insert(all(q)).second); // and not what another line does
            CHECK((q.balls != p.balls) == (line == 0));
            CHECK((q.ballG != p.ballG) == (line == 1));
            CHECK((q.waterPct != p.waterPct) == (line == 2));
            CHECK((q.rising != p.rising) == (line == 3));
            CHECK(all(pressed(p, line, 0)) == all(p)); // no direction: nothing
        }
        for (const int line : {-1, lines}) // no such line: nothing
        {
            CHECK(all(pressed(p, line, +1)) == all(p));
        }
    }
}

static void testThePizzaFileRoundTrips()
{
    CHECK(kitchen::formatPizza(Pizza{}) ==
          "balls = 4\nweight = 265\nwater = 62\nrising = sourdough\nsalt = 3.0\n"
          "sourdough = 20\ndry yeast = 0.30\nhybrid sourdough = 30\nhybrid dry yeast = 0.20\n");
    const Pizza a = kitchen::parsePizza(kitchen::formatPizza({12, 180, 70, Rising::Hybrid}));
    CHECK(a.balls == 12 && a.ballG == 180 && a.waterPct == 70 && a.rising == Rising::Hybrid);
    const std::string dry = kitchen::formatPizza({4, 265, 62, Rising::DryYeast});
    CHECK(dry.find("rising = dry yeast\n") != std::string::npos);
    CHECK(kitchen::parsePizza(dry).rising == Rising::DryYeast);
    // A weight off the arrows' grid is kept as typed into the file.
    CHECK(kitchen::parsePizza("weight = 268\n").ballG == 268);
    // The shares, each rising's own.
    Pizza b{6, 250, 65, Rising::Hybrid};
    b.saltShare = 280;
    b.sourdoughShare = 2500;
    b.dryYeastShare = 6;
    b.hybridSourdoughShare = 3500;
    b.hybridDryYeastShare = 15;
    const std::string text = kitchen::formatPizza(b);
    CHECK(text.find("salt = 2.8\n") != std::string::npos);
    CHECK(text.find("\nsourdough = 25\n") != std::string::npos);
    CHECK(text.find("\ndry yeast = 0.06\n") != std::string::npos);
    CHECK(text.find("hybrid sourdough = 35\n") != std::string::npos);
    CHECK(text.find("hybrid dry yeast = 0.15\n") != std::string::npos);
    CHECK(kitchen::formatPizza(kitchen::parsePizza(text)) == text);
    // The file from before the shares were lines: they start where they did.
    const Pizza old = kitchen::parsePizza("balls = 6\nweight = 250\nwater = 65\nrising = hybrid\n");
    CHECK(old.saltShare == 300 && old.sourdoughShare == 2000 && old.dryYeastShare == 30 &&
          old.hybridSourdoughShare == 3000 && old.hybridDryYeastShare == 20);
    // As typed into the file: a whole percent, or with one or two decimals.
    CHECK(kitchen::parsePizza("salt = 3\n").saltShare == 300);
    CHECK(kitchen::parsePizza("salt = 2.85\n").saltShare == 285);
    CHECK(kitchen::parsePizza("dry yeast = 0.1\n").dryYeastShare == 10);
}

static void testABrokenFileReadsAsTheStartingValues()
{
    const Pizza d = kitchen::parsePizza("balls = 0\nweight = 7\nwater = x\nrising = poolish\n");
    CHECK(d.balls == 4 && d.ballG == 265 && d.waterPct == 62 && d.rising == Rising::Sourdough);
    const Pizza e = kitchen::parsePizza("");
    CHECK(e.balls == 4 && e.ballG == 265 && e.waterPct == 62 && e.rising == Rising::Sourdough);
    // One bad value: only that one is the starting value.
    const Pizza f = kitchen::parsePizza("balls = 6\nweight = 9999\nwater = 70\nrising = hybrid\n");
    CHECK(f.balls == 6 && f.ballG == 265 && f.waterPct == 70 && f.rising == Rising::Hybrid);
    const Pizza g = kitchen::parsePizza("no equals sign here\nballs=9\n  water =  55  \n");
    CHECK(g.balls == 9 && g.waterPct == 55);
    CHECK(kitchen::parsePizza("balls = 99999999999\n").balls == 4); // no overflow
}

// Each value is read up to its limits and not a step past them.
static void testTheFilesLimitsAreTheArrows()
{
    const auto reads = [](const std::string &_line) { return kitchen::parsePizza(_line + "\n"); };
    CHECK(reads("balls = 1").balls == 1 && reads("balls = 20").balls == 20);
    CHECK(reads("balls = 0").balls == 4 && reads("balls = 21").balls == 4);
    CHECK(reads("weight = 100").ballG == 100 && reads("weight = 500").ballG == 500);
    CHECK(reads("weight = 99").ballG == 265 && reads("weight = 501").ballG == 265);
    CHECK(reads("water = 50").waterPct == 50 && reads("water = 100").waterPct == 100);
    CHECK(reads("water = 49").waterPct == 62 && reads("water = 101").waterPct == 62);
    CHECK(reads("salt = 1.5").saltShare == 150 && reads("salt = 4.0").saltShare == 400);
    CHECK(reads("salt = 1.49").saltShare == 300 && reads("salt = 4.01").saltShare == 300);
    CHECK(reads("sourdough = 5").sourdoughShare == 500);
    CHECK(reads("sourdough = 50").sourdoughShare == 5000);
    CHECK(reads("sourdough = 4.99").sourdoughShare == 2000);
    CHECK(reads("sourdough = 50.01").sourdoughShare == 2000);
    CHECK(reads("dry yeast = 0.05").dryYeastShare == 5);
    CHECK(reads("dry yeast = 1.00").dryYeastShare == 100);
    CHECK(reads("dry yeast = 0.04").dryYeastShare == 30);
    CHECK(reads("dry yeast = 1.01").dryYeastShare == 30);
    CHECK(reads("hybrid sourdough = 51").hybridSourdoughShare == 3000);
    CHECK(reads("hybrid dry yeast = 0").hybridDryYeastShare == 20);
    // Not a percent at all.
    for (const std::string bad : {"3.005", "3.", ".3", "3,0", "three", "-3", "3 %", "", "3.0.0"})
    {
        CHECK(reads("salt = " + bad).saltShare == 300);
    }
}

int main()
{
    testTheRecipeIsSharesOfTheFlour();
    testTheRecipeIsAlsoAListOfParts();
    testTheHybridIsTheNotesRecipe();
    testARisingLeavesOutWhatItDoesNotUse();
    testTheSmallestAndTheLargestDough();
    testNoDoughHasAPartOfNothingOrALineTooWide();
    testTheSharesAreInTheSums();
    testTheDoughIsWetterWithSourdoughInIt();
    testAShareIsWrittenAsItsPercent();
    testTheLinesAreWhatTheRisingUses();
    testWhatTheRisingAdds();
    testTheArrowsStepAndStop();
    testTheSharesStepAndStop();
    testEachRisingRemembersItsShares();
    testTheRisingGoesRound();
    testAnArrowChangesOnlyItsLine();
    testThePizzaFileRoundTrips();
    testABrokenFileReadsAsTheStartingValues();
    testTheFilesLimitsAreTheArrows();
    return ginatest::summary("pizza");
}
