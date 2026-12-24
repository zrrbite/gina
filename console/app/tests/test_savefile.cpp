/*
 * Saving whole or not at all, in a temp folder.
 */

#include "../../core/tests/check.hpp"
#include "savefile.hpp"

#include <csignal>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/resource.h>

namespace fs = std::filesystem;
using gina::saveFile;

static fs::path folder(const char *_name)
{
    const fs::path dir = fs::temp_directory_path() / _name;
    fs::remove_all(dir);
    return dir;
}

static std::string read(const fs::path &_p)
{
    std::ifstream in(_p);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static int filesIn(const fs::path &_dir)
{
    int n = 0;
    for (const auto &e : fs::directory_iterator(_dir))
    {
        n += e.path().empty() ? 0 : 1;
    }
    return n;
}

static void testItSavesAndReplaces()
{
    const fs::path dir = folder("gina-test-savefile");
    const fs::path file = dir / "gina" / "timers"; // the folder is made
    CHECK(saveFile(file.string(), "one\ntwo\n"));
    CHECK(read(file) == "one\ntwo\n");
    CHECK(saveFile(file.string(), "3\n"));
    CHECK(read(file) == "3\n");
    CHECK(saveFile(file.string(), ""));
    CHECK(read(file).empty());
    CHECK(filesIn(file.parent_path()) == 1); // nothing left beside it
    fs::remove_all(dir);
}

static void testPermissionsAndLinksAreKept()
{
    const fs::path dir = folder("gina-test-savefile-links");
    const fs::path file = dir / "real";
    CHECK(saveFile(file.string(), "a"));
    fs::permissions(file, fs::perms::owner_read | fs::perms::owner_write);
    fs::create_symlink(file, dir / "link");
    CHECK(saveFile((dir / "link").string(), "b"));
    CHECK(fs::is_symlink(dir / "link"));
    CHECK(read(file) == "b");
    CHECK(fs::status(file).permissions() == (fs::perms::owner_read | fs::perms::owner_write));
    fs::remove_all(dir);
}

// A card with no room left: a file may not grow past nothing.
static void testAFullCardLeavesTheOldFile()
{
    const fs::path dir = folder("gina-test-savefile-full");
    const fs::path file = dir / "timers";
    CHECK(saveFile(file.string(), "6000 1 BULK\n"));
    std::signal(SIGXFSZ, SIG_IGN);
    rlimit was{};
    getrlimit(RLIMIT_FSIZE, &was);
    rlimit none = was;
    none.rlim_cur = 0;
    setrlimit(RLIMIT_FSIZE, &none);
    const bool saved = saveFile(file.string(), "6000 1 BULK\n540 2 RICE\n");
    setrlimit(RLIMIT_FSIZE, &was);
    CHECK(!saved);
    CHECK(read(file) == "6000 1 BULK\n");
    CHECK(filesIn(dir) == 1);
    fs::remove_all(dir);
}

int main()
{
    testItSavesAndReplaces();
    testPermissionsAndLinksAreKept();
    testAFullCardLeavesTheOldFile();
    return ginatest::summary("savefile");
}
