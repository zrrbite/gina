#include "kitchen/music.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace kitchen
{

static std::string lower(std::string _s)
{
    for (char &c : _s)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return _s;
}

static bool blank(const std::string &_s)
{
    for (const char c : _s)
    {
        if (!std::isspace(static_cast<unsigned char>(c)))
        {
            return false;
        }
    }
    return true;
}

std::vector<std::string> musicArgs(const std::vector<std::string> &_words)
{
    if (_words.empty())
    {
        return {"list"};
    }
    if (_words.size() == 1)
    {
        const std::string w = lower(_words[0]);
        struct Name
        {
            const char *typed;
            const char *asked;
        };
        static const Name NAMES[] = {
            {"list", "list"}, {"stop", "stop"}, {"pause", "stop"},      {"louder", "louder"},
            {"up", "louder"}, {"+", "louder"},  {"quieter", "quieter"}, {"down", "quieter"},
            {"-", "quieter"}, {"next", "next"}, {"skip", "next"},
        };
        for (const Name &n : NAMES)
        {
            if (w == n.typed)
            {
                return {n.asked};
            }
        }
    }
    std::string words;
    for (const std::string &w : _words)
    {
        words += (words.empty() ? "" : " ") + w;
    }
    return {"play", words};
}

// A code point and its length in bytes; a byte that starts none counts
// as itself.
static char32_t decode(const std::string &_s, std::size_t _i, std::size_t &_n)
{
    const auto b = static_cast<unsigned char>(_s[_i]);
    _n = b < 0x80 ? 1 : (b >> 5) == 0x6 ? 2 : (b >> 4) == 0xE ? 3 : (b >> 3) == 0x1E ? 4 : 1;
    if (_i + _n > _s.size())
    {
        _n = 1;
    }
    if (_n == 1)
    {
        return b;
    }
    char32_t c = b & (0xFF >> (_n + 1));
    for (std::size_t k = 1; k < _n; ++k)
    {
        c = (c << 6) | (static_cast<unsigned char>(_s[_i + k]) & 0x3F);
    }
    return c;
}

static bool wideOrNone(char32_t _c)
{
    return (_c >= 0x0300 && _c <= 0x036F)       // combining marks
           || (_c >= 0x200B && _c <= 0x200F)    // zero width, the joiner
           || (_c >= 0x2060 && _c <= 0x206F)    // invisible
           || (_c >= 0x2300 && _c <= 0x23FF)    // watches, hourglasses
           || (_c >= 0x2600 && _c <= 0x27BF)    // symbols, dingbats
           || (_c >= 0x2B00 && _c <= 0x2BFF)    // stars, arrows
           || (_c >= 0x2E80 && _c <= 0xA4CF)    // CJK
           || (_c >= 0xAC00 && _c <= 0xD7A3)    // Hangul
           || (_c >= 0xF900 && _c <= 0xFAFF)    // CJK
           || (_c >= 0xFE00 && _c <= 0xFE0F)    // variation selectors
           || (_c >= 0xFF00 && _c <= 0xFF60)    // full width
           || (_c >= 0xFFE0 && _c <= 0xFFE6)    // full width
           || (_c >= 0x1F000 && _c <= 0x1FAFF)  // emoji, flags
           || (_c >= 0x20000 && _c <= 0x3FFFF)  // CJK
           || (_c >= 0xE0000 && _c <= 0xE007F); // tags
}

std::string plainText(const std::string &_s)
{
    std::string out;
    for (std::size_t i = 0, n = 1; i < _s.size(); i += n)
    {
        const char32_t c = decode(_s, i, n);
        if (wideOrNone(c))
        {
            continue;
        }
        if (c == ' ' && (out.empty() || out.back() == ' '))
        {
            continue; // the spaces they leave closed up
        }
        out.append(_s, i, n);
    }
    while (!out.empty() && out.back() == ' ')
    {
        out.pop_back();
    }
    return out;
}

std::vector<Favorite> parseFavorites(const std::string &_out)
{
    std::vector<Favorite> out;
    std::istringstream in(_out);
    std::string line;
    while (std::getline(in, line))
    {
        const auto first = line.find('\t');
        const auto second = first == std::string::npos ? first : line.find('\t', first + 1);
        if (second == std::string::npos || first == 0)
        {
            continue;
        }
        bool number = true;
        for (std::size_t i = 0; i < first; ++i)
        {
            number = number && std::isdigit(static_cast<unsigned char>(line[i]));
        }
        if (number)
        {
            const std::string listed = line.substr(first + 1, second - first - 1);
            std::string name = plainText(listed);
            if (name.empty())
            {
                name = "favorite " + line.substr(0, first); // all of it emoji, say
            }
            out.push_back({name, plainText(line.substr(second + 1)), listed});
        }
    }
    return out;
}

std::vector<std::string> playListed(int _n, const Favorite &_f)
{
    return {"--expect=" + _f.listed, "play", std::to_string(_n)};
}

std::string musicReply(const std::string &_out, const std::string &_otherwise)
{
    std::istringstream in(_out);
    std::string line;
    while (std::getline(in, line))
    {
        if (!blank(plainText(line)))
        {
            return plainText(line);
        }
    }
    return _otherwise;
}

static std::vector<std::string> volumeArgs(int _steps)
{
    std::vector<std::string> out = {_steps > 0 ? "louder" : "quieter"};
    if (_steps > 1 || _steps < -1)
    {
        out.push_back(std::to_string(_steps > 0 ? _steps : -_steps));
    }
    return out;
}

std::vector<std::string> VolumeSteps::press(int _dir)
{
    const int dir = _dir > 0 ? 1 : -1;
    if (!running_)
    {
        running_ = true;
        return volumeArgs(dir);
    }
    pending_ = std::max(-MOST, std::min(MOST, pending_ + dir));
    return {};
}

std::vector<std::string> VolumeSteps::ended()
{
    if (pending_ == 0)
    {
        running_ = false;
        return {};
    }
    const int steps = pending_;
    pending_ = 0;
    return volumeArgs(steps);
}

void VolumeSteps::reset()
{
    running_ = false;
    pending_ = 0;
}

} // namespace kitchen
