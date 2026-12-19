/*
 * The weight frame: 13 bytes, little-endian, as docs/scale-protocol.md
 * spells it out. Its example must encode to exactly its bytes.
 */

#include "check.h"
#include "frame.h"

#include <errno.h>
#include <string.h>

// The page's example: a net 15.0 g and a gross 215.0 g at 1.000 s, settled:
// 15 g of coffee in a 200 g dripper that was tared.
static void testTheExampleFrameEncodes(void)
{
    const struct frame f = {15000, 1000, FRAME_SETTLED, 215000};
    uint8_t b[FRAME_LEN];
    frame_encode(&f, b);
    const uint8_t want[FRAME_LEN] = {0x98, 0x3a, 0x00, 0x00, 0xe8, 0x03, 0x00,
                                     0x00, 0x01, 0xd8, 0x47, 0x03, 0x00};
    CHECK(memcmp(b, want, FRAME_LEN) == 0);
    struct frame back = {0};
    CHECK(frame_decode(b, FRAME_LEN, &back) == 0);
    CHECK(back.net_mg == 15000);
    CHECK(back.t_ms == 1000);
    CHECK(back.flags == FRAME_SETTLED);
    CHECK(back.gross_mg == 215000);
}

// Below zero both ways: the sign survives.
static void testNegativeWeightsSurvive(void)
{
    const struct frame f = {-5000, 0xFFFFFFFFu, FRAME_UNCALIBRATED, -1000};
    uint8_t b[FRAME_LEN];
    frame_encode(&f, b);
    struct frame back = {0};
    CHECK(frame_decode(b, FRAME_LEN, &back) == 0);
    CHECK(back.net_mg == -5000);
    CHECK(back.t_ms == 0xFFFFFFFFu);
    CHECK(back.gross_mg == -1000);
}

static void testAShortFrameIsRejected(void)
{
    uint8_t b[FRAME_LEN] = {0};
    struct frame f = {0};
    CHECK(frame_decode(b, 12, &f) == -EINVAL);
    CHECK(frame_decode(b, 0, &f) == -EINVAL);
}

int main(void)
{
    testTheExampleFrameEncodes();
    testNegativeWeightsSurvive();
    testAShortFrameIsRejected();
    return summary("frame");
}
