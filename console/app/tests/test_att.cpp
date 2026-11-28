/*
 * The Attribute Protocol messages the Linux link sends and reads, byte for
 * byte as the Bluetooth Core spec (Vol 3, Part F) lays them out, with the
 * Gina's real UUIDs and a real weight value.
 */

#include "../../core/tests/check.hpp"
#include "att.hpp"

#include <vector>

using namespace gina::att;

// 91341522-bac2-42d9-bbb3-942f7a10976c, the weight, as it goes over the air.
static const Uuid128 WEIGHT_LE = {0x6c, 0x97, 0x10, 0x7a, 0x2f, 0x94, 0xb3, 0xbb,
                                  0xd9, 0x42, 0xc2, 0xba, 0x22, 0x15, 0x34, 0x91};

static void testAUuidStringBecomesItsAirBytes()
{
    const auto u = uuidFromString("91341522-bac2-42d9-bbb3-942f7a10976c");
    CHECK(u.has_value() && *u == WEIGHT_LE);
    CHECK(uuidFromString("91341522BAC242D9BBB3942F7A10976C") == u);
    CHECK(!uuidFromString("9134").has_value());
    CHECK(!uuidFromString("zz341522-bac2-42d9-bbb3-942f7a10976c").has_value());
}

static void testTheGinasAddressBecomesItsAirBytes()
{
    // Made up, but shaped like a Gina's: a random static address.
    const auto a = addressFromString("C0:12:34:56:78:9A");
    CHECK(a.has_value() && *a == (Address{0x9A, 0x78, 0x56, 0x34, 0x12, 0xC0}));
    CHECK(addressFromString("c0:12:34:56:78:9a") == a);
    CHECK(!addressFromString("C0:12:34:56:78").has_value());
    CHECK(!addressFromString("C0-12-34-56-78-9A").has_value());
    CHECK(!addressFromString("C0:12:34:56:78:9G").has_value());
}

static void testRequestsAreLaidOutAsTheSpecSays()
{
    CHECK(readByTypeRequest(0x0001, 0xFFFF, UUID_CHARACTERISTIC) ==
          (Pdu{0x08, 0x01, 0x00, 0xFF, 0xFF, 0x03, 0x28}));
    CHECK(findInformationRequest(0x0012, 0x0013) == (Pdu{0x04, 0x12, 0x00, 0x13, 0x00}));
    CHECK(readRequest(0x0014) == (Pdu{0x0A, 0x14, 0x00}));
    CHECK(writeRequest(0x0013, {0x01, 0x00}) == (Pdu{0x12, 0x13, 0x00, 0x01, 0x00}));
    CHECK(errorResponse(0x02, 0x0000, ERR_REQUEST_NOT_SUPPORTED) ==
          (Pdu{0x01, 0x02, 0x00, 0x00, 0x06}));
    CHECK(mtuResponse(23) == (Pdu{0x03, 0x17, 0x00}));
}

static void testCharacteristicsWith128BitUuids()
{
    // Two declarations, 21 bytes each: decl handle, properties, value handle, UUID.
    std::vector<uint8_t> rsp = {0x09, 21, 0x10, 0x00, 0x10, 0x11, 0x00};
    rsp.insert(rsp.end(), WEIGHT_LE.begin(), WEIGHT_LE.end());
    Uuid128 cal = WEIGHT_LE;
    cal[12] = 0x23; // ...1523
    rsp.insert(rsp.end(), {0x13, 0x00, 0x0A, 0x14, 0x00});
    rsp.insert(rsp.end(), cal.begin(), cal.end());

    const auto cs = parseCharacteristics(rsp.data(), rsp.size());
    CHECK(cs.size() == 2);
    CHECK(cs[0].declHandle == 0x0010 && cs[0].properties == 0x10 && cs[0].valueHandle == 0x0011);
    CHECK(!cs[0].is16 && cs[0].uuid128 == WEIGHT_LE);
    CHECK(cs[1].valueHandle == 0x0014 && cs[1].uuid128 == cal);
}

static void testCharacteristicsWith16BitUuids()
{
    const std::vector<uint8_t> rsp = {0x09, 7, 0x0C, 0x00, 0x12, 0x0D, 0x00, 0x19, 0x2A};
    const auto cs = parseCharacteristics(rsp.data(), rsp.size());
    CHECK(cs.size() == 1);
    CHECK(cs[0].is16 && cs[0].uuid16 == UUID_BATTERY_LEVEL && cs[0].valueHandle == 0x000D);
}

static void testAMalformedResponseGivesNothing()
{
    const std::vector<uint8_t> shortRsp = {0x09, 21, 0x10, 0x00};
    CHECK(parseCharacteristics(shortRsp.data(), shortRsp.size()).empty());
    const std::vector<uint8_t> other = {0x0B, 0x40, 0x69};
    CHECK(parseCharacteristics(other.data(), other.size()).empty());
}

static void testFindInformationFindsTheCccd()
{
    const std::vector<uint8_t> rsp = {0x05, 0x01, 0x12, 0x00, 0x02, 0x29};
    const auto ds = parseFindInformation(rsp.data(), rsp.size());
    CHECK(ds.size() == 1 && ds[0].first == 0x0012 && ds[0].second == UUID_CCCD);
}

static void testErrorsAreMatchedToTheirRequest()
{
    const std::vector<uint8_t> err = {0x01, 0x08, 0x20, 0x00, ERR_ATTRIBUTE_NOT_FOUND};
    CHECK(errorFor(err.data(), err.size(), READ_BY_TYPE_REQ) == ERR_ATTRIBUTE_NOT_FOUND);
    CHECK(!errorFor(err.data(), err.size(), READ_REQ).has_value());
}

static void testAWeightNotification()
{
    const std::vector<uint8_t> n = {0x1B, 0x11, 0x00, 0x40, 0x69, 0x00, 0x00};
    const auto got = parseNotification(n.data(), n.size());
    CHECK(got.has_value() && got->handle == 0x0011);
    CHECK(got->value == (std::vector<uint8_t>{0x40, 0x69, 0x00, 0x00}));
    const std::vector<uint8_t> notOne = {0x0B, 0x40};
    CHECK(!parseNotification(notOne.data(), notOne.size()).has_value());
}

int main()
{
    testAUuidStringBecomesItsAirBytes();
    testTheGinasAddressBecomesItsAirBytes();
    testRequestsAreLaidOutAsTheSpecSays();
    testCharacteristicsWith128BitUuids();
    testCharacteristicsWith16BitUuids();
    testAMalformedResponseGivesNothing();
    testFindInformationFindsTheCccd();
    testErrorsAreMatchedToTheirRequest();
    testAWeightNotification();
    return ginatest::summary("att");
}
