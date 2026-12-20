#pragma once

/*
 * The console's slash commands, parsed. What they do is the console's business.
 */

#include <string>
#include <vector>

namespace gina
{

enum class Cmd
{
    None,      // an empty line
    Tare,      // /tare
    Settings,  // /settings
    Set,       // /set <key> <value>
    Profile,   // /profile [number | name]
    Start,     // /start
    Stop,      // /stop
    Check,     // /check <grams>: weigh a known weight, log the error
    Calibrate, // /calibrate <grams>: set a local factor from it
    Ntfy,      // /ntfy test: a test push to the phone
    Sonos,     // /sonos test: a test chime on the speakers
    Music,     // /music [what]: the Sonos favorites, played
    Timer,     // /timer <minutes> <title>: a timer of one's own
    Stopwatch, // /stopwatch [name]: one counting up, to time a whole bake
    Flour,     // /flour <grams>: SOURDOUGH's flour
    Water,     // /water <percent>: its water
    Help,      // /help
    Quit,      // /quit, /q
    Unknown
};

struct Command
{
    Cmd cmd = Cmd::None;
    std::vector<std::string> args;
    std::string word; // the command word as typed, for "unknown command /x"
};

Command parseCommand(const std::string &_line);

} // namespace gina
