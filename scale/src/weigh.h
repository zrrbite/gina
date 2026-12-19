#ifndef SCALE_WEIGH_H
#define SCALE_WEIGH_H

/*
 * The weighing: the NAU7802's counts, 80 a second, into what the frame
 * carries.
 *
 * - The first WEIGH_FILTER samples after weigh_init are the power-on zero:
 *   the gross weight counts from there, and no tare moves it.
 * - A tare moves only the net weight. It is kept in counts, so a later
 *   calibration doesn't shift it.
 * - The filter is the mean of the last WEIGH_FILTER samples: 100 ms, so it
 *   lags a pour by about 44 ms.
 * - Settled: every filtered value of the last second within 0.2 g of the
 *   newest.
 * - The factor is counts per kilogram, 0 for none: then one count is one mg,
 *   and the frame says it isn't calibrated. It is negative for a load cell
 *   wired the other way round.
 * - weigh_due, asked every 100 ms: notify every time, or once nothing has
 *   changed by more than 0.5 g for two minutes, one time in five; any
 *   change brings back every time.
 *
 * The arithmetic is 64-bit and clamps to int32, so no count overflows.
 * Pure C: no Zephyr headers, so it is tested on the host.
 */

#include "frame.h"

#include <stdbool.h>
#include <stdint.h>

#define WEIGH_FILTER 8  /* samples in the mean: 100 ms at 80 a second */
#define WEIGH_SETTLE 80 /* filtered values kept for settled: one second */
#define WEIGH_RANGE_MG 2000000
#define WEIGH_SETTLED_MG 200
#define WEIGH_CHANGE_MG 500
#define WEIGH_IDLE_MS 120000u
#define WEIGH_IDLE_EVERY 5 /* idle: one 100 ms tick in this many */
#define WEIGH_CALIBRATE_MIN_COUNTS 1000

struct weigh
{
    int32_t counts_per_kg; /* 0: not calibrated */

    /* The filter: the last WEIGH_FILTER raw counts. */
    int32_t raw[WEIGH_FILTER];
    int raw_n;
    int raw_i;
    int64_t raw_sum;

    /* The power-on zero and the tare, as sums of WEIGH_FILTER counts. */
    int64_t zero_sum;
    bool zeroed;
    int64_t tare_sum;

    /* The last second of filtered gross weights, in mg, for settled. */
    int32_t recent[WEIGH_SETTLE];
    int recent_n;
    int recent_i;

    uint32_t t_ms; /* when the newest sample was measured */

    /* Notifying: what was last news, and when. */
    bool due_started;
    int32_t news_net_mg;
    int32_t news_gross_mg;
    uint32_t news_ms;
    uint32_t idle_ticks;
};

void weigh_init(struct weigh *w, int32_t counts_per_kg);

/* One sample from the NAU7802, at 80 a second. */
void weigh_sample(struct weigh *w, int32_t counts, uint32_t now_ms);

/* The frame as it stands; its time is the newest sample's. */
void weigh_frame(const struct weigh *w, struct frame *out);

/* The weight on it now becomes the net zero, for every app. */
void weigh_tare(struct weigh *w);

/*
 * The weight on it now, above the last tare, weighs known_mg. 0, or -EINVAL
 * (the factor unchanged) when known_mg isn't positive or the reading is
 * within WEIGH_CALIBRATE_MIN_COUNTS of the tare.
 */
int weigh_calibrate(struct weigh *w, int32_t known_mg);

int32_t weigh_counts_per_kg(const struct weigh *w);

/* Asked on every 100 ms tick: whether to notify a frame now. */
bool weigh_due(struct weigh *w, uint32_t now_ms);

#endif
