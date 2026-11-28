#include "att.hpp"

#include <algorithm>
#include <cctype>

namespace gina::att
{

namespace
{

void put16(Pdu &_p, uint16_t _v)
{
    _p.push_back(static_cast<uint8_t>(_v & 0xFF));
    _p.push_back(static_cast<uint8_t>(_v >> 8));
}

uint16_t get16(const uint8_t *_p)
{
    return static_cast<uint16_t>(_p[0] | (_p[1] << 8));
}

int hexValue(char _c)
{
    if (_c >= '0' && _c <= '9')
    {
        return _c - '0';
    }
    const char l = static_cast<char>(std::tolower(static_cast<unsigned char>(_c)));
    if (l >= 'a' && l <= 'f')
    {
        return l - 'a' + 10;
    }
    return -1;
}

} // namespace

std::optional<Uuid128> uuidFromString(const std::string &_s)
{
    std::vector<uint8_t> bigEndian;
    int high = -1;
    for (const char c : _s)
    {
        if (c == '-')
        {
            continue;
        }
        const int v = hexValue(c);
        if (v < 0)
        {
            return std::nullopt;
        }
        if (high < 0)
        {
            high = v;
        }
        else
        {
            bigEndian.push_back(static_cast<uint8_t>(high << 4 | v));
            high = -1;
        }
    }
    if (bigEndian.size() != 16 || high >= 0)
    {
        return std::nullopt;
    }
    Uuid128 out;
    std::reverse_copy(bigEndian.begin(), bigEndian.end(), out.begin());
    return out;
}

std::optional<Address> addressFromString(const std::string &_s)
{
    // Exactly "XX:XX:XX:XX:XX:XX".
    if (_s.size() != 17)
    {
        return std::nullopt;
    }
    Address out;
    for (std::size_t i = 0; i < 6; ++i)
    {
        const std::size_t at = i * 3;
        const int hi = hexValue(_s[at]);
        const int lo = hexValue(_s[at + 1]);
        if (hi < 0 || lo < 0 || (i < 5 && _s[at + 2] != ':'))
        {
            return std::nullopt;
        }
        out[5 - i] = static_cast<uint8_t>(hi << 4 | lo); // written big-endian, sent little
    }
    return out;
}

Pdu readByTypeRequest(uint16_t _start, uint16_t _end, uint16_t _uuid16)
{
    Pdu p = {READ_BY_TYPE_REQ};
    put16(p, _start);
    put16(p, _end);
    put16(p, _uuid16);
    return p;
}

Pdu findInformationRequest(uint16_t _start, uint16_t _end)
{
    Pdu p = {FIND_INFO_REQ};
    put16(p, _start);
    put16(p, _end);
    return p;
}

Pdu readRequest(uint16_t _handle)
{
    Pdu p = {READ_REQ};
    put16(p, _handle);
    return p;
}

Pdu writeRequest(uint16_t _handle, const std::vector<uint8_t> &_value)
{
    Pdu p = {WRITE_REQ};
    put16(p, _handle);
    p.insert(p.end(), _value.begin(), _value.end());
    return p;
}

Pdu errorResponse(uint8_t _requestOpcode, uint16_t _handle, uint8_t _code)
{
    Pdu p = {ERROR_RSP, _requestOpcode};
    put16(p, _handle);
    p.push_back(_code);
    return p;
}

Pdu mtuResponse(uint16_t _mtu)
{
    Pdu p = {MTU_RSP};
    put16(p, _mtu);
    return p;
}

std::vector<Characteristic> parseCharacteristics(const uint8_t *_pdu, std::size_t _n)
{
    std::vector<Characteristic> out;
    if (_n < 2 || _pdu[0] != READ_BY_TYPE_RSP)
    {
        return out;
    }
    const std::size_t len = _pdu[1];
    if (len != 7 && len != 21)
    {
        return out; // a declaration is 2 + 1 + 2 + a 2- or 16-byte UUID
    }
    if ((_n - 2) % len != 0)
    {
        return out;
    }
    for (std::size_t at = 2; at + len <= _n; at += len)
    {
        const uint8_t *e = _pdu + at;
        Characteristic c;
        c.declHandle = get16(e);
        c.properties = e[2];
        c.valueHandle = get16(e + 3);
        c.is16 = len == 7;
        if (c.is16)
        {
            c.uuid16 = get16(e + 5);
        }
        else
        {
            std::copy(e + 5, e + 21, c.uuid128.begin());
        }
        out.push_back(c);
    }
    return out;
}

std::vector<std::pair<uint16_t, uint16_t>> parseFindInformation(const uint8_t *_pdu, std::size_t _n)
{
    std::vector<std::pair<uint16_t, uint16_t>> out;
    if (_n < 2 || _pdu[0] != FIND_INFO_RSP || _pdu[1] != 0x01 || (_n - 2) % 4 != 0)
    {
        return out;
    }
    for (std::size_t at = 2; at + 4 <= _n; at += 4)
    {
        out.emplace_back(get16(_pdu + at), get16(_pdu + at + 2));
    }
    return out;
}

std::optional<uint8_t> errorFor(const uint8_t *_pdu, std::size_t _n, uint8_t _requestOpcode)
{
    if (_n < 5 || _pdu[0] != ERROR_RSP || _pdu[1] != _requestOpcode)
    {
        return std::nullopt;
    }
    return _pdu[4];
}

std::optional<Notification> parseNotification(const uint8_t *_pdu, std::size_t _n)
{
    if (_n < 3 || (_pdu[0] != NOTIFY && _pdu[0] != INDICATE))
    {
        return std::nullopt;
    }
    Notification n;
    n.handle = get16(_pdu + 1);
    n.value.assign(_pdu + 3, _pdu + _n);
    return n;
}

} // namespace gina::att
