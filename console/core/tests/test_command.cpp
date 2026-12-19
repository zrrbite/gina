/*
 * Slash commands, parsed.
 */

#include "check.hpp"
#include "gina/command.hpp"

using gina::Cmd;
using gina::parseCommand;

static void testTheCommandWords()
{
    CHECK(parseCommand("/tare").cmd == Cmd::Tare);
    CHECK(parseCommand("/settings").cmd == Cmd::Settings);
    CHECK(parseCommand("/start").cmd == Cmd::Start);
    CHECK(parseCommand("/stop").cmd == Cmd::Stop);
    CHECK(parseCommand("/help").cmd == Cmd::Help);
    CHECK(parseCommand("/quit").cmd == Cmd::Quit);
    CHECK(parseCommand("/q").cmd == Cmd::Quit);
}

static void testTheTimerCommands()
{
    const auto n = parseCommand("/ntfy test");
    CHECK(n.cmd == Cmd::Ntfy && n.args.size() == 1 && n.args[0] == "test");
    const auto so = parseCommand("/sonos test");
    CHECK(so.cmd == Cmd::Sonos && so.args.size() == 1 && so.args[0] == "test");
    const auto t = parseCommand("/timer 40 pizza oven");
    CHECK(t.cmd == Cmd::Timer && t.args.size() == 3 && t.args[0] == "40");
    const auto w = parseCommand("/stopwatch pizza dough");
    CHECK(w.cmd == Cmd::Stopwatch && w.args.size() == 2 && w.args[0] == "pizza");
}

static void testTheCalibrationCommands()
{
    const auto c = parseCommand("/check 209");
    CHECK(c.cmd == Cmd::Check && c.args.size() == 1 && c.args[0] == "209");
    CHECK(parseCommand("/calibrate 209").cmd == Cmd::Calibrate);
}

static void testArgumentsAreSplitOnSpaces()
{
    const auto c = parseCommand("/set  auto-start   off ");
    CHECK(c.cmd == Cmd::Set);
    CHECK(c.args.size() == 2);
    CHECK(c.args[0] == "auto-start" && c.args[1] == "off");
}

static void testAProfileNameKeepsItsSpaces()
{
    const auto c = parseCommand("/profile full immersion");
    CHECK(c.cmd == Cmd::Profile);
    CHECK(c.args.size() == 2);
    CHECK(parseCommand("/profile").args.empty());
}

static void testTheSlashAndCaseDoNotMatter()
{
    CHECK(parseCommand("tare").cmd == Cmd::Tare);
    CHECK(parseCommand("  /TARE ").cmd == Cmd::Tare);
}

static void testEmptyAndUnknown()
{
    CHECK(parseCommand("").cmd == Cmd::None);
    CHECK(parseCommand("   ").cmd == Cmd::None);
    CHECK(parseCommand("/").cmd == Cmd::None);
    const auto c = parseCommand("/frobnicate now");
    CHECK(c.cmd == Cmd::Unknown);
    CHECK(c.word == "/frobnicate");
}

int main()
{
    testTheCommandWords();
    testArgumentsAreSplitOnSpaces();
    testTheCalibrationCommands();
    testTheTimerCommands();
    testAProfileNameKeepsItsSpaces();
    testTheSlashAndCaseDoNotMatter();
    testEmptyAndUnknown();
    return ginatest::summary("command");
}
