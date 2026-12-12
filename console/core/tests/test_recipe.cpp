/*
 * The sizes a free brew comes in: four amounts of water, and the ratio.
 */

#include "check.hpp"
#include "gina/recipe.hpp"

using gina::brewSize;
using gina::brewWater;

// A size is that much water, with the coffee it takes, from the settings
// (250 g, 15-16 g): the water, half as much again, twice it, three times it.
static void testTheSizesAreAmountsOfWater()
{
    const auto small = brewSize(0, 250.0, 15.0, 16.0);
    NEAR(small.waterG, 250.0, 1e-9);
    NEAR(small.doseMinG, 15.0, 1e-9);
    NEAR(small.doseMaxG, 16.0, 1e-9);
    CHECK(!small.byRatio);
    const auto middle = brewSize(1, 250.0, 15.0, 16.0);
    NEAR(middle.waterG, 375.0, 1e-9);
    NEAR(middle.doseMinG, 22.5, 1e-9);
    NEAR(middle.doseMaxG, 24.0, 1e-9);
    const auto large = brewSize(2, 250.0, 15.0, 16.0);
    NEAR(large.waterG, 500.0, 1e-9);
    NEAR(large.doseMinG, 30.0, 1e-9);
    NEAR(large.doseMaxG, 32.0, 1e-9);
    const auto largest = brewSize(3, 250.0, 15.0, 16.0);
    NEAR(largest.waterG, 750.0, 1e-9);
    NEAR(largest.doseMinG, 45.0, 1e-9);
    NEAR(largest.doseMaxG, 48.0, 1e-9);
    CHECK(!largest.byRatio);
    CHECK(gina::WATER_SIZES == 4);
    CHECK(gina::BREW_SIZES == 5);
}

// Whatever the coffee weighs, a size's water is the size's: more coffee (an
// updose, or 16 g in a wet filter weighing 20 g) makes it stronger, not more.
static void testTheCoffeeDoesNotMoveASizesWater()
{
    const auto small = brewSize(0, 250.0, 15.0, 16.0);
    NEAR(brewWater(small, 15.0), 250.0, 1e-9);
    NEAR(brewWater(small, 18.0), 250.0, 1e-9); // an updose
    NEAR(brewWater(small, 20.0), 250.0, 1e-9); // 16 g in a wet filter
    NEAR(brewWater(small, std::nullopt), 250.0, 1e-9);
    NEAR(brewWater(brewSize(2, 250.0, 15.0, 16.0), 18.0), 500.0, 1e-9);
    NEAR(brewWater(brewSize(3, 250.0, 15.0, 16.0), 50.0), 750.0, 1e-9);
}

// The last, RATIO: the water follows the coffee weighed, 125 g for every
// 7.5 g, to whole grams. Its coffee guidance is the first size's.
static void testTheRatioFollowsTheCoffee()
{
    const auto ratio = brewSize(4, 250.0, 15.0, 16.0);
    CHECK(ratio.byRatio);
    NEAR(ratio.doseMinG, 15.0, 1e-9);
    NEAR(ratio.doseMaxG, 16.0, 1e-9);
    NEAR(brewWater(ratio, 7.5), 125.0, 1e-9); // Martin's 7.5 g to 125 g
    NEAR(brewWater(ratio, 15.0), 250.0, 1e-9);
    NEAR(brewWater(ratio, 16.0), 267.0, 1e-9);
    NEAR(brewWater(ratio, 20.0), 333.0, 1e-9);
    // The ratio is its own: not the water setting's over the coffee's.
    NEAR(brewWater(brewSize(4, 300.0, 15.0, 16.0), 15.0), 250.0, 1e-9);
}

// Before any coffee is weighed, or with the scale zeroed with the coffee in,
// RATIO stands in with the water setting.
static void testTheRatioWithNoCoffeeWeighedIsTheWaterSetting()
{
    NEAR(brewWater(brewSize(4, 250.0, 15.0, 16.0), std::nullopt), 250.0, 1e-9);
    NEAR(brewSize(4, 250.0, 15.0, 16.0).waterG, 250.0, 1e-9);
}

// An index off either end is the nearest size.
static void testAnIndexOffTheEndIsTheNearestSize()
{
    NEAR(brewSize(-1, 250.0, 15.0, 16.0).waterG, 250.0, 1e-9);
    CHECK(brewSize(9, 250.0, 15.0, 16.0).byRatio);
}

int main()
{
    testTheSizesAreAmountsOfWater();
    testTheCoffeeDoesNotMoveASizesWater();
    testTheRatioFollowsTheCoffee();
    testTheRatioWithNoCoffeeWeighedIsTheWaterSetting();
    testAnIndexOffTheEndIsTheNearestSize();
    return ginatest::summary("recipe");
}
