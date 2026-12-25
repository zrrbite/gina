/*
 * An ADS1232 and a load cell that aren't there, for native_sim. What is on the
 * plate comes from the file named by GRAMMA_LOAD: "<grams> <C> <state>", with
 * state one of ok, silent, stuck or swapped. The noise is the datasheet's.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/drivers/adc/adc_emul.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/gpio/gpio_emul.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>

#define USER DT_PATH(zephyr_user)
static const struct gpio_dt_spec sclk = GPIO_DT_SPEC_GET(USER, sclk_gpios);
static const struct gpio_dt_spec dout = GPIO_DT_SPEC_GET(USER, dout_gpios);
static const struct gpio_dt_spec pdwn = GPIO_DT_SPEC_GET(USER, pdwn_gpios);

#define COUNTS_EMPTY 312345            /* counts, with nothing on it */
#define COUNTS_PER_G 838.0      /* not quite the 859 the program expects */
#define NOISE_COUNTS 31.0       /* 48 nV rms, one count is 1.54 nV */

static double grams, celsius = 22.0;
static char state[16] = "ok";
static uint32_t word;
static int bits_out = 25;
static bool clock_was;

static double normal(void)
{
	double s = -6.0;
	for (int i = 0; i < 12; ++i) {
		s += rand() / (double)RAND_MAX;
	}
	return s;
}

static void look(void)
{
	const char *path = getenv("GRAMMA_LOAD");
	FILE *f = path ? fopen(path, "r") : NULL;
	double g, c;
	char s[16];
	if (f && fscanf(f, "%lf %lf %15s", &g, &c, s) == 3) {
		grams = g;
		celsius = c;
		strcpy(state, s);
	}
	if (f) {
		fclose(f);
	}
	const double ohms = 10000.0 * exp(3435.0 * (1.0 / (celsius + 273.15) - 1.0 / 298.15));
	adc_emul_const_value_set(DEVICE_DT_GET(DT_NODELABEL(adc0)), 0,
				 (uint32_t)(3300.0 * ohms / (ohms + 10000.0)));
}

static void clocked(const struct device *d, struct gpio_callback *cb, uint32_t pins)
{
	const bool now = gpio_emul_output_get(sclk.port, sclk.pin) > 0;
	if (now && !clock_was && strcmp(state, "stuck") != 0 && bits_out < 25) {
		gpio_emul_input_set(dout.port, dout.pin, bits_out < 24 ? word >> (23 - bits_out) & 1 : 1);
		++bits_out;
	}
	clock_was = now;
}

static void convert(struct k_timer *t)
{
	static int n;
	if (n++ % 8 == 0) {
		look();
	}
	if (strcmp(state, "silent") == 0 || gpio_emul_output_get(pdwn.port, pdwn.pin) <= 0) {
		gpio_emul_input_set(dout.port, dout.pin, 1);
		return;
	}
	const double way = strcmp(state, "swapped") == 0 ? -1.0 : 1.0;
	double v = COUNTS_EMPTY + way * grams * COUNTS_PER_G + NOISE_COUNTS * normal();
	v = CLAMP(v, -8388608.0, 8388607.0);
	word = (uint32_t)(int32_t)lround(v) & 0xffffff;
	bits_out = 0;
	gpio_emul_input_set(dout.port, dout.pin, 0);
}
static K_TIMER_DEFINE(conversions, convert, NULL);

static int pretend(void)
{
	static struct gpio_callback on_clock;
	gpio_init_callback(&on_clock, clocked, BIT(sclk.pin));
	gpio_add_callback_dt(&sclk, &on_clock);
	k_timer_start(&conversions, K_USEC(12500), K_USEC(12500));
	return 0;
}
SYS_INIT(pretend, APPLICATION, 99);
