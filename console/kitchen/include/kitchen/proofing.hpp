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

// The top bar's text: "proof 26.9°", "proof 24.2° cold", "proof 29.6° warm",
// "proof sensor fault" or "proof silent".
std::string proofingText(const Proofing &_p);

// Whether that is something to see to: anything but a temperature in its
// range. Judged on the tenth that is shown, so 25.0 is never called cold.
bool proofingWrong(const Proofing &_p);

// When to ask: every 20 s, and a minute after a failure (the computer it is on
// may be off for days). A reading goes after two minutes.
struct ProofingSchedule : AskSchedule
{
    ProofingSchedule() : AskSchedule(20.0, 60.0, 120.0) {}
};

} // namespace kitchen
