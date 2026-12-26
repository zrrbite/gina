/*
 * A sourdough bake: its amounts as shares of the flour, its steps, and the
 * bake under way (the folds, where the cursor comes back to, its file).
 */

#include "check.hpp"
#include "kitchen/sourdough.hpp"

static void testTheAmountsAreSharesOfTheFlour()
{
    const kitchen::Amounts a = kitchen::amounts(500, 75);
    CHECK(a.waterG == 375 && a.sourdoughG == 100 && a.saltG == 10);
    CHECK(kitchen::amountsLine(500, 75) ==
          "500 g flour \xC2\xB7 375 g water \xC2\xB7 100 g sourdough \xC2\xB7 10 g salt");
}

// The recipe an ingredient at a time, as the screen's column has it.
static void testTheAmountsAreAlsoAListOfParts()
{
    const std::vector<kitchen::Part> parts = kitchen::amountsParts(500, 75);
    CHECK(parts.size() == 4);
    CHECK(kitchen::partsLine(parts) == kitchen::amountsLine(500, 75));
    CHECK(parts.size() == 4 && parts[0].grams == "500" && parts[0].name == "flour");
    CHECK(parts.size() == 4 && parts[3].grams == "10" && parts[3].name == "salt");
}

static void testTheAmountsRoundToWholeGrams()
{
    const kitchen::Amounts a = kitchen::amounts(333, 75);
    CHECK(a.waterG == 250 && a.sourdoughG == 67 && a.saltG == 7);
    const kitchen::Amounts b = kitchen::amounts(550, 75); // 412.5
    CHECK(b.waterG == 413 && b.sourdoughG == 110 && b.saltG == 11);
}

static void testTheArrowsStepAndStop()
{
    CHECK(kitchen::adjustFlour(500, +1) == 550);
    CHECK(kitchen::adjustFlour(333, +1) == 350);
    CHECK(kitchen::adjustFlour(333, -1) == 300);
    CHECK(kitchen::adjustFlour(100, -1) == 100);
    CHECK(kitchen::adjustFlour(5000, +1) == 5000);
    CHECK(kitchen::adjustWater(75, -1) == 74);
    CHECK(kitchen::adjustWater(120, +1) == 120);
    CHECK(kitchen::adjustWater(50, -1) == 50);
}

static void testATypedAmountIsAWholeNumberInRange()
{
    CHECK(kitchen::parseAmount("650", "g", 100, 5000) == 650);
    CHECK(kitchen::parseAmount("650g", "g", 100, 5000) == 650);
    CHECK(kitchen::parseAmount("78%", "%", 50, 120) == 78);
    CHECK(!kitchen::parseAmount("99", "g", 100, 5000));
    CHECK(!kitchen::parseAmount("6.5", "g", 100, 5000));
    CHECK(!kitchen::parseAmount("abc", "g", 100, 5000));
    CHECK(!kitchen::parseAmount("", "g", 100, 5000));
    CHECK(!kitchen::parseAmount("g", "g", 100, 5000));
    CHECK(!kitchen::parseAmount("99999999999", "g", 100, 5000)); // no overflow
}

static void testTheStepsAndTheirTimes()
{
    using kitchen::BakeStep;
    CHECK(kitchen::stepName(BakeStep::Preferment) == "PREFERMENT" &&
          kitchen::stepMinutes(BakeStep::Preferment) == 20);
    CHECK(kitchen::stepName(BakeStep::FirstStretch) == "FIRST STRETCH" &&
          kitchen::stepMinutes(BakeStep::FirstStretch) == 30);
    CHECK(kitchen::stepName(BakeStep::CoilFold) == "COIL FOLD" &&
          kitchen::stepMinutes(BakeStep::CoilFold) == 60);
    CHECK(kitchen::stepName(BakeStep::ColdRetard) == "COLD RETARD" &&
          kitchen::stepMinutes(BakeStep::ColdRetard) == 0);
    CHECK(kitchen::stepAfter(BakeStep::Preferment) == BakeStep::FirstStretch);
    CHECK(kitchen::stepAfter(BakeStep::FirstStretch) == BakeStep::CoilFold);
    CHECK(kitchen::stepAfter(BakeStep::CoilFold) == BakeStep::CoilFold);
}

static void testATimersTitleSaysItsStep()
{
    using kitchen::BakeStep;
    CHECK(kitchen::bakeStepOf("PREFERMENT") == BakeStep::Preferment);
    CHECK(kitchen::bakeStepOf("FIRST STRETCH") == BakeStep::FirstStretch);
    CHECK(kitchen::bakeStepOf("COIL FOLD 3") == BakeStep::CoilFold);
    CHECK(!kitchen::bakeStepOf("COIL FOLD"));
    CHECK(!kitchen::bakeStepOf("COIL FOLD X"));
    CHECK(!kitchen::bakeStepOf("COLD RETARD")); // it never has a timer
    CHECK(!kitchen::bakeStepOf("OVEN"));
    // The phone's steps ring here under names of their own.
    for (const char *t :
         {"COIL FOLD 2", "PREFERMENT", "BREAD FOLD 1", "BREAD STRETCH", "BREAD PREFERMENT"})
    {
        CHECK(kitchen::isBread(t));
    }
    CHECK(!kitchen::isBread("BREAD") && !kitchen::isBread("BREAD FOLD ") &&
          !kitchen::isBread("OVEN"));
    CHECK(kitchen::bakeTimer({{"OVEN", 600, 10.0}, {"COIL FOLD 2", 3600, 20.0}}) == 1u);
    CHECK(!kitchen::bakeTimer({{"OVEN", 600, 10.0}}));
}

