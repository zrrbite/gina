#pragma once

/*
 * The proofing box's temperature in the top bar
 * (docs/superpowers/specs/2026-12-26-proofing-box-design.md).
 * tools/proofing.py asks the box's server; this reads what it says and words
 * it for the screen, so all of it can be tested.
 */

#include "kitchen/ask.hpp"

#include <optional>
#include <string>

namespace kitchen
{

struct Proofing
{
    enum class State
    {
        Ok,
        Fault, // the sensor says what can't be
        Silent // nothing from it for a minute
    };
    State state = State::Silent;
    double celsius = 0.0; // when Ok
    double low = 0.0;     // the range the dough wants
    double high = 0.0;
};

// The script's line, "<ok|fault|silent>\t<degrees C, or ->\t<low>\t<high>":
// the first line, and nothing but those four. Anything else is none.
std::optional<Proofing> parseProofing(const std::string &_out);

// The top bar's text: "proof 26.9°", "proof 24.2° cold", "proof 28.6° warm",
// "proof sensor fault" or "proof silent".
std::string proofingText(const Proofing &_p);

// Whether that is something to see to: anything but a temperature in its
// range. Judged on the tenth that is shown, so 25.0 is never called cold.
bool proofingWrong(const Proofing &_p);

// Whether it is colder than the dough wants, judged the same way.
bool proofingCold(const Proofing &_p);

// Whether it is warmer than the dough wants: fresh hot water can do that.
bool proofingWarm(const Proofing &_p);

// When to tell the phone that the box is too cold: while a bake is under way,
// once it has been cold for COLD_S (a lid lifted for a fold isn't that), and
// once for each time it gets cold. _now is any clock that only goes forward.
// Too warm is told the same way, by a watch of its own: one watch, one of the
// two.
class ColdWatch
{
public:
    static constexpr double COLD_S = 600.0;
    // After a step's timer has rung the next is awaited: still a bake. Longer
    // than this and the dough may be in the fridge: the phone doesn't say.
    static constexpr double RANG_S = 1800.0;

    // A reading, and whether a step runs or the bake says it's under way.
    // True: tell the phone now.
    bool cold(double _now, const Proofing &_p, bool _baking);
    // The same for a box that is too warm.
    bool warm(double _now, const Proofing &_p, bool _baking);
    // The timer of a step has rung.
    void rang(double _now);
    // Whether something is in the box, as far as is known: see RANG_S.
    bool on(double _now, bool _baking) const;

private:
    static constexpr double GAP_S = 300.0; // longer without one, nothing is known of between

    bool out(double _now, const Proofing &_p, bool _baking, bool _out);

    std::optional<double> coldSince_;
    std::optional<double> rightSince_;
    std::optional<double> rangAt_;
    double last_ = 0.0;
    bool told_ = false;
};

// When to tell the phone that the box has reached NEAR_C, on its way to too
// warm: while something is in the box, at the first reading that shows it (no
// wait: it is a word in time), and once until it has been AGAIN_C below. A box
// whose range ends at NEAR_C or under is never told so: too warm says it.
class NearWatch
{
public:
    static constexpr double NEAR_C = 27.0;
    static constexpr double AGAIN_C = 0.5;

    // A reading, and whether something is in the box. True: tell the phone now.
    bool near(const Proofing &_p, bool _on);

private:
    bool told_ = false;
};

// When to tell the phone that nothing is known of the box: the computer its
// sensor is on sleeps or is off, the sensor is silent, or says what can't be.
// While something is in the box, after SILENT_S without a temperature, and
// once until they have been back for as long.
class SilentWatch
{
public:
    static constexpr double SILENT_S = 600.0;

    // A temperature came.
    void heard(double _now);
    // Now and then. True: tell the phone now.
    bool silent(double _now, bool _on);

private:
    static constexpr double GAP_S = 300.0;

    std::optional<double> onSince_;
    std::optional<double> heardAt_;
    double backSince_ = 0.0;
    bool told_ = false;
};

// When to ask: every 20 s, and a minute after a failure (the computer it is on
// may be off for days). A reading goes after two minutes.
struct ProofingSchedule : AskSchedule
{
    ProofingSchedule() : AskSchedule(20.0, 60.0, 120.0) {}
};

} // namespace kitchen
