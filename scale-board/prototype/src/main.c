/*
 * The breadboard prototype of Gramma: a XIAO nRF52840, an ADS1232 board and
 * the load cell. Ten weights a second go out over USB, for record.py, and
 * over Bluetooth, for the KitchenPi and a phone.
 *
 * Over USB, one line each:
 *   out  r,<ms>,<raw counts>,<mg>,<cell in 0.01 C, or empty>,<flags>
 *        # <something to read>
 *   in   zero | cal <grams> | info
 *
 * The weight is not corrected for warmth: the test is there to see what
 * warmth does, and the temperature is in every line.
 */

#include "amplifier.h"
#include "radio.h"
#include "weighing.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/sys/printk.h>

static const struct device *const usb = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
static const struct adc_dt_spec warmth = ADC_DT_SPEC_GET(DT_PATH(zephyr_user));
static const struct gpio_dt_spec red = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const struct gpio_dt_spec green = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);
static const struct gpio_dt_spec blue = GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios);

static struct weighing scale = {.mg_per_count = EXPECTED_MG_PER_COUNT};
static float cell_c = NAN;

/* -- over USB ----------------------------------------------------------- */

struct line {
	char text[40];
};
K_MSGQ_DEFINE(lines, sizeof(struct line), 4, 4);

static void typed(const struct device *d, void *user)
{
	static struct line l;
	static size_t n;
	uint8_t c;

	while (uart_irq_update(d) && uart_irq_rx_ready(d) && uart_fifo_read(d, &c, 1) == 1) {
		if (c == '\n' || c == '\r') {
			l.text[n] = '\0';
			if (n > 0) {
				k_msgq_put(&lines, &l, K_NO_WAIT);
			}
			n = 0;
		} else if (n < sizeof(l.text) - 1) {
			l.text[n++] = (char)c;
		}
	}
}

static void say(const char *fmt, ...)
{
	char text[120];
	uint32_t listening = 1;
	va_list args;

	/* No program has the port open: don't fill it with old lines. */
	if (uart_line_ctrl_get(usb, UART_LINE_CTRL_DTR, &listening) == 0 && !listening) {
		return;
	}
	va_start(args, fmt);
	vsnprintk(text, sizeof(text), fmt, args);
	va_end(args);
	for (const char *c = text; *c != '\0'; ++c) {
		uart_poll_out(usb, *c);
	}
	uart_poll_out(usb, '\n');
}

/* -- the calibration, kept over a restart ------------------------------- */

struct kept {
	int32_t zero;
	float mg_per_count;
	uint8_t calibrated;
};

static int load_kept(const char *key, size_t len, settings_read_cb rd, void *arg)
{
	struct kept k;
	if (len != sizeof(k) || rd(arg, &k, len) != (ssize_t)len) {
		return -EINVAL;
	}
	scale.zero = k.zero;
	scale.mg_per_count = k.mg_per_count;
	scale.calibrated = k.calibrated;
	return 0;
}
SETTINGS_STATIC_HANDLER_DEFINE(prototype, "prototype", NULL, load_kept, NULL, NULL);

static void keep(void)
{
	const struct kept k = {scale.zero, scale.mg_per_count, scale.calibrated};
	const int err = settings_save_one("prototype/kept", &k, sizeof(k));
	if (err) {
		say("# could not save it (error %d): it is lost at the next restart", err);
	}
}

/* -- what can be asked of it -------------------------------------------- */

static void info(void)
{
	say("# Gramma prototype. %s, %d.%03d mg a count, %d connected over Bluetooth",
	    scale.calibrated ? "calibrated" : "NOT calibrated", (int)scale.mg_per_count,
	    (int)(scale.mg_per_count * 1000.0f) % 1000, radio_connected());
}

static void answer(enum answer a, const char *done)
{
	switch (a) {
	case DONE:
		keep();
		say("# %s", done);
		break;
	case NOT_STEADY:
		say("# not done: the weight wasn't still for 2 seconds. Wait a little and try again");
		break;
	case TOO_LIGHT:
		say("# not done: use 100 g or more, and write it in grams, like: cal 500");
		break;
	case BACKWARDS:
		say("# not done: the weight goes down when it should go up. Swap green and white");
		break;
	case UNLIKELY:
		say("# not done: that is far from what this cell should give. Is that weight on it, "
		    "and was it empty at zero?");
		break;
	}
}

