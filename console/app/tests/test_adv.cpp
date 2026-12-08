/*
 * Reading advertising reports, and the scan commands.
 */

#include "../../core/tests/check.hpp"
#include "adv.hpp"

#include <string>
#include <vector>

using gina::adv::parseReports;
using gina::adv::Report;

namespace
{

// One report as the controller sends it: event type, address type, address
// (little-endian), the data's length, the data, RSSI.
std::vector<uint8_t> report(uint8_t _addrType, const std::vector<uint8_t> &_data, int8_t _rssi,
                            uint8_t _lastAddrByte = 0x9A)
{
    std::vector<uint8_t> r = {0x00, _addrType, _lastAddrByte, 0x78, 0x56, 0x34, 0x12, 0xC0};
    r.push_back(static_cast<uint8_t>(_data.size()));
    r.insert(r.end(), _data.begin(), _data.end());
    r.push_back(static_cast<uint8_t>(_rssi));
    return r;
}

std::vector<uint8_t> event(const std::vector<std::vector<uint8_t>> &_reports)
{
    std::vector<uint8_t> e = {0x02, static_cast<uint8_t>(_reports.size())};
    for (const auto &r : _reports)
    {
        e.insert(e.end(), r.begin(), r.end());
    }
    return e;
}

// Flags, the Gina's service (as sent: byte-reversed) and a name.
const std::vector<uint8_t> GINA_DATA = {
    0x02, 0x01, 0x06, //
    0x11, 0x07, 0x6c, 0x97, 0x10, 0x7a, 0x2f, 0x94, 0xb3, 0xbb,
    0xd9, 0x42, 0xc2, 0xba, 0x21, 0x15, 0x34, 0x91, //
    0x09, 0x09, 'G',  'I',  'N',  'A',  '1',  '3',  '7',  '9',
};

} // namespace

static void testAReportIsReadWhole()
{
    const auto e = event({report(0x01, GINA_DATA, -60)});
    const auto r = parseReports(e.data(), e.size());
    CHECK(r.size() == 1);
    if (r.size() == 1)
    {
        CHECK(r[0].address == "C0:12:34:56:78:9A");
        CHECK(r[0].randomAddress);
        CHECK(r[0].name == "GINA1379");
        CHECK(r[0].services == std::vector<std::string>{"91341521-bac2-42d9-bbb3-942f7a10976c"});
        CHECK(r[0].rssi == -60);
    }
}

static void testShortServicesAndShortenedNames()
{
    // 16-bit services (battery, device information), a shortened name, a
    // public address.
    const std::vector<uint8_t> data = {0x05, 0x03, 0x0F, 0x18, 0x0A, 0x18,
                                       0x04, 0x08, 'D',  'E',  'C'};
    const auto e = event({report(0x00, data, -80)});
    const auto r = parseReports(e.data(), e.size());
    CHECK(r.size() == 1);
    if (r.size() == 1)
    {
        CHECK(!r[0].randomAddress);
        CHECK(r[0].name == "DEC");
        CHECK(r[0].services == (std::vector<std::string>{"180f", "180a"}));
    }
}

static void testSeveralReportsInOneEvent()
{
    const std::vector<uint8_t> nameOnly = {0x03, 0x09, 'A', 'B'}; // a scan response
    const auto e = event({report(0x01, GINA_DATA, -60), report(0x01, nameOnly, -70, 0x01)});
    const auto r = parseReports(e.data(), e.size());
    CHECK(r.size() == 2);
    if (r.size() == 2)
    {
        CHECK(r[1].address == "C0:12:34:56:78:01");
        CHECK(r[1].name == "AB" && r[1].services.empty() && r[1].rssi == -70);
    }
}

static void testBrokenEventsDoNoHarm()
{
    CHECK(parseReports(nullptr, 0).empty());
    const std::vector<uint8_t> other = {0x01, 0x00, 0x40, 0x00}; // a connection complete
    CHECK(parseReports(other.data(), other.size()).empty());
    auto e = event({report(0x01, GINA_DATA, -60), report(0x01, GINA_DATA, -61, 0x02)});
    e.resize(e.size() - 5); // the second one cut short
    CHECK(parseReports(e.data(), e.size()).size() == 1);
    // A data field whose length runs past the data: what came before it stands.
    const std::vector<uint8_t> lying = {0x03, 0x09, 'A', 'B', 0x09, 0x09, 'X'};
    const auto l = event({report(0x01, lying, -60)});
    const auto r = parseReports(l.data(), l.size());
    CHECK(r.size() == 1 && r[0].name == "AB");
    // A zero-length field ends the data.
    const std::vector<uint8_t> padded = {0x03, 0x09, 'A', 'B', 0x00, 0x00};
    const auto p = event({report(0x01, padded, -60)});
    CHECK(parseReports(p.data(), p.size()).size() == 1);
}

static void testTheScanCommands()
{
    // LE Set Scan Parameters (0x200B): active, 60 ms interval, 30 ms window,
    // our public address, accept everything.
    CHECK(gina::adv::setScanParameters() ==
          (std::vector<uint8_t>{0x01, 0x0B, 0x20, 0x07, 0x01, 0x60, 0x00, 0x30, 0x00, 0x00, 0x00}));
    // LE Set Scan Enable (0x200C): on, and every advertisement reported, since
    // hearing one again is how a scale stays on the list.
    CHECK(gina::adv::setScanEnable(true) ==
          (std::vector<uint8_t>{0x01, 0x0C, 0x20, 0x02, 0x01, 0x00}));
    CHECK(gina::adv::setScanEnable(false) ==
          (std::vector<uint8_t>{0x01, 0x0C, 0x20, 0x02, 0x00, 0x00}));
}

// Manufacturer-specific data (AD type 0xFF) is kept whole, company ID first:
// AirPods say their battery in Apple's (0x004C).
static void testManufacturerDataIsKept()
{
    const std::vector<uint8_t> airpods = {0x02, 0x01, 0x1A, 0x0A, 0xFF, 0x4C, 0x00,
                                          0x07, 0x19, 0x01, 0x27, 0x20, 0x75, 0xAA};
    const auto e = event({report(0x01, airpods, -62)});
    const auto r = parseReports(e.data(), e.size());
    CHECK(r.size() == 1);
    if (r.size() == 1)
    {
        CHECK(r[0].manufacturer ==
              (std::vector<uint8_t>{0x4C, 0x00, 0x07, 0x19, 0x01, 0x27, 0x20, 0x75, 0xAA}));
        CHECK(r[0].name.empty() && r[0].services.empty());
    }
    const auto g = event({report(0x01, GINA_DATA, -60)});
    CHECK(parseReports(g.data(), g.size())[0].manufacturer.empty());
}

// Listening in the background: passive, so nothing is sent to anyone, and a
// 30 ms window every 300 ms, so the scale's link keeps most of the radio.
static void testAPassiveScanListensLess()
{
    CHECK(gina::adv::setScanParameters(false) ==
          (std::vector<uint8_t>{0x01, 0x0B, 0x20, 0x07, 0x00, 0xE0, 0x01, 0x30, 0x00, 0x00, 0x00}));
    CHECK(gina::adv::setScanParameters(true) == gina::adv::setScanParameters());
}

int main()
{
    testAReportIsReadWhole();
    testShortServicesAndShortenedNames();
    testSeveralReportsInOneEvent();
    testBrokenEventsDoNoHarm();
    testTheScanCommands();
    testManufacturerDataIsKept();
    testAPassiveScanListensLess();
    return ginatest::summary("adv");
}
