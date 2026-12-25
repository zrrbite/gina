// The weighing on its own, and its message through the KitchenPi's own decoder.
#include "../src/weighing.h"
#include "gina/scales.hpp"

#include <cstdio>
#include <cstdlib>

#define CHECK(x)                                                                                   \
    do                                                                                             \
    {                                                                                              \
        if (!(x))                                                                                  \
        {                                                                                          \
            std::printf("line %d: %s\n", __LINE__, #x);                                            \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (0)

static weighing fresh()
{
    weighing w{};
    w.mg_per_count = EXPECTED_MG_PER_COUNT;
    return w;
}
static void hold(weighing &w, int32_t raw, int n = STEADY)
{
    for (int i = 0; i < n; ++i)
    {
        weigh(&w, raw + i % 2);
    }
}

int main()
{
    weighing w = fresh();
    hold(w, 300000, 5);
    CHECK(set_zero(&w) == NOT_STEADY); // only half a second yet
    CHECK(!(w.flags & FLAG_SETTLED) && (w.flags & FLAG_NOT_CALIBRATED));
    hold(w, 300000);
    CHECK(set_zero(&w) == DONE);
    CHECK(calibrate(&w, 500000) == UNLIKELY); // nothing on it
    hold(w, 300000 + 419000, 6);
    CHECK(calibrate(&w, 500000) == NOT_STEADY); // half of it from before
    hold(w, 300000 + 419000);
    CHECK(calibrate(&w, 500) == TOO_LIGHT);
    CHECK(calibrate(&w, 500000) == DONE);
    weigh(&w, 300000 + 419000);
    CHECK(std::abs(w.mg - 500000) <= 2 && w.flags == FLAG_SETTLED);
    weigh(&w, 300000 + 4500000);
    CHECK(w.flags == FLAG_OVERLOAD);

    weighing b = fresh();
    hold(b, -300000);
    CHECK(set_zero(&b) == DONE);
    hold(b, -300000 - 419000);
    CHECK(calibrate(&b, 500000) == BACKWARDS && !b.calibrated);

    CHECK(std::fabs(sensor_c(2047, 4095) - 25.0f) < 0.1f);
    CHECK(sensor_c(1000, 4095) > 50.0f); // less resistance is warmer
    CHECK(std::isnan(sensor_c(0, 4095)) && std::isnan(sensor_c(4095, 4095)));

    // As the KitchenPi will read it.
    const auto *model = gina::scaleModelFor("Gramma", {});
    CHECK(model != nullptr);
    for (const int32_t raw : {300000 + 419000, 300000 - 2000})
    {
        uint8_t m[13];
        weigh(&w, raw);
        weight_message(&w, 1000, m);
        const auto r = gina::decodeScale(*model, m, sizeof(m));
        CHECK(r && std::fabs((static_cast<double>(r->value) - gina::ZERO_COUNTS) * 1000.0 / model->countsPerKg -
                              w.mg / 1000.0) < 0.001);
    }
    std::puts("weighing: ok");
}
