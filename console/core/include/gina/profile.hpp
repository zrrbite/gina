#pragma once

/*
 * Brew profiles: recipes as steps, and the runner that walks through one.
 *
 * docs/brew-profiles.md is the definition. A step ends one of three ways:
 *   - a pour, when the water reaches its target (within the tolerance);
 *   - a wait, when the brew clock reaches its time;
 *   - anything the Gina can't sense -- the valve, a stir, the drawdown -- on
 *     a tap.
 * Pour targets are cumulative grams of water; wait times are brew-clock times.
 */

#include <cstddef>
#include <string>
#include <vector>

namespace gina
{

enum class Action
{
    Valve,
    Pour,
    Wait,
    Stir,
    Drawdown,
    Note
};

struct Step
{
    Action action = Action::Note;
    int closedPct = 0; // Valve: 0 fully open .. 100 fully closed
    double toG = 0.0;  // Pour: cumulative water
    double untilS = 0; // Wait: brew-clock time
    double byS = -1;   // Pour: guidance only, never enforced; < 0 for none
    std::string label; // shown after the step, e.g. "bloom"
};

struct Profile
{
    std::string name;
    std::string method; // pour-over, immersion, hybrid, cold-drip
    double doseMinG = 15.0;
    double doseMaxG = 16.0;
    double waterG = 250.0;
    int tempC = 94;
    std::string grind;
    std::vector<Step> steps;
};

// The starter set from docs/brew-profiles.md (cold drip is still a sketch).
const std::vector<Profile> &builtinProfiles();

// A profile by number (1-based, as listed) or by case-insensitive name prefix;
// nullptr when nothing matches.
const Profile *findProfile(const std::string &_key);

// Whether the pour goal's time is worth racing: a free brew and a pour-over
// are poured all the way, an immersion goes in at once and waits.
bool pourIsTimed(const Profile *_profile);

bool endsOnTap(const Step &_step);

// "Pour to 150 g by 1:15", "Close the valve", "Wait until 0:40".
std::string describe(const Step &_step);

// "m:ss", for brew-clock times.
std::string clockLabel(double _seconds);

class ProfileRunner
{
public:
    // nullptr: a free brew, no steps.
    explicit ProfileRunner(const Profile *_profile = nullptr);

    const Profile *profile() const;

    // Back to the first step.
    void reset();

    // Complete every step the readings now allow: pours by water, waits by
    // the clock (only while it runs). Stops at the first step still pending.
    void update(double _water, double _elapsed, bool _clockRunning, double _toleranceG);

    // Complete the current step if it ends on a tap. Returns whether it did.
    // Call update() after, so steps the readings already satisfy follow at once.
    bool confirm();

    bool waitingForTap() const;
    bool done() const;
    std::size_t index() const; // the current step; == the step count when done

    // What the colour compares against: the current pour's target, or the
    // last pour's before it, or the first pour's after it. A free brew or a
    // profile without pours gives _freeTarget.
    double target(double _freeTarget) const;

private:
    const Profile *profile_;
    std::size_t index_ = 0;
};

} // namespace gina
