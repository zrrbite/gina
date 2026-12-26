#pragma once

/*
 * A sourdough bake: the recipe, worked out from the flour typed, and its
 * steps, each an ordinary timer from timers.hpp. Everything is a share of
 * the flour: the sourdough's own flour and water are not counted (Martin:
 * "it also varies a bit"). Nothing here reads a clock: every call is given
 * the time, in Unix seconds, so a bake saved to its file means the same
 * after a restart.
 */

#include "kitchen/recipe.hpp"
#include "kitchen/timers.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace kitchen
{

constexpr int SOURDOUGH_PCT = 20;
constexpr int SALT_PCT = 2;
constexpr int FLOUR_MIN_G = 100;
constexpr int FLOUR_MAX_G = 5000;
constexpr int FLOUR_STEP_G = 50;
constexpr int WATER_MIN_PCT = 50;
constexpr int WATER_MAX_PCT = 120;
// A bake with no step for this long was put in the fridge without saying so.
constexpr double BAKE_FORGOTTEN_S = 12 * 3600.0;

// The rest of the recipe, in whole grams, rounded to the nearest.
struct Amounts
{
    int waterG = 0;
    int sourdoughG = 0;
    int saltG = 0;
};
Amounts amounts(int _flourG, int _waterPct);
// The recipe, an ingredient at a time: the flour, the water, the sourdough
// and the salt.
std::vector<Part> amountsParts(int _flourG, int _waterPct);
// "500 g flour · 375 g water · 100 g sourdough · 10 g salt"
std::string amountsLine(int _flourG, int _waterPct);
// One arrow press: to the next multiple of 50 g that way (333 goes to 350 or
// 300), within 100 to 5000 g.
int adjustFlour(int _g, int _dir);
// One arrow press: a percent, within 50 to 120.
int adjustWater(int _pct, int _dir);
// A typed amount: digits, then _unit or nothing ("650", "650g", "78%").
// Empty unless it's a whole number from _min to _max.
std::optional<int> parseAmount(const std::string &_text, const std::string &_unit, int _min,
                               int _max);

// The steps, in their order. Any can be started at any time: skipping one
// is starting a later one.
enum class BakeStep
{
    Preferment,
    FirstStretch,
    CoilFold,
    ColdRetard // ends the bake; it has no timer
};
constexpr int BAKE_STEPS = 4;
std::string stepName(BakeStep _s); // "PREFERMENT", "FIRST STRETCH", "COIL FOLD", "COLD RETARD"
int stepMinutes(BakeStep _s);      // 20, 30, 60; 0 for COLD RETARD
// What comes after a step's timer ends: COIL FOLD again after a fold.
BakeStep stepAfter(BakeStep _s);
// Which step a timer is, by its title: "PREFERMENT", "FIRST STRETCH" or
// "COIL FOLD <n>". Empty for any other title.
std::optional<BakeStep> bakeStepOf(const std::string &_title);
// Whether a timer is a step of a bake, this one's or the phone's, whose steps
// ring here under names of their own: "BREAD PREFERMENT", "BREAD STRETCH",
// "BREAD FOLD <n>".
bool isBread(const std::string &_title);
// Where the bake's running timer is in _timers; empty if none runs.
std::optional<std::size_t> bakeTimer(const std::vector<Timer> &_timers);

// The recipe and the bake under way, as its file keeps them.
struct Bake
{
    int flourG = 500;
    int waterPct = 75;
    int folds = 0;                // the coil folds counted in the bake under way
    std::optional<BakeStep> next; // the cursor's step; empty: no bake under way
    double lastAt = 0.0;          // when a step last started, ended or was removed
};
// A step started at _now: the title of its timer, "COIL FOLD 3" for the
// third fold. Never given COLD RETARD, which ends the bake instead.
std::string startStep(Bake &_b, BakeStep _step, double _now);
// The bake's timer for _step ended at _at: the cursor goes to the next step.
void stepEnded(Bake &_b, BakeStep _step, double _at);
// Its timer was removed: a fold that's removed isn't counted.
void stepRemoved(Bake &_b, BakeStep _step, double _now);
// COLD RETARD: no bake under way, and the flour and water stay.
void endBake(Bake &_b);
// A bake forgotten in the fridge: true, and the bake ended, if one is under
// way, none of its timers runs and nothing happened for BAKE_FORGOTTEN_S.
bool expireBake(Bake &_b, bool _running, double _now);
// Its file: "flour = 500", "water = 75", "folds = 0", "next = none" and
// "last = 0", a line each. A value missing or out of range reads as the
// default.
std::string formatBake(const Bake &_b);
Bake parseBake(const std::string &_text);

} // namespace kitchen