static void obey(const char *text)
{
	if (strcmp(text, "zero") == 0) {
		answer(set_zero(&scale), "zero is set");
	} else if (strncmp(text, "cal ", 4) == 0) {
		const double g = strtod(text + 4, NULL);
		answer(calibrate(&scale, g > 0.0 && g <= 5000.0 ? (int32_t)(g * 1000.0 + 0.5) : 0),
		       "calibrated");
	} else if (strcmp(text, "info") == 0) {
		info();
	} else {
		say("# I know: zero, cal 500, info");
	}
}

/* -- the rest ------------------------------------------------------------ */

static void read_warmth(void)
{
	int16_t v = 0;
	struct adc_sequence s = {.buffer = &v, .buffer_size = sizeof(v)};
	if (adc_sequence_init_dt(&warmth, &s) != 0 || adc_read_dt(&warmth, &s) != 0) {
		cell_c = NAN;
		return;
	}
	const float c = sensor_c(v, 4095);
	cell_c = isnan(cell_c) || isnan(c) ? c : cell_c + 0.1f * (c - cell_c);
}

static void say_reading(uint32_t ms)
{
	if (isnan(cell_c)) {
		say("r,%u,%d,%d,,%d", ms, scale.raw, scale.mg, scale.flags);
	} else {
		say("r,%u,%d,%d,%d,%d", ms, scale.raw, scale.mg, (int)lroundf(cell_c * 100.0f),
		    scale.flags);
	}
}

/* Steady lights: a blinking one would put its own ripple on the supply. */
static void lights(bool trouble)
{
	gpio_pin_set_dt(&red, trouble);
	gpio_pin_set_dt(&green, !trouble);
	gpio_pin_set_dt(&blue, radio_connected() > 0);
}

static void complain(const char *what)
{
	static int64_t next;
	lights(true);
	if (k_uptime_get() >= next) {
		say("# %s", what);
		next = k_uptime_get() + 3000;
	}
}

int main(void)
{
	int64_t sum = 0;
	int n = 0, skip = 4; /* the first four after a start aren't settled (datasheet) */
	struct line l;

	gpio_pin_configure_dt(&red, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&green, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&blue, GPIO_OUTPUT_INACTIVE);
	uart_irq_callback_set(usb, typed);
	uart_irq_rx_enable(usb);
	adc_channel_setup_dt(&warmth);
	const int radio = radio_start();
	settings_subsys_init();
	settings_load();
	const int amplifier = amplifier_start();

	for (;;) {
		int32_t v;
		const enum heard heard = amplifier_read(&v);

		if (k_msgq_get(&lines, &l, K_NO_WAIT) == 0) {
			obey(l.text);
			if (radio) {
				say("# Bluetooth didn't start (error %d)", radio);
			}
		}
		if (heard != READING) {
			complain(amplifier        ? "a pin could not be set up"
				 : heard == STUCK ? "DOUT is always low: check the wire from D9 to DOUT"
						  : "nothing from the amplifier: check its power, and "
						    "the wires to PDWN, DOUT and SCLK");
			sum = n = 0;
			skip = 4;
			scale.count = 0; /* a zero must not look back across the gap */
			continue;
		}
		if (skip > 0) {
			--skip;
			continue;
		}
		sum += v;
		if (++n < AVERAGE) {
			continue;
		}
		const int32_t raw = (int32_t)(sum / AVERAGE);
		sum = n = 0;
		read_warmth();
		weigh(&scale, raw);

		const uint32_t ms = k_uptime_get_32();
		uint8_t message[13];
		weight_message(&scale, ms, message);
		radio_weight(message);
		say_reading(ms);
		if (raw >= 0x7ffff0 || raw <= -0x7ffff0) {
			complain("the signal is out of range: check green, white and the midpoint");
		} else {
			lights(false);
		}
	}
}
