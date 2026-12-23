#include "links.hpp"

namespace gina::links
{

namespace
{

constexpr int FIRST_LOOK_MS = 3000; // the kernel's own two seconds, and one to spare
constexpr int LOOK_EVERY_MS = 5000;
constexpr int LAST_LOOK_MS = 35000;  // the kernel gives an attempt 20 s; then it is over
constexpr uint8_t USER_ENDED = 0x13; // "remote user terminated connection"

} // namespace

std::optional<uint16_t> linkTo(const std::vector<Link> &_links, const att::Address &_address)
{
    for (const Link &l : _links)
    {
        if (l.lowEnergy && l.address == _address)
        {
            return l.handle;
        }
    }
    return std::nullopt;
}

std::vector<uint8_t> disconnect(uint16_t _handle)
{
    // Opcode 0x0406, 3 bytes: the handle, low byte first, and the reason.
    return {0x01,
            0x06,
            0x04,
            0x03,
            static_cast<uint8_t>(_handle & 0xFF),
            static_cast<uint8_t>(_handle >> 8),
            USER_ENDED};
}

bool lookDue(int _sinceMs, int _lookedMs)
{
    if (_sinceMs < FIRST_LOOK_MS || _sinceMs > LAST_LOOK_MS)
    {
        return false;
    }
    return _lookedMs < 0 || _sinceMs - _lookedMs >= LOOK_EVERY_MS;
}

} // namespace gina::links
