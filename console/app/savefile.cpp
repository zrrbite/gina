#include "savefile.hpp"

#include <filesystem>
#include <fstream>
#include <system_error>

namespace gina
{

namespace fs = std::filesystem;

bool saveFile(const std::string &_path, const std::string &_text)
{
    std::error_code ec;
    fs::path path(_path);
    if (fs::is_symlink(path, ec))
    {
        const fs::path real = fs::canonical(path, ec);
        if (!ec)
        {
            path = real;
        }
    }
    if (path.has_parent_path())
    {
        fs::create_directories(path.parent_path(), ec);
    }
    fs::path beside = path;
    beside += ".new";
    bool written = false;
    {
        std::ofstream out(beside, std::ios::out | std::ios::trunc | std::ios::binary);
        const fs::file_status was = fs::status(path, ec);
        if (out && fs::exists(was))
        {
            fs::permissions(beside, was.permissions(), ec); // before the text is in it
        }
        out << _text;
        out.close(); // the text goes out here: only now is it known to fit
        written = static_cast<bool>(out);
    }
    if (written)
    {
        fs::rename(beside, path, ec);
        written = !ec;
    }
    if (!written)
    {
        fs::remove(beside, ec);
    }
    return written;
}

} // namespace gina
