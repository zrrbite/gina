#include "frame.h"

#include <errno.h>

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

void frame_encode(const struct frame *f, uint8_t out[FRAME_LEN])
{
    put32(&out[0], (uint32_t)f->net_mg);
    put32(&out[4], f->t_ms);
    out[8] = f->flags;
    put32(&out[9], (uint32_t)f->gross_mg);
}

int frame_decode(const uint8_t *b, size_t n, struct frame *f)
{
    if (n < FRAME_LEN)
    {
        return -EINVAL;
    }
    f->net_mg = (int32_t)get32(&b[0]);
    f->t_ms = get32(&b[4]);
    f->flags = b[8];
    f->gross_mg = (int32_t)get32(&b[9]);
    return 0;
}
