#pragma once

/*
 * A pizza dough, worked out from its balls: so many, of such a weight, at
 * a hydration, risen by liquid sourdough, instant dry yeast or both (the
 * hybrid). As in sourdough.hpp, everything is a share of the flour
 * weighed: the sourdough's own flour and water are not counted. There the
 * flour is typed and the rest follows; here the dough is known, and the
 * flour follows too:
 *
 *   flour = dough / (1 + water + sourdough + dry yeast + salt)
 */

#include "kitchen/recipe.hpp"

#include <string>
#include <vector>

namespace kitchen
{

// What makes the dough rise.
enum class Rising
{
    Sourdough, // liquid sourdough
    DryYeast,  // instant dry yeast
    Hybrid     // both: the yeast for the rise, the sourdough for the taste
};

constexpr int PIZZA_BALLS_MIN = 1;
constexpr int PIZZA_BALLS_MAX = 20;
constexpr int PIZZA_BALL_MIN_G = 100;
constexpr int PIZZA_BALL_MAX_G = 500;
constexpr int PIZZA_BALL_STEP_G = 5;
constexpr int PIZZA_WATER_MIN_PCT = 50;
constexpr int PIZZA_WATER_MAX_PCT = 100;
// The lines to set, in the screen's order: BALLS, WEIGHT, WATER, RISING.
constexpr int PIZZA_LINES = 4;

// The shares of the flour, in hundredths of a percent.
constexpr int PIZZA_SOURDOUGH = 2000;        // SOURDOUGH: 20 %, as the bread
constexpr int PIZZA_DRY_YEAST = 30;          // DRY YEAST: 0.3 %
constexpr int PIZZA_HYBRID_SOURDOUGH = 3000; // HYBRID: 30 %,
constexpr int PIZZA_HYBRID_DRY_YEAST = 20;   // and 0.2 %
constexpr int PIZZA_SALT = 300;              // 3 %, whatever the rising

// The dough, as its file keeps it.
struct Pizza
{
    int balls = 4;
    int ballG = 265;
    int waterPct = 62;
    Rising rising = Rising::Sourdough;
};

// The recipe: whole grams, rounded to the nearest, and the dry yeast in
// tenths of a gram (it is a gram or two). What the rising doesn't use is 0.
struct PizzaAmounts
{
    int flourG = 0;
    int waterG = 0;
    int sourdoughG = 0;
    int yeastDg = 0;
    int saltG = 0;
};

int doughG(const Pizza &_p); // the balls times the weight of each
PizzaAmounts pizzaAmounts(const Pizza &_p);
// The recipe, an ingredient at a time: the flour, the water, what the
// rising uses of the sourdough and the dry yeast, and the salt.
std::vector<Part> pizzaParts(const Pizza &_p);
// "543 g flour · 337 g water · 163 g sourdough · 1.1 g dry yeast · 16 g salt",
// without what the rising doesn't use.
std::string pizzaLine(const Pizza &_p);
std::string risingName(Rising _r); // "SOURDOUGH", "DRY YEAST", "HYBRID"
// What the rising puts in: "163 g sourdough · 1.1 g dry yeast".
std::string risingAdds(const Pizza &_p);
// One arrow press on a line (0 BALLS, 1 WEIGHT, 2 WATER, 3 RISING): a ball,
// to the next multiple of 5 g that way, a percent, within their ranges; the
// rising goes round. No such line, or no direction: nothing.
void adjustPizza(Pizza &_p, int _line, int _dir);
// Its file: "balls = 4", "weight = 265", "water = 62" and "rising =
// sourdough" ("dry yeast", "hybrid"), a line each. A value missing or out
// of range reads as the starting value.
std::string formatPizza(const Pizza &_p);
Pizza parsePizza(const std::string &_text);

} // namespace kitchen
