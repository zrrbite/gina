/*
 * Bytes to numbers, and counts to grams.
 *
 * The fixtures are real: 40 69 00 00 is the empty Gina's weight in the first
 * capture, e0 54 00 00 its calibration factor, 64 its battery.
 */

#include "check.hpp"
#include "gina/decode.hpp"

using gina::countsToGrams;
using gina::decodeLe;

static void testFourBytesAreLittleEndian()
{
    const uint8_t weight[] = {0x40, 0x69, 0x00, 0x00};
    CHECK(decodeLe(weight, 4) == 26944u);
    const uint8_t cal[] = {0xe0, 0x54, 0x00, 0x00};
    CHECK(decodeLe(cal, 4) == 21728u);
}

static void testOneByteIsTheBattery()
{
    const uint8_t battery[] = {0x64};
    CHECK(decodeLe(battery, 1) == 100u);
}

static void testOtherLengthsAreNotNumbers()
{
    const uint8_t three[] = {1, 2, 3};
    CHECK(!decodeLe(three, 3).has_value());
    CHECK(!decodeLe(three, 0).has_value());
}

static void testTheReferenceWeightComesOutRight()
{
    // The 209 g test: 4530 counts at 21728 counts/kg is 208.5 g.
    NEAR(countsToGrams(4530, 21728), 208.48, 0.01);
}

static void testNoCalibrationGivesZeroNotInfinity()
{
    CHECK(countsToGrams(4530, 0) == 0.0);
}

int main()
{
    testFourBytesAreLittleEndian();
    testOneByteIsTheBattery();
    testOtherLengthsAreNotNumbers();
    testTheReferenceWeightComesOutRight();
    testNoCalibrationGivesZeroNotInfinity();
    return ginatest::summary("decode");
}
