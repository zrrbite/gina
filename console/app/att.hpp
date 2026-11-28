#pragma once

/*
 * The Attribute Protocol, as much of it as reading the Gina needs: building
 * requests and parsing what comes back. Pure bytes in and out, so it is tested
 * on any machine; the socket that carries them is in ble_source_linux.cpp.
 *
 * All multi-byte fields are little-endian, UUIDs included (a 128-bit UUID goes
 * over the air byte-reversed from how it is written).
 */

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace gina::att
{

using Pdu = std::vector<uint8_t>;
using Uuid128 = std::array<uint8_t, 16>; // as sent: little-endian

enum Opcode : uint8_t
{
    ERROR_RSP = 0x01,
    MTU_REQ = 0x02,
    MTU_RSP = 0x03,
    FIND_INFO_REQ = 0x04,
    FIND_INFO_RSP = 0x05,
    READ_BY_TYPE_REQ = 0x08,
    READ_BY_TYPE_RSP = 0x09,
    READ_REQ = 0x0A,
    READ_RSP = 0x0B,
    WRITE_REQ = 0x12,
    WRITE_RSP = 0x13,
    NOTIFY = 0x1B,
    INDICATE = 0x1D,
    CONFIRM = 0x1E,
};

constexpr uint8_t ERR_REQUEST_NOT_SUPPORTED = 0x06;
constexpr uint8_t ERR_ATTRIBUTE_NOT_FOUND = 0x0A;

constexpr uint16_t UUID_CHARACTERISTIC = 0x2803;
constexpr uint16_t UUID_CCCD = 0x2902;
constexpr uint16_t UUID_DEVICE_NAME = 0x2A00;
constexpr uint16_t UUID_BATTERY_LEVEL = 0x2A19;

// "91341522-bac2-42d9-bbb3-942f7a10976c" -> the bytes as sent; nothing for a
// string that isn't 32 hex digits (dashes anywhere are ignored).
std::optional<Uuid128> uuidFromString(const std::string &_s);

using Address = std::array<uint8_t, 6>; // as sent: little-endian

// "C0:6E:D0:F9:02:18" -> the bytes as sent, or nothing for anything else.
std::optional<Address> addressFromString(const std::string &_s);

// Whether an address is random or public is a flag in the advertisement, not
// something the address itself says (a public OUI can have any top bits), so
// the link tries both when it connects.

Pdu readByTypeRequest(uint16_t _start, uint16_t _end, uint16_t _uuid16);
Pdu findInformationRequest(uint16_t _start, uint16_t _end);
Pdu readRequest(uint16_t _handle);
Pdu writeRequest(uint16_t _handle, const std::vector<uint8_t> &_value);
Pdu errorResponse(uint8_t _requestOpcode, uint16_t _handle, uint8_t _code);
Pdu mtuResponse(uint16_t _mtu);

// One entry of a characteristic-declaration Read By Type response.
struct Characteristic
{
    uint16_t declHandle = 0;
    uint8_t properties = 0;
    uint16_t valueHandle = 0;
    bool is16 = false; // which of the two UUID fields is meaningful
    uint16_t uuid16 = 0;
    Uuid128 uuid128 = {};
};

// The characteristics in a READ_BY_TYPE_RSP, or empty for anything else.
std::vector<Characteristic> parseCharacteristics(const uint8_t *_pdu, std::size_t _n);

// (handle, 16-bit UUID) pairs from a FIND_INFO_RSP in the 16-bit format;
// empty for anything else.
std::vector<std::pair<uint16_t, uint16_t>> parseFindInformation(const uint8_t *_pdu,
                                                                std::size_t _n);

// The error code if _pdu is an ERROR_RSP to _requestOpcode.
std::optional<uint8_t> errorFor(const uint8_t *_pdu, std::size_t _n, uint8_t _requestOpcode);

struct Notification
{
    uint16_t handle = 0;
    std::vector<uint8_t> value;
};

// A NOTIFY or INDICATE, or nothing.
std::optional<Notification> parseNotification(const uint8_t *_pdu, std::size_t _n);

} // namespace gina::att
