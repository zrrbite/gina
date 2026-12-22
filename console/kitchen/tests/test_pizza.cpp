/*
 * A pizza dough, worked out from its balls: the recipe as shares of the
 * flour, the three risings, the arrows' steps and its file.
 */

#include "check.hpp"
#include "kitchen/pizza.hpp"

#include <string>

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
    CHECK(kitchen::pizzaLine({1, 100, 62, Rising::DryYeast}) ==
          "60 g flour" + DOT + "38 g water" + DOT + "0.2 g dry yeast" + DOT + "2 g salt");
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

static void testAnArrowChangesOnlyItsLine()
{
    const Pizza p{};
    for (int line = 0; line < kitchen::PIZZA_LINES; ++line)
    {
        const Pizza q = pressed(p, line, +1);
        CHECK((q.balls != p.balls) == (line == 0));
        CHECK((q.ballG != p.ballG) == (line == 1));
        CHECK((q.waterPct != p.waterPct) == (line == 2));
        CHECK((q.rising != p.rising) == (line == 3));
        const Pizza still = pressed(p, line, 0); // no direction: nothing
        CHECK(still.balls == p.balls && still.ballG == p.ballG && still.waterPct == p.waterPct &&
              still.rising == p.rising);
    }
    for (const int line : {-1, kitchen::PIZZA_LINES}) // no such line: nothing
    {
        const Pizza q = pressed(p, line, +1);
        CHECK(q.balls == p.balls && q.ballG == p.ballG && q.waterPct == p.waterPct &&
              q.rising == p.rising);
    }
}

static void testThePizzaFileRoundTrips()
{
    CHECK(kitchen::formatPizza(Pizza{}) ==
          "balls = 4\nweight = 265\nwater = 62\nrising = sourdough\n");
    const Pizza a = kitchen::parsePizza(kitchen::formatPizza({12, 180, 70, Rising::Hybrid}));
    CHECK(a.balls == 12 && a.ballG == 180 && a.waterPct == 70 && a.rising == Rising::Hybrid);
    const std::string dry = kitchen::formatPizza({4, 265, 62, Rising::DryYeast});
    CHECK(dry.find("rising = dry yeast\n") != std::string::npos);
    CHECK(kitchen::parsePizza(dry).rising == Rising::DryYeast);
    // A weight off the arrows' grid is kept as typed into the file.
    CHECK(kitchen::parsePizza("weight = 268\n").ballG == 268);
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
}

int main()
{
    testTheRecipeIsSharesOfTheFlour();
    testTheRecipeIsAlsoAListOfParts();
    testTheHybridIsTheNotesRecipe();
    testARisingLeavesOutWhatItDoesNotUse();
    testTheSmallestAndTheLargestDough();
    testWhatTheRisingAdds();
    testTheArrowsStepAndStop();
    testTheRisingGoesRound();
    testAnArrowChangesOnlyItsLine();
    testThePizzaFileRoundTrips();
    testABrokenFileReadsAsTheStartingValues();
    testTheFilesLimitsAreTheArrows();
    return ginatest::summary("pizza");
}
