#include "art.hpp"

#include <algorithm>

namespace gina
{

const std::vector<std::string> &mascotArt()
{
    static const std::vector<std::string> art = []
    {
        std::vector<std::string> rows = {
            R"art(              _)art",
            R"art(             (o))art",
            R"art(              |)art",
            R"art(       .-'''''|'''''-.)art",
            R"art(      /   @   |   o   \     ) ))art",
            R"art( \o  |        |        |   ( ()art",
            R"art(  \__|    \___|___/    |__|~~|])art",
            R"art(     |        |        |  '--')art",
            R"art(      \       |       /)art",
            R"art(       '-.____|____.-')art",
            R"art(          _/     \_)art",
            R"art(         (__)   (__))art",
            R"art()art",
            R"art(          G I N A)art",
        };
        std::size_t w = 0;
        for (const auto &r : rows)
        {
            w = std::max(w, r.size());
        }
        for (auto &r : rows)
        {
            r.resize(w, ' ');
        }
        return rows;
    }();
    return art;
}

} // namespace gina