static void testTheFoldsAreNumbered()
{
    using kitchen::BakeStep;
    kitchen::Bake b;
    CHECK(kitchen::startStep(b, BakeStep::CoilFold, 100.0) == "COIL FOLD 1");
    CHECK(kitchen::startStep(b, BakeStep::CoilFold, 200.0) == "COIL FOLD 2"); // early
    CHECK(b.folds == 2);
    kitchen::stepRemoved(b, BakeStep::CoilFold, 300.0);
    CHECK(b.folds == 1 && b.lastAt == 300.0);
    CHECK(kitchen::startStep(b, BakeStep::CoilFold, 400.0) == "COIL FOLD 2");
    CHECK(kitchen::startStep(b, BakeStep::Preferment, 500.0) == "PREFERMENT");
    CHECK(b.folds == 2 && b.next == BakeStep::Preferment && b.lastAt == 500.0);
}

static void testAnEndedStepPointsAtTheNext()
{
    using kitchen::BakeStep;
    kitchen::Bake b;
    CHECK(!b.next);
    kitchen::startStep(b, BakeStep::Preferment, 0.0);
    CHECK(b.next == BakeStep::Preferment);
    kitchen::stepEnded(b, BakeStep::Preferment, 1200.0);
    CHECK(b.next == BakeStep::FirstStretch && b.lastAt == 1200.0);
    kitchen::stepEnded(b, BakeStep::CoilFold, 9000.0);
    CHECK(b.next == BakeStep::CoilFold);
}

static void testColdRetardEndsTheBakeButKeepsTheRecipe()
{
    kitchen::Bake b;
    b.flourG = 650;
    b.waterPct = 78;
    kitchen::startStep(b, kitchen::BakeStep::CoilFold, 10.0);
    kitchen::endBake(b);
    CHECK(b.folds == 0 && !b.next && b.lastAt == 0.0);
    CHECK(b.flourG == 650 && b.waterPct == 78);
}

static void testAForgottenBakeEndsAfterTwelveHours()
{
    kitchen::Bake b;
    kitchen::startStep(b, kitchen::BakeStep::CoilFold, 0.0);
    kitchen::stepEnded(b, kitchen::BakeStep::CoilFold, 3600.0);
    CHECK(!kitchen::expireBake(b, false, 3600.0 + 12 * 3600.0 - 1.0));
    CHECK(!kitchen::expireBake(b, true, 3600.0 + 13 * 3600.0)); // one of its timers runs
    CHECK(kitchen::expireBake(b, false, 3600.0 + 12 * 3600.0));
    CHECK(b.folds == 0 && !b.next);
    CHECK(!kitchen::expireBake(b, false, 1e9)); // none under way
}

static void testTheBakeFileRoundTrips()
{
    CHECK(kitchen::formatBake(kitchen::Bake{}) ==
          "flour = 500\nwater = 75\nfolds = 0\nnext = none\nlast = 0\n");
    kitchen::Bake b;
    b.flourG = 650;
    b.waterPct = 78;
    b.folds = 3;
    b.next = kitchen::BakeStep::FirstStretch;
    b.lastAt = 1797708736.0;
    const kitchen::Bake c = kitchen::parseBake(kitchen::formatBake(b));
    CHECK(c.flourG == 650 && c.waterPct == 78 && c.folds == 3 &&
          c.next == kitchen::BakeStep::FirstStretch && c.lastAt == 1797708736.0);
    const kitchen::Bake d =
        kitchen::parseBake("flour = 99999\nwater = x\nfolds = -2\nnext = bulk\n");
    CHECK(d.flourG == 500 && d.waterPct == 75 && d.folds == 0 && !d.next);
    CHECK(kitchen::parseBake("").flourG == 500);
}

int main()
{
    testTheAmountsAreSharesOfTheFlour();
    testTheAmountsAreAlsoAListOfParts();
    testTheAmountsRoundToWholeGrams();
    testTheArrowsStepAndStop();
    testATypedAmountIsAWholeNumberInRange();
    testTheStepsAndTheirTimes();
    testATimersTitleSaysItsStep();
    testTheFoldsAreNumbered();
    testAnEndedStepPointsAtTheNext();
    testColdRetardEndsTheBakeButKeepsTheRecipe();
    testAForgottenBakeEndsAfterTwelveHours();
    testTheBakeFileRoundTrips();
    return ginatest::summary("sourdough");
}
