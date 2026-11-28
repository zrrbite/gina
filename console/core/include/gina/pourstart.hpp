#pragma once

/*
 * Telling a kettle pour from everything else that lands on the scale, for a
 * brew nobody started: the coffee went in, Space was forgotten, and the water
 * is going in.
 *
 * The detector keeps the level the weight last sat still at (within
 * steadyBandG for steadySeconds, as a dose must). A pour leaves that level
 * and keeps climbing, well past any dose: pourG above it. It also climbs
 * gradually, taking at least riseS from startG above the level to pourG
 * above it. A cup or the carafe set down lands all at once, and coffee stops
 * short of pourG; either settles into a new level.
 *
 * The pour started at the first reading more than startG above the level:
 * the moment the clock would have started by itself.
 */

#include <cstdint>
#include <deque>
#include <optional>

namespace gina
{

struct PourConfig
{
    double startG = 2.0;        // water this far above the level has started
    double pourG = 20.0;        // past any dose, short of a bloom
    double riseS = 1.0;         // from startG to pourG: a pour takes this long, a cup doesn't
    double steadyBandG = 0.3;   // a level stays within this...
    double steadySeconds = 2.0; // ...for this long
};

struct PourStart
{
    double t;          // when the weight first rose off the level
    double levelG;     // the level it rose from, grams since the zero
    uint32_t levelRaw; // the same level in raw counts, to zero at
};

class PourDetector
{
public:
    explicit PourDetector(const PourConfig &_config = PourConfig());

    // Start over, with the reading at _t as the level.
    void reset(double _t, double _grams, uint32_t _raw);

    // Each reading. The pour once it's clearly one; after that nothing until
    // the next reset.
    std::optional<PourStart> update(double _t, double _grams, uint32_t _raw);

private:
    struct Reading
    {
        double t;
        double grams;
        uint32_t raw;
    };

    PourConfig config_;
    Reading level_{0.0, 0.0, 0};
    std::deque<Reading> recent_; // for finding the next level
    std::optional<double> riseStart_;
    bool jumped_ = false; // got past pourG all at once: set down, not poured
    bool reported_ = false;
};

} // namespace gina
