#include "kitchen/recipe.hpp"

namespace kitchen
{

namespace
{

const char *const DOT = " \xC2\xB7 ";

} // namespace

std::string partsLine(const std::vector<Part> &_parts)
{
    std::string out;
    for (const Part &part : _parts)
    {
        out += (out.empty() ? "" : DOT) + part.grams + " g " + part.name;
    }
    return out;
}

std::string trimmed(const std::string &_s)
{
    const std::size_t a = _s.find_first_not_of(" \t\r");
    if (a == std::string::npos)
    {
        return "";
    }
    const std::size_t b = _s.find_last_not_of(" \t\r");
    return _s.substr(a, b - a + 1);
}

} // namespace kitchen
