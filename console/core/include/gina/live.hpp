#pragma once

/*
 * The brew as it stands, told to others: gina-console writes it to a small
 * file a few times a second while it has the scale, and the phone's page
 * (tools/timer_page.py) passes it on, so that the iPhone app can show the
 * kitchen's brew. One "<key> <value>" a line; a value that isn't there yet
 * (no dose, no profile) has no line. How old the file is says whether it is
 * still true.
 */

#include "gina/pourgoal.hpp"
#include "gina/session.hpp"
#include "gina/zone.hpp"

#include <optional>
#include <string>

namespace gina
{

struct LiveBrew
{
    Phase phase = Phase::WaitingForZero;
    double netG = 0.0;   // since the tare
    double waterG = 0.0; // since the dose
    double targetG = 0.0;
    double doseMinG = 0.0;
    double doseMaxG = 0.0;
    std::optional<double> doseG;
    double elapsedS = 0.0;
    std::optional<double> pouredS; // when the water was all in
    PourWindow pour;               // the window to have it in; off: no chase
    Zone zone = Zone::Under;
    int battery = -1; // percent; below 0: not known yet
    bool batteryLow = false;
    bool batteryOld = false; // from an earlier connection
    bool abandoned = false;
    // The recipe, if it is one with steps.
    std::string profile;
    int step = 0; // its step count when all are done
    int steps = 0;
    std::string now;  // what to do
    std::string then; // and after that
};

std::string formatLive(const LiveBrew &_b);

} // namespace gina
