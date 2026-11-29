/*
 * The backlight switch, against a fake /sys/class/backlight in a temp folder.
 */

#include "../../core/tests/check.hpp"
#include "backlight.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;
using gina::Backlight;

static fs::path makeRoot(const char *_name, int _devices)
{
    const fs::path root = fs::temp_directory_path() / _name;
    fs::remove_all(root);
    fs::create_directories(root);
    for (int i = 0; i < _devices; ++i)
    {
        const fs::path dev = root / ("panel" + std::to_string(i));
        fs::create_directories(dev);
        std::ofstream(dev / "bl_power") << "0\n";
    }
    return root;
}

static std::string read(const fs::path &_p)
{
    std::ifstream in(_p);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static void testAutoFindsTheOnlyBacklightAndSwitchesIt()
{
    const fs::path root = makeRoot("gina-bl-one", 1);
    {
        Backlight b("auto", root.string());
        CHECK(b.usable() && b.problem().empty());
        b.set(false);
        CHECK(read(root / "panel0" / "bl_power") == "1");
        b.set(true);
        CHECK(read(root / "panel0" / "bl_power") == "0");
        b.set(false);
    }
    // Destroyed while off: the screen must not be left dark.
    CHECK(read(root / "panel0" / "bl_power") == "0");
}

static void testNoBacklightIsQuietlyUnusable()
{
    const fs::path root = makeRoot("gina-bl-none", 0);
    Backlight b("auto", root.string());
    CHECK(!b.usable() && b.problem().empty());
    Backlight missing("auto", (root / "not-there").string());
    CHECK(!missing.usable() && missing.problem().empty());
    Backlight none("none", root.string());
    CHECK(!none.usable() && none.problem().empty());
}

static void testSeveralBacklightsNeedChoosing()
{
    const fs::path root = makeRoot("gina-bl-two", 2);
    Backlight b("auto", root.string());
    CHECK(!b.usable() && !b.problem().empty());
    Backlight chosen((root / "panel1").string(), root.string());
    CHECK(chosen.usable());
}

static void testAnUnwritableBacklightSaysWhy()
{
    const fs::path root = makeRoot("gina-bl-ro", 1);
    fs::permissions(root / "panel0" / "bl_power", fs::perms::owner_read);
    Backlight b("auto", root.string());
    CHECK(!b.usable());
    CHECK(b.problem().find("bl_power") != std::string::npos);
    fs::permissions(root / "panel0" / "bl_power", fs::perms::owner_all);
}

// A restart kills the console without its destructor, so the screen can be
// left dark by the last one; the new one starts awake and must light it.
static void testAStartLightsAScreenLeftDark()
{
    const fs::path root = makeRoot("gina-bl-dark", 1);
    std::ofstream(root / "panel0" / "bl_power") << "1\n";
    Backlight b("auto", root.string());
    CHECK(read(root / "panel0" / "bl_power") == "0");
}

int main()
{
    testAutoFindsTheOnlyBacklightAndSwitchesIt();
    testNoBacklightIsQuietlyUnusable();
    testSeveralBacklightsNeedChoosing();
    testAnUnwritableBacklightSaysWhy();
    testAStartLightsAScreenLeftDark();
    return ginatest::summary("backlight");
}
