/* The ADS1232, by hand: 24 bits, read out on a clock we make. */

#include "amplifier.h"

#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>

#define USER DT_PATH(zephyr_user)

static const struct gpio_dt_spec sclk = GPIO_DT_SPEC_GET(USER, sclk_gpios);
static const struct gpio_dt_spec dout = GPIO_DT_SPEC_GET(USER, dout_gpios);
static const struct gpio_dt_spec pdwn = GPIO_DT_SPEC_GET(USER, pdwn_gpios);
static const struct gpio_dt_spec speed = GPIO_DT_SPEC_GET(USER, speed_gpios);

K_SEM_DEFINE(ready, 0, 1);

static struct gpio_callback on_dout;
static void data_ready(const struct device *d, struct gpio_callback *cb, uint32_t pins)
{
	gpio_pin_interrupt_configure_dt(&dout, GPIO_INT_DISABLE);
	k_sem_give(&ready);
}

int amplifier_start(void)
{
	int err = gpio_pin_configure_dt(&sclk, GPIO_OUTPUT_LOW);
	err = err ? err : gpio_pin_configure_dt(&pdwn, GPIO_OUTPUT_LOW);
	err = err ? err : gpio_pin_configure_dt(&speed, GPIO_OUTPUT_HIGH);
	err = err ? err : gpio_pin_configure_dt(&dout, GPIO_INPUT);
	if (err) {
		return err;
	}
	gpio_init_callback(&on_dout, data_ready, BIT(dout.pin));
	err = gpio_add_callback_dt(&dout, &on_dout);

	/* The datasheet's power-up: high, low, high, at least 26 us each. */
	k_msleep(5);
	gpio_pin_set_dt(&pdwn, 1);
	k_busy_wait(30);
	gpio_pin_set_dt(&pdwn, 0);
	k_busy_wait(30);
	gpio_pin_set_dt(&pdwn, 1);
	return err;
}

enum heard amplifier_read(int32_t *v)
{
	uint32_t bits = 0;

	k_sem_reset(&ready);
	gpio_pin_interrupt_configure_dt(&dout, GPIO_INT_LEVEL_LOW);
	if (k_sem_take(&ready, K_MSEC(200)) != 0) {
		gpio_pin_interrupt_configure_dt(&dout, GPIO_INT_DISABLE);
		return SILENT;
	}
	/* An interrupt in here only stretches the clock, which the chip allows. */
	k_sched_lock();
	for (int i = 0; i < 25; ++i) { /* the 25th puts DOUT back up */
		gpio_pin_set_dt(&sclk, 1);
		k_busy_wait(1);
		if (i < 24) {
			bits = bits << 1 | (gpio_pin_get_dt(&dout) > 0);
		} else if (gpio_pin_get_dt(&dout) == 0) {
			bits = UINT32_MAX;
		}
		gpio_pin_set_dt(&sclk, 0);
		k_busy_wait(1);
	}
	k_sched_unlock();
	if (bits == UINT32_MAX) {
		k_msleep(12); /* or it would spin here */
		return STUCK;
	}
	*v = (int32_t)(bits << 8) >> 8;
	return READING;
}
