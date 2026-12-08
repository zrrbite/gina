#include "adv.hpp"

#include <cstdio>

namespace gina::adv
{

namespace
{

constexpr uint8_t SUBEVENT_ADVERTISING_REPORT = 0x02;

// Advertising data types (Bluetooth Assigned Numbers, "Common Data Types").
constexpr uint8_t AD_UUID16_SOME = 0x02;
constexpr uint8_t AD_UUID16_ALL = 0x03;
constexpr uint8_t AD_UUID128_SOME = 0x06;
constexpr uint8_t AD_UUID128_ALL = 0x07;
constexpr uint8_t AD_NAME_SHORT = 0x08;
constexpr uint8_t AD_NAME = 0x09;
constexpr uint8_t AD_MANUFACTURER = 0xFF;

std::string hex(const uint8_t *_bytes, std::size_t _n, const char *_dashesAfter = "")
{
    // _bytes are little-endian; written most significant first.
    std::string out;
    char pair[3];
    for (std::size_t i = 0; i < _n; ++i)
    {
        std::snprintf(pair, sizeof pair, "%02x", _bytes[_n - 1 - i]);
        out += pair;
        for (const char *d = _dashesAfter; *d != 0; ++d)
        {
            if (static_cast<std::size_t>(*d) == i + 1)
            {
                out += '-';
            }
        }
    }
    return out;
}

// The fields of one report's data: length, type, value, one after another.
void readData(const uint8_t *_data, std::size_t _n, Report &_r)
{
    std::size_t at = 0;
    while (at < _n)
    {
        const std::size_t len = _data[at];
        if (len == 0 || at + 1 + len > _n)
        {
            return; // padding, or a length that runs off the end
        }
        const uint8_t type = _data[at + 1];
        const uint8_t *value = _data + at + 2;
        const std::size_t size = len - 1;
        switch (type)
        {
        case AD_NAME:
        case AD_NAME_SHORT:
            _r.name.assign(reinterpret_cast<const char *>(value), size);
            break;
        case AD_UUID16_SOME:
        case AD_UUID16_ALL:
            for (std::size_t i = 0; i + 2 <= size; i += 2)
            {
                _r.services.push_back(hex(value + i, 2));
            }
            break;
        case AD_UUID128_SOME:
        case AD_UUID128_ALL:
            for (std::size_t i = 0; i + 16 <= size; i += 16)
            {
                // 8-4-4-4-12: dashes after bytes 4, 6, 8 and 10.
                _r.services.push_back(hex(value + i, 16, "\x04\x06\x08\x0a"));
            }
            break;
        case AD_MANUFACTURER:
            _r.manufacturer.assign(value, value + size);
            break;
        default:
            break;
        }
        at += 1 + len;
    }
}

} // namespace

std::vector<Report> parseReports(const uint8_t *_data, std::size_t _n)
{
    std::vector<Report> out;
    if (_data == nullptr || _n < 2 || _data[0] != SUBEVENT_ADVERTISING_REPORT)
    {
        return out;
    }
    const std::size_t count = _data[1];
    std::size_t at = 2;
    for (std::size_t i = 0; i < count; ++i)
    {
        // Event type, address type, address, data length: 9 bytes; then the
        // data and one byte of RSSI.
        if (at + 9 > _n)
        {
            break;
        }
        const std::size_t len = _data[at + 8];
        if (at + 9 + len + 1 > _n)
        {
            break;
        }
        Report r;
        r.randomAddress = _data[at + 1] == 0x01;
        char address[18];
        std::snprintf(address, sizeof address, "%02X:%02X:%02X:%02X:%02X:%02X", _data[at + 7],
                      _data[at + 6], _data[at + 5], _data[at + 4], _data[at + 3], _data[at + 2]);
        r.address = address;
        readData(_data + at + 9, len, r);
        r.rssi = static_cast<int8_t>(_data[at + 9 + len]);
        out.push_back(std::move(r));
        at += 9 + len + 1;
    }
    return out;
}

std::vector<uint8_t> setScanParameters(bool _active)
{
    // Command packet, opcode 0x200B, 7 bytes: scan type, interval and window
    // (units of 0.625 ms, little-endian), own address public, no filter.
    // Active: interval 0x0060, window 0x0030, half the radio's time, to find
    // scales quickly. Passive: nothing sent, a window of 0x0030 every 0x01E0
    // (30 ms in 300), so a connected scale keeps most of the radio.
    if (_active)
    {
        return {0x01, 0x0B, 0x20, 0x07, 0x01, 0x60, 0x00, 0x30, 0x00, 0x00, 0x00};
    }
    return {0x01, 0x0B, 0x20, 0x07, 0x00, 0xE0, 0x01, 0x30, 0x00, 0x00, 0x00};
}

std::vector<uint8_t> setScanEnable(bool _on)
{
    // Opcode 0x200C, 2 bytes: enable, and don't filter duplicates.
    return {0x01, 0x0C, 0x20, 0x02, static_cast<uint8_t>(_on ? 0x01 : 0x00), 0x00};
}

} // namespace gina::adv
