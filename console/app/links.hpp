#pragma once

/*
 * A link the kernel kept. When the console lets go of the scale it closes
 * its socket, and the kernel drops the link two seconds later. Now and then
 * it doesn't: an attempt given up just as the scale answered can leave the
 * link up with nobody holding it (seen on the Pi on 2026-12-23, without
 * bluetoothd: docs/notebook.md). The scale then stays connected, its light
 * on, sending weight ten times a second to nobody for as long as its battery
 * lasts.
 *
 * So after letting go the console looks at the kernel's links a few times
 * and ends one to the scale that is still there. Pure bytes and decisions,
 * like att.hpp, so it is tested on any machine; the sockets are in
 * ble_source_linux.cpp.
 */

#include "att.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace gina::links
{

// One link the kernel has up, as HCIGETCONNLIST lists it.
struct Link
{
    uint16_t handle = 0;
    att::Address address{}; // as the kernel gives it: little-endian
    bool lowEnergy = false; // not a classic link, which a scale never has
};

// The handle of the Low Energy link to _address among _links, if one is up.
std::optional<uint16_t> linkTo(const std::vector<Link> &_links, const att::Address &_address);

// The HCI command packet that ends the link with _handle, packet-type byte
// included, ready to write to a raw HCI socket. The reason given is the one
// a closed socket gives: the user ended it.
std::vector<uint8_t> disconnect(uint16_t _handle);

// Whether to look for a leftover link now, _sinceMs after the console let
// go, having last looked at _lookedMs (negative: not yet). Not before the
// kernel has had its two seconds; then every five seconds for as long as an
// attempt given up half-way can still complete (the kernel gives one 20 s).
bool lookDue(int _sinceMs, int _lookedMs);

} // namespace gina::links
