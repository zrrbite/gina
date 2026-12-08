#pragma once

/*
 * Bluetooth LE advertisements, as much as finding a scale and hearing
 * AirPods needs: the two HCI commands that start and stop a scan, and
 * reading the reports the controller sends back. Pure bytes in and out, like att.hpp, so it is
 * tested on any machine; the socket is in ble_source_linux.cpp.
 */

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace gina::adv
{

struct Report
{
    std::string address; // "C0:12:34:56:78:9A"
    bool randomAddress = false;
    std::string name;                  // empty when this report carries none
    std::vector<std::string> services; // lower case: "180f", or all 36 characters
    int rssi = 0;                      // dBm
    // Manufacturer-specific data (AD type 0xFF) as sent: the company ID,
    // little-endian, then the company's own bytes. Empty when there is none.
    std::vector<uint8_t> manufacturer;
};

// The reports in one LE Meta event: _data is the event's parameters, from
// the subevent code on. Anything but an advertising report gives none; a
// report cut short ends the list at the ones before it.
std::vector<Report> parseReports(const uint8_t *_data, std::size_t _n);

// HCI command packets, packet-type byte included, ready to write to a raw
// HCI socket. An active scan to find scales (names often come in the scan
// response); a passive one, using less of the radio, to listen in the
// background.
std::vector<uint8_t> setScanParameters(bool _active = true);
std::vector<uint8_t> setScanEnable(bool _on);

} // namespace gina::adv
