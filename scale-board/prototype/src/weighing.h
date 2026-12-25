/*
 * From the amplifier's counts to grams, with nothing of the radio board in it,
 * so that a computer can test it too.
 */
#pragma once

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#define AVERAGE 8  /* readings to a weight: 80 a second in, 10 out */
#define STEADY 20  /* weights that zero and calibrate look back on: 2 s */
#define SETTLED 10 /* ... and that must agree for "settled": 1 s */

/* 5 kg on a 2 mV/V cell is half the amplifier's range at gain 128. */
#define EXPECTED_MG_PER_COUNT 1.164f
#define OVERLOAD_MG 5000000
#define STEADY_MG 300
#define SETTLED_MG 150

#define FLAG_SETTLED 1
#define FLAG_OVERLOAD 2
#define FLAG_NOT_CALIBRATED 4

struct weighing {
	/* kept over a restart */
	int32_t zero;
	float mg_per_count;
	/* not kept */
	bool calibrated;
	int32_t recent[STEADY];
	int count; /* of recent, STEADY at most */
	int next;
	int32_t raw, mg;
	uint8_t flags;
};

enum answer { DONE, NOT_STEADY, TOO_LIGHT, BACKWARDS, UNLIKELY };

static inline int32_t to_mg(const struct weighing *w, int32_t raw)
{
	const float mg = (float)(raw - w->zero) * w->mg_per_count;
	return (int32_t)lroundf(mg);
}

static inline int32_t spread_mg(const struct weighing *w, int last)
{
	int32_t lo = INT32_MAX, hi = INT32_MIN;
	for (int i = 1; i <= last; ++i) {
		const int32_t v = w->recent[(w->next - i + STEADY) % STEADY];
		lo = v < lo ? v : lo;
		hi = v > hi ? v : hi;
	}
	return (int32_t)lroundf((float)(hi - lo) * fabsf(w->mg_per_count));
}

static inline void weigh(struct weighing *w, int32_t raw)
{
	w->raw = raw;
	w->recent[w->next] = raw;
	w->next = (w->next + 1) % STEADY;
	w->count += w->count < STEADY;
	w->mg = to_mg(w, raw);
	w->flags = (w->count >= SETTLED && spread_mg(w, SETTLED) <= SETTLED_MG ? FLAG_SETTLED : 0) |
		   (w->mg > OVERLOAD_MG ? FLAG_OVERLOAD : 0) |
		   (w->calibrated ? 0 : FLAG_NOT_CALIBRATED);
}

/* The last two seconds' mean, if they were steady. */
static inline bool steady_mean(const struct weighing *w, int32_t *mean)
{
	if (w->count < STEADY || spread_mg(w, STEADY) > STEADY_MG) {
		return false;
	}
	int64_t sum = 0;
	for (int i = 0; i < STEADY; ++i) {
		sum += w->recent[i];
	}
	*mean = (int32_t)(sum / STEADY);
	return true;
}

static inline enum answer set_zero(struct weighing *w)
{
	int32_t mean;
	if (!steady_mean(w, &mean)) {
		return NOT_STEADY;
	}
	w->zero = mean;
	return DONE;
}

/* What is on it now weighs this much. */
static inline enum answer calibrate(struct weighing *w, int32_t mg)
{
	int32_t mean;
	if (mg < 100000) {
		return TOO_LIGHT;
	}
	if (!steady_mean(w, &mean)) {
		return NOT_STEADY;
	}
	const float expected = mg / EXPECTED_MG_PER_COUNT;
	const float moved = (float)(mean - w->zero);
	if (moved < -0.5f * expected) {
		return BACKWARDS;
	}
	if (moved < 0.7f * expected || moved > 1.4f * expected) {
		return UNLIKELY;
	}
	w->mg_per_count = mg / moved;
	w->calibrated = true;
	return DONE;
}

/* The 10k sensor (Vishay NTCLE413, B 3435) below a 10k resistor; NAN if absent. */
static inline float sensor_c(int32_t v, int32_t full)
{
	if (v < full / 50 || v > full - full / 50) {
		return NAN;
	}
	const float ratio = (float)v / (float)(full - v);
	return 1.0f / (1.0f / 298.15f + logf(ratio) / 3435.0f) - 273.15f;
}

static inline void put_le32(uint8_t *b, uint32_t v)
{
	for (int i = 0; i < 4; ++i) {
		b[i] = (uint8_t)(v >> 8 * i);
	}
}

/* The weight message of ../access.md. Without a tare, net and gross are the same. */
static inline void weight_message(const struct weighing *w, uint32_t ms, uint8_t b[13])
{
	put_le32(b, (uint32_t)w->mg);
	put_le32(b + 4, ms);
	b[8] = w->flags;
	put_le32(b + 9, (uint32_t)w->mg);
}
