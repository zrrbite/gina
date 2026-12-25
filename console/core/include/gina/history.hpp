#pragma once

/*
 * Every finished brew, one CSV row each: the count on the screen, and the raw
 * material for more of the game later (streaks, records, cups today).
 *
 *   when,profile,dose_g,water_g,seconds,pour_s,on_time
 *   2026-11-28 16:50,Pour-over,15.4,251.0,127,103,yes
 *
 * dose_g is empty when nobody weighed it (Space, with the coffee already in).
 * pour_s is when all the water was in (empty if it never got there), and
 * on_time whether that met the pour goal (empty without a goal). Rows from
 * before those two columns existed still count as brews.
 *
 * A brew counts when it finishes. One that was abandoned doesn't: nobody
 * finished it.
 */

#include "gina/pourgoal.hpp"

#include <optional>
#include <string>
#include <vector>

namespace gina
{

struct BrewRecord
{
    std::string when;            // local time, "YYYY-MM-DD HH:MM"
    std::string profile;         // empty for a free brew
    std::optional<double> doseG; // none when nobody weighed it (Space, coffee already in)
    double waterG = 0.0;
    double seconds = 0.0;        // the whole brew; < 0 when unknown (nobody finished
                                 // it, but all the water went in, so it counts)
    std::optional<double> pourS; // all the water in, on the brew clock
    std::optional<bool> onTime;  // against the pour goal; none without one
};

// The game's numbers, from the history.
struct BrewStats
{
    int brews = 0;
    int onTime = 0;                 // brews poured on time
    int streak = 0;                 // on time in a row, up to the latest brew
    int bestStreak = 0;             // the longest such run
    std::optional<double> closestS; // the pour time nearest the middle of the goal
};

std::string historyHeader();

// One row, newline included. A comma in a profile name can't split the row.
std::string formatRecord(const BrewRecord &_r);

// The brews in a history file's text: its rows, not counting the header.
int countBrews(const std::string &_csv);

// Every row that parses, oldest first.
std::vector<BrewRecord> parseHistory(const std::string &_csv);

// "Closest" is measured against today's goal, the middle of it.
BrewStats brewStats(const std::vector<BrewRecord> &_history, const PourWindow &_goal);

} // namespace gina
