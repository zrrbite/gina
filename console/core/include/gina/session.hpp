#pragma once

/*
 * One brew, from tare to done: what the scale reads, what was coffee, what is
 * water, and the brew clock.
 *
 *   WaitingForZero  nothing read yet; the first reading becomes the zero
 *   WaitingForDose  tared; coffee goes in, and locks once the reading is steady
 *                   and within the dose range (outside it, only by hand)
 *   Ready           the dose is locked; waiting for the first water. Coffee
 *                   added now is coffee: the dose follows it once it's still
 *   Brewing         the clock runs; water counts from the dose. Started by
 *                   the first water, it isn't sure yet: weight that settles
 *                   short of a pour was more coffee, and it goes back to Ready
 *   Done            the clock is stopped
 *
 * A clock that started by itself is called off when the weight goes back to
 * where it was: a hand leaning on the scale can climb just as a pour does,
 * but water doesn't leave again. All is then as it was before.
 *
 * The session keeps its zero in raw counts, not grams, so a calibration factor
 * that arrives after the tare (it is read from the Gina just after connecting)
 * changes the grams without moving the zero.
 *
 * Time is passed in, never read, so the session runs the same under a replay,
 * a demo and a test as it does live.
 */

#include "gina/pourstart.hpp"

#include <cstdint>
#include <deque>
#include <optional>
#include <utility>

namespace gina
{

enum class Phase
{
    WaitingForZero,
    WaitingForDose,
    Ready,
    Brewing,
    Done
};

// What Space did: "the coffee's in, brew".
enum class BrewStart
{
    NotNow,     // nothing to start: no reading yet, a dose locked, or the clock running
    DoseLocked, // the coffee on the scale is the dose, as it stands
    DoseUnknown // zeroed now with the coffee already on: no dose to weigh
};

struct SessionConfig
{
    double doseMinG = 15.0;
    double doseMaxG = 16.0;
    bool autoStart = true;        // start the clock when water first arrives
    double startThresholdG = 2.0; // water above the dose that counts as arriving
    double pourG = 20.0;          // water this far past the dose is a pour, not more coffee
    double callOffS = 60.0;       // a brew this old is one, wherever the weight goes
    double coffeeMaxG = 60.0;     // a dose past this isn't only coffee: a carafe is in it
    double minDoseG = 3.0;        // less than this is not coffee yet
    double steadyBandG = 0.3;     // a dose is steady while it stays within this...
    double steadySeconds = 2.0;   // ...for this long
};

class Session
{
public:
    explicit Session(const SessionConfig &_config = SessionConfig());

    void setConfig(const SessionConfig &_config);
    const SessionConfig &config() const;

    void setCountsPerKg(uint32_t _countsPerKg);
    uint32_t countsPerKg() const;

    // A filtered raw reading at time _now (seconds).
    void update(uint32_t _raw, double _now);

    // Zero at the latest reading and start over: dose cleared, clock cleared.
    void tare();
    // Lock whatever is on the scale as the dose, steady or not, in range or
    // not -- but not an empty scale (less than minDoseG). Returns whether it
    // locked.
    bool lockDose();
    // Space: the coffee's in, brew. Coffee on the scale locks as the dose as
    // it stands, as lockDose does. A scale zeroed with the coffee already on
    // it, or a finished brew, is zeroed now, and the brew goes on with no dose.
    // Either way the clock then waits for the water.
    BrewStart brew();
    // Let go of a brew that hasn't started (Ready: the coffee locked, no
    // water yet): back to weighing the coffee, from the same zero, so coffee
    // still on the scale is weighed again. False, and nothing changes, in any
    // other phase.
    bool unlock();
    // Start the clock by hand (auto-start off, or no dose locked yet).
    void start(double _now);
    // Stop the clock.
    void stop(double _now);
    // End an unfinished brew nobody came back to: a running clock stops, a
    // locked dose waiting for water is dropped. Either way the brew is Done
    // and abandoned() says why.
    void abandon(double _now);
    bool abandoned() const;
    // This brew's clock was started by a pour nobody announced: Space was
    // forgotten, and the water was seen going in. Its start is backdated to
    // the first water.
    bool startedByPour() const;
    // The clock is running and nobody started it: the weight did.
    bool startedByItself() const;
    // The last clock to start by itself was called off: the weight went back,
    // so it was a hand, not water.
    bool calledOff() const;

    // SCALE: from now on, just weigh. Readings move the weight and nothing
    // else: no dose locks, and no pour starts the clock. A locked dose or a
    // finished brew is let go, and the zero is kept; tare() still zeroes.
    // False, and nothing changes, while the clock runs: a brew isn't
    // SCALE's to end. While weighing, lockDose() and brew() are refused:
    // the weight is no brew's. start() ends the weighing: a brew asked for
    // by hand.
    bool weigh();
    // Brewing again: what is on the scale at _now is the level a pour would
    // rise from.
    void stopWeighing(double _now);
    bool weighing() const;

    Phase phase() const;
    bool hasReading() const;
    double net() const;
    double netCounts() const; // raw counts since tare, for calibrating // grams since tare
    std::optional<double> dose() const;
    bool doseInRange() const;
    double water() const;              // grams since the dose (since tare without one)
    double elapsed(double _now) const; // the brew clock, seconds

private:
    double grams(uint32_t _raw) const;
    void watchForPour(double _now, uint32_t _raw);
    bool steady(double _now);
    void relock();
    void remember();
    void wentBack(double _now);

    // How things stood when the clock started by itself, to go back to.
    struct Before
    {
        Phase phase;
        uint32_t zeroRaw;
        std::optional<double> dose;
        double startTime;
        double stopTime;
        bool abandoned;
        bool startedByPour;
    };

    SessionConfig config_;
    uint32_t countsPerKg_;
    Phase phase_ = Phase::WaitingForZero;
    bool hasReading_ = false;
    uint32_t lastRaw_ = 0;
    double lastTime_ = 0.0;
    uint32_t zeroRaw_ = 0;
    std::optional<double> dose_;
    std::deque<std::pair<double, double>> recent_; // (time, net grams) while dosing
    double startTime_ = 0.0;
    double stopTime_ = 0.0;
    bool abandoned_ = false;
    PourDetector pourWatch_; // while no dose is locked, and after a brew
    bool startedByPour_ = false;
    bool unsure_ = false; // the clock started by itself, and it may be coffee yet
    std::optional<Before> before_; // set while a clock that started by itself runs
    bool calledOff_ = false;
    bool weighing_ = false; // SCALE is up: the readings only move the weight
};

} // namespace gina
