#include "weigh.h"

#include <errno.h>
#include <string.h>

static int32_t clamp32(int64_t v, bool *clamped)
{
    if (v > INT32_MAX)
    {
        *clamped = true;
        return INT32_MAX;
    }
    if (v < INT32_MIN)
    {
        *clamped = true;
        return INT32_MIN;
    }
    return (int32_t)v;
}

static int64_t abs64(int64_t v)
{
    return v < 0 ? -v : v;
}

/* num / den to the nearest whole number, halves away from zero. */
static int64_t div_round(int64_t num, int64_t den)
{
    int64_t q = num / den;
    const int64_t r = num % den;
    if (r != 0 && 2 * abs64(r) >= abs64(den))
    {
        q += (num < 0) == (den < 0) ? 1 : -1;
    }
    return q;
}

/* mg from a sum of WEIGH_FILTER counts. */
static int64_t sum_to_mg(const struct weigh *w, int64_t sum)
{
    if (w->counts_per_kg == 0)
    {
        return div_round(sum, WEIGH_FILTER); /* one count, one mg */
    }
    return div_round(sum * 1000000, (int64_t)WEIGH_FILTER * w->counts_per_kg);
}

static int64_t gross_mg64(const struct weigh *w)
{
    return w->zeroed ? sum_to_mg(w, w->raw_sum - w->zero_sum) : 0;
}

static int64_t net_mg64(const struct weigh *w)
{
    return w->zeroed ? sum_to_mg(w, w->raw_sum - w->tare_sum) : 0;
}

void weigh_init(struct weigh *w, int32_t counts_per_kg)
{
    memset(w, 0, sizeof *w);
    w->counts_per_kg = counts_per_kg;
}

void weigh_sample(struct weigh *w, int32_t counts, uint32_t now_ms)
{
    if (w->raw_n == WEIGH_FILTER)
    {
        w->raw_sum -= w->raw[w->raw_i];
    }
    else
    {
        ++w->raw_n;
    }
    w->raw[w->raw_i] = counts;
    w->raw_sum += counts;
    w->raw_i = (w->raw_i + 1) % WEIGH_FILTER;
    w->t_ms = now_ms;

    if (!w->zeroed)
    {
        if (w->raw_n == WEIGH_FILTER)
        {
            w->zero_sum = w->raw_sum;
            w->tare_sum = w->raw_sum;
            w->zeroed = true;
        }
        return;
    }

    bool clamped = false;
    w->recent[w->recent_i] = clamp32(gross_mg64(w), &clamped);
    w->recent_i = (w->recent_i + 1) % WEIGH_SETTLE;
    if (w->recent_n < WEIGH_SETTLE)
    {
        ++w->recent_n;
    }
}

static bool settled(const struct weigh *w)
{
    if (w->recent_n < WEIGH_SETTLE)
    {
        return false;
    }
    const int32_t newest = w->recent[(w->recent_i + WEIGH_SETTLE - 1) % WEIGH_SETTLE];
    for (int i = 0; i < WEIGH_SETTLE; ++i)
    {
        if (abs64((int64_t)w->recent[i] - newest) > WEIGH_SETTLED_MG)
        {
            return false;
        }
    }
    return true;
}

void weigh_frame(const struct weigh *w, struct frame *out)
{
    bool clamped = false;
    const int64_t gross = gross_mg64(w);
    out->gross_mg = clamp32(gross, &clamped);
    out->net_mg = clamp32(net_mg64(w), &clamped);
    out->t_ms = w->t_ms;
    out->flags = 0;
    if (settled(w))
    {
        out->flags |= FRAME_SETTLED;
    }
    if (clamped || gross > WEIGH_RANGE_MG)
    {
        out->flags |= FRAME_OVER;
    }
    if (w->counts_per_kg == 0)
    {
        out->flags |= FRAME_UNCALIBRATED;
    }
}

void weigh_tare(struct weigh *w)
{
    w->tare_sum = w->raw_sum;
}

int weigh_calibrate(struct weigh *w, int32_t known_mg)
{
    const int64_t above = w->raw_sum - w->tare_sum; /* WEIGH_FILTER times the counts */
    if (known_mg <= 0 || !w->zeroed ||
        abs64(above) < (int64_t)WEIGH_CALIBRATE_MIN_COUNTS * WEIGH_FILTER)
    {
        return -EINVAL;
    }
    /* counts per kg = counts * 1e6 / mg; counts = above / WEIGH_FILTER. */
    const int64_t factor = div_round(above * 1000000, (int64_t)known_mg * WEIGH_FILTER);
    if (factor == 0 || factor > INT32_MAX || factor < INT32_MIN)
    {
        return -EINVAL;
    }
    w->counts_per_kg = (int32_t)factor;
    return 0;
}

int32_t weigh_counts_per_kg(const struct weigh *w)
{
    return w->counts_per_kg;
}

bool weigh_due(struct weigh *w, uint32_t now_ms)
{
    bool clamped = false;
    const int32_t net = clamp32(net_mg64(w), &clamped);
    const int32_t gross = clamp32(gross_mg64(w), &clamped);
    if (!w->due_started)
    {
        w->due_started = true;
        w->news_net_mg = net;
        w->news_gross_mg = gross;
        w->news_ms = now_ms;
        return true;
    }
    if (abs64((int64_t)net - w->news_net_mg) > WEIGH_CHANGE_MG ||
        abs64((int64_t)gross - w->news_gross_mg) > WEIGH_CHANGE_MG)
    {
        w->news_net_mg = net;
        w->news_gross_mg = gross;
        w->news_ms = now_ms;
        w->idle_ticks = 0;
        return true;
    }
    if (now_ms - w->news_ms < WEIGH_IDLE_MS)
    {
        return true;
    }
    return w->idle_ticks++ % WEIGH_IDLE_EVERY == 0;
}
