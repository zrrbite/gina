#ifndef SCALE_FRAME_H
#define SCALE_FRAME_H

/*
 * The weight frame: what the scale notifies ten times a second. 13 bytes,
 * little-endian (docs/scale-protocol.md):
 *
 *   [0..3]   int32   net weight, mg: after the last tare
 *   [4..7]   uint32  ms since the scale started, when it was measured
 *   [8]      uint8   flags, below
 *   [9..12]  int32   gross weight, mg: from the power-on zero, never tared
 *
 * Pure C: no Zephyr headers, so it is tested on the host.
 */

#include <stddef.h>
#include <stdint.h>

#define FRAME_LEN 13

#define FRAME_SETTLED 0x01      /* within 0.2 g of the newest for the last second */
#define FRAME_OVER 0x02         /* over the range (2 kg), or past what an int32 holds */
#define FRAME_UNCALIBRATED 0x04 /* no factor stored: one count is one mg */

struct frame
{
    int32_t net_mg;
    uint32_t t_ms;
    uint8_t flags;
    int32_t gross_mg;
};

void frame_encode(const struct frame *f, uint8_t out[FRAME_LEN]);

/* 0, or -EINVAL when fewer than FRAME_LEN bytes are given. */
int frame_decode(const uint8_t *b, size_t n, struct frame *f);

#endif
