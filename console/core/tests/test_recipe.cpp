/*
 * The water follows the coffee that actually went in.
 */

#include "check.hpp"
#include "gina/recipe.hpp"

using gina::waterFor;

static void testInTheRangeTheWaterIsTheSizes()
{
    NEAR(waterFor(250.0, 15.0, 16.0, 15.0), 250.0, 1e-9);
    NEAR(waterFor(250.0, 15.0, 16.0, 15.4), 250.0, 1e-9);
    NEAR(waterFor(250.0, 15.0, 16.0, 16.0), 250.0, 1e-9);
    NEAR(waterFor(500.0, 30.0, 32.0, 31.0), 500.0, 1e-9);
}

static void testMoreCoffeeGetsMoreWater()
{
    NEAR(waterFor(250.0, 15.0, 16.0, 18.0), 281.0, 1e-9); // 250 * 18 / 16, to whole grams
    NEAR(waterFor(250.0, 15.0, 16.0, 16.1), 252.0, 1e-9); // just over: just more
    NEAR(waterFor(500.0, 30.0, 32.0, 36.0), 563.0, 1e-9);
}

static void testLessCoffeeGetsLessWater()
{
    NEAR(waterFor(250.0, 15.0, 16.0, 14.0), 233.0, 1e-9); // 250 * 14 / 15
    NEAR(waterFor(250.0, 15.0, 16.0, 7.5), 125.0, 1e-9);
}

static void testCoffeeNobodyWeighedGetsTheSizesWater()
{
    NEAR(waterFor(250.0, 15.0, 16.0, std::nullopt), 250.0, 1e-9);
    NEAR(waterFor(250.0, 0.0, 0.0, 18.0), 250.0, 1e-9); // no range to go by
}

int main()
{
    testInTheRangeTheWaterIsTheSizes();
    testMoreCoffeeGetsMoreWater();
    testLessCoffeeGetsLessWater();
    testCoffeeNobodyWeighedGetsTheSizesWater();
    return ginatest::summary("recipe");
}
