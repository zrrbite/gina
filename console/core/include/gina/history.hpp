#pragma once

/*
 * Every finished brew, one CSV row each: the count on the screen, and the raw
 * material for more of the game later (streaks, records, cups today).
 *
 *   when,profile,dose_g,water_g,seconds
 *   2026-11-28 16:50,Pour-over,15.4,251.0,127
 *
 * A brew counts when it finishes. One that was abandoned doesn't: nobody
 * finished it.
 */

#include <string>

namespace gina
{

struct BrewRecord
{
    std::string when;    // local time, "YYYY-MM-DD HH:MM"
    std::string profile; // empty for a free brew
    double doseG = 0.0;
    double waterG = 0.0;
    double seconds = 0.0;
};

std::string historyHeader();

// One row, newline included. A comma in a profile name can't split the row.
std::string formatRecord(const BrewRecord &_r);

// The brews in a history file's text: its rows, not counting the header.
int countBrews(const std::string &_csv);

} // namespace gina
