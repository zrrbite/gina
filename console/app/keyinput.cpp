#include "keyinput.hpp"

#include <algorithm>

namespace gina
{

namespace
{

bool continues(char _c)
{
    return (static_cast<unsigned char>(_c) & 0xC0) == 0x80;
}

} // namespace

std::size_t keyLength(const std::string &_keys, std::size_t _pos)
{
    const std::size_t size = _keys.size();
    if (_pos + 1 >= size)
    {
        return 1;
    }
    std::size_t at = _pos + 1;
    if (_keys[_pos] != '\x1b')
    {
        while (at < size && at < _pos + 4 && continues(_keys[at]))
        {
            ++at;
        }
        return at - _pos;
    }
    if (_keys[at] == 'O')
    {
        return std::min<std::size_t>(3, size - _pos);
    }
    if (_keys[at] != '[')
    {
        return 1;
    }
    ++at;
    if (at < size && _keys[at] == '[') // the Linux console's F1 to F5
    {
        return std::min<std::size_t>(4, size - _pos);
    }
    // Parameters and the like, then one final byte.
    while (at < size && _keys[at] >= 0x20 && _keys[at] <= 0x3F)
    {
        ++at;
    }
    if (at < size && _keys[at] >= 0x40 && _keys[at] <= 0x7E)
    {
        ++at;
    }
    return at - _pos;
}

void popLetter(std::string &_text)
{
    while (!_text.empty() && continues(_text.back()))
    {
        _text.pop_back();
    }
    if (!_text.empty())
    {
        _text.pop_back();
    }
}

} // namespace gina
