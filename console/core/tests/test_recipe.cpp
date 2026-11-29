/*
 * The water follows the coffee that actually went in.
 */

#include "check.hpp"
#include "gina/recipe.hpp"

using gina::waterFor;

// The recipe is a ratio: the size's water for the least coffee in its range
// (250 g for 15 g, so 16.67 to 1), and the water follows the coffee by it.
static void testTheWaterIsTheCoffeeTimesTheRatio()
{
    NEAR(waterFor(250.0, 15.0, 16.0, 15.0), 250.0, 1e-9);
    NEAR(waterFor(250.0, 15.0, 16.0, 7.5), 125.0, 1e-9); // Martin's 7.5 g to 125 g
    NEAR(waterFor(250.0, 15.0, 16.0, 15.4), 257.0, 1e-9);
    NEAR(waterFor(250.0, 15.0, 16.0, 16.0), 267.0, 1e-9);
    NEAR(waterFor(250.0, 15.0, 16.0, 18.0), 300.0, 1e-9);
    NEAR(waterFor(250.0, 15.0, 16.0, 14.0), 233.0, 1e-9);
}

static void testTheRatioIsTheSameAtEverySize()
{
    NEAR(waterFor(500.0, 30.0, 32.0, 30.0), 500.0, 1e-9);
    NEAR(waterFor(500.0, 30.0, 32.0, 18.0), 300.0, 1e-9); // the wrong size chosen: no matter
    NEAR(waterFor(375.0, 22.5, 24.0, 18.0), 300.0, 1e-9);
}

static void testCoffeeNobodyWeighedGetsTheSizesWater()
{
    NEAR(waterFor(250.0, 15.0, 16.0, std::nullopt), 250.0, 1e-9);
    NEAR(waterFor(250.0, 0.0, 0.0, 18.0), 250.0, 1e-9); // no range to go by
}

int main()
{
    testTheWaterIsTheCoffeeTimesTheRatio();
    testTheRatioIsTheSameAtEverySize();
    testCoffeeNobodyWeighedGetsTheSizesWater();
    return ginatest::summary("recipe");
}
