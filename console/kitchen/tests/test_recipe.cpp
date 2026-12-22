/*
 * What the recipes share: the line that lists a recipe's ingredients, and
 * the ends of a file's line.
 */

#include "check.hpp"
#include "kitchen/recipe.hpp"

#include <string>

static const std::string DOT = " \xC2\xB7 ";

static void testTheLineListsTheParts()
{
    CHECK(kitchen::partsLine({}) == "");
    CHECK(kitchen::partsLine({{"500", "flour"}}) == "500 g flour");
    CHECK(kitchen::partsLine({{"500", "flour"}, {"375", "water"}, {"1.1", "dry yeast"}}) ==
          "500 g flour" + DOT + "375 g water" + DOT + "1.1 g dry yeast");
}

static void testTheBlanksEitherSideGo()
{
    CHECK(kitchen::trimmed("  flour \t\r") == "flour");
    CHECK(kitchen::trimmed("dry yeast") == "dry yeast"); // the one inside stays
    CHECK(kitchen::trimmed(" \t ") == "");
    CHECK(kitchen::trimmed("") == "");
}

int main()
{
    testTheLineListsTheParts();
    testTheBlanksEitherSideGo();
    return ginatest::summary("recipe");
}
