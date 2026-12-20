#include "gina/command.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace gina
{

Command parseCommand(const std::string &_line)
{
    Command c;
    std::istringstream in(_line);
    std::string word;
    if (!(in >> word))
    {
        return c;
    }
    if (word[0] == '/')
    {
        word.erase(0, 1);
    }
    if (word.empty())
    {
        // A lone "/" may still be followed by a word: "/ tare".
        if (!(in >> word))
        {
            return c;
        }
    }
    std::string lw = word;
    std::transform(lw.begin(), lw.end(), lw.begin(),
                   [](unsigned char _c) { return static_cast<char>(std::tolower(_c)); });
    c.word = "/" + word;

    struct Entry
    {
        const char *name;
        Cmd cmd;
    };
    static const Entry TABLE[] = {
        {"tare", Cmd::Tare},           {"settings", Cmd::Settings}, {"set", Cmd::Set},
        {"profile", Cmd::Profile},     {"profiles", Cmd::Profile},  {"start", Cmd::Start},
        {"stop", Cmd::Stop},           {"check", Cmd::Check},       {"calibrate", Cmd::Calibrate},
        {"help", Cmd::Help},           {"quit", Cmd::Quit},         {"q", Cmd::Quit},
        {"exit", Cmd::Quit},           {"ntfy", Cmd::Ntfy},         {"timer", Cmd::Timer},
        {"stopwatch", Cmd::Stopwatch}, {"sonos", Cmd::Sonos},       {"flour", Cmd::Flour},
        {"water", Cmd::Water},         {"music", Cmd::Music},
    };
    c.cmd = Cmd::Unknown;
    for (const Entry &e : TABLE)
    {
        if (lw == e.name)
        {
            c.cmd = e.cmd;
            break;
        }
    }
    std::string arg;
    while (in >> arg)
    {
        c.args.push_back(arg);
    }
    return c;
}

} // namespace gina
