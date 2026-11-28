#include "mouse.hpp"

#include <cctype>

namespace gina
{

MouseReport parseMouse(const std::string &_keys, std::size_t _pos, std::size_t &_consumed)
{
    _consumed = 0;
    MouseReport r;
    if (_keys.compare(_pos, 3, "\x1b[<") != 0)
    {
        return r; // Kind::None
    }
    // ESC [ < b ; x ; y (M|m): three numbers, then the final byte.
    std::size_t i = _pos + 3;
    int fields[3] = {0, 0, 0};
    for (int f = 0; f < 3; ++f)
    {
        bool digits = false;
        while (i < _keys.size() && std::isdigit(static_cast<unsigned char>(_keys[i])))
        {
            fields[f] = fields[f] * 10 + (_keys[i] - '0');
            digits = true;
            ++i;
        }
        const char want = f < 2 ? ';' : '\0';
        if (i >= _keys.size() || !digits || (want != '\0' && _keys[i] != want))
        {
            // Cut off or malformed: skip what's there so its tail isn't read as keys.
            _consumed = i - _pos;
            r.kind = MouseReport::Kind::Other;
            return r;
        }
        if (want != '\0')
        {
            ++i;
        }
    }
    const char final = _keys[i];
    _consumed = i + 1 - _pos;
    r.kind = MouseReport::Kind::Other;
    // Button 0 is the left button; bit 5 (32) marks motion, 64+ the wheel.
    if (final == 'M' && fields[0] == 0)
    {
        r.kind = MouseReport::Kind::Press;
        r.col = fields[1] - 1;
        r.row = fields[2] - 1;
    }
    return r;
}

} // namespace gina
