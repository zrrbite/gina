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
 *
 * The shares of the sourdough, the dry yeast and the salt are lines to
 * set, as the balls are, and each rising remembers its own.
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

// The shares of the flour, in hundredths of a percent: where each starts,
// how far it goes and its step.
constexpr int PIZZA_SOURDOUGH = 2000;        // SOURDOUGH: 20 %, as the bread
constexpr int PIZZA_DRY_YEAST = 30;          // DRY YEAST: 0.3 %
constexpr int PIZZA_HYBRID_SOURDOUGH = 3000; // HYBRID: 30 %,
constexpr int PIZZA_HYBRID_DRY_YEAST = 20;   // and 0.2 %
constexpr int PIZZA_SALT = 300;              // 3 %, whatever the rising
constexpr int PIZZA_SOURDOUGH_MIN = 500;     // 5 to 50 %, by a percent
constexpr int PIZZA_SOURDOUGH_MAX = 5000;
constexpr int PIZZA_SOURDOUGH_STEP = 100;
// 0.05 to 1 %: by 0.05 %, and below 0.1 % by 0.01 %, for a long rise (the
// notes' 48-hour dough has 0.06 %).
constexpr int PIZZA_DRY_YEAST_MIN = 5;
constexpr int PIZZA_DRY_YEAST_MAX = 100;
constexpr int PIZZA_DRY_YEAST_STEP = 5;
constexpr int PIZZA_DRY_YEAST_FINE_BELOW = 10;
constexpr int PIZZA_SALT_MIN = 150; // 1.5 to 4 %, by 0.1 %
constexpr int PIZZA_SALT_MAX = 400;
constexpr int PIZZA_SALT_STEP = 10;

// The dough, as its file keeps it. Each rising has shares of its own: the
// hybrid's sourdough is not SOURDOUGH's.
struct Pizza
{
    int balls = 4;
    int ballG = 265;
    int waterPct = 62;
    Rising rising = Rising::Sourdough;
    int saltShare = PIZZA_SALT;
    int sourdoughShare = PIZZA_SOURDOUGH;              // SOURDOUGH's
    int dryYeastShare = PIZZA_DRY_YEAST;               // DRY YEAST's
    int hybridSourdoughShare = PIZZA_HYBRID_SOURDOUGH; // the HYBRID's two
    int hybridDryYeastShare = PIZZA_HYBRID_DRY_YEAST;
};

// What there is to set: the dough, then what its rising uses, then the salt.
enum class PizzaLine
{
    Balls,
    Weight,
    Water,
    Rising,
    Sourdough,
    DryYeast,
    Salt
};
// The lines in the screen's order: six, or seven with the HYBRID.
std::vector<PizzaLine> pizzaLines(const Pizza &_p);

// The shares the dough's rising uses, in hundredths of a percent; 0 for
// what it doesn't.
int sourdoughOf(const Pizza &_p);
int dryYeastOf(const Pizza &_p);
// A share as its percent, with at least _decimals of them and as many as
// it takes to be exact: "20", "3.0", "0.30"; "20.5" for 2050 typed into
// the file.
std::string shareText(int _share, int _decimals);
// What the dough comes to with the sourdough's own flour and water
// counted, half of it each: 62 % of water and 20 % of sourdough is 65 %.
int doughHydrationPct(const Pizza &_p);

// The recipe: whole grams, rounded to the nearest, and the dry yeast in
// tenths of a gram (it is a gram or two) and in hundredths (for the little
// a long rise takes). What the rising doesn't use is 0.
struct PizzaAmounts
{
    int flourG = 0;
    int waterG = 0;
    int sourdoughG = 0;
    int yeastDg = 0;
    int yeastCg = 0;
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
// One arrow press on the _line-th of pizzaLines(): a ball, to the next
// multiple of the line's step that way, within its range; the rising goes
// round. No such line, or no direction: nothing.
void adjustPizza(Pizza &_p, int _line, int _dir);
// Its file: "balls = 4", "weight = 265", "water = 62", "rising =
// sourdough" ("dry yeast", "hybrid"), then the shares in percent: "salt =
// 3.0", "sourdough = 20", "dry yeast = 0.30", "hybrid sourdough = 30" and
// "hybrid dry yeast = 0.20", a line each. A value missing or out of range
// reads as the starting value.
std::string formatPizza(const Pizza &_p);
Pizza parsePizza(const std::string &_text);

} // namespace kitchen
