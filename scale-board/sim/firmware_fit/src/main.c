/*
 * Everything scale-board/access.md and electronics.md ask of Gramma's
 * firmware, enough of it to know how much memory it takes: does it fit twice
 * in an nRF52833, as wireless updates need? It has been built, never run:
 * there is no board. The weighing follows ../gramma.hpp.
 */

#include <math.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/services/bas.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/sensor/npm13xx_charger.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/poweroff.h>

#define OWN(x) BT_UUID_DECLARE_128(BT_UUID_128_ENCODE(0x47d40000 + (x), 0x99aa, 0x4f88, 0x926c, 0xdbf4d93e78b8))
#define USER DT_PATH(zephyr_user)
#define PAIRING_S 60
#define SLEEP_S 600

static const struct gpio_dt_spec sclk = GPIO_DT_SPEC_GET(USER, sclk_gpios);
static const struct gpio_dt_spec dout = GPIO_DT_SPEC_GET(USER, dout_gpios);
static const struct gpio_dt_spec pdwn = GPIO_DT_SPEC_GET(USER, pdwn_gpios);
static const struct gpio_dt_spec speed = GPIO_DT_SPEC_GET(USER, speed_gpios);
static const struct gpio_dt_spec analog = GPIO_DT_SPEC_GET(USER, analog_gpios);
static const struct adc_dt_spec warmth = ADC_DT_SPEC_GET(USER);
static const struct device *const charger = DEVICE_DT_GET(DT_NODELABEL(charger));
static const struct device *const motion = DEVICE_DT_GET(DT_NODELABEL(motion));

static struct {
	float mg_per_count;
	int32_t zero;
	float counts_per_c; /* the zero's shift with warmth */
	float zero_c;       /* how warm the cell was when zeroed */
	uint16_t sleep_s;
	uint8_t paired_only;
} kept = {.mg_per_count = 1.164f, .zero_c = 22.0f, .sleep_s = SLEEP_S};

static int32_t gross_mg, tare_mg, raw;
static uint8_t flags;
static float cell_c = 22.0f;
static int battery_mv = 4000;
static int64_t window_until, moved_at;
static atomic_t connected;
K_SEM_DEFINE(ready, 0, 1);

/* -- what is said and heard over Bluetooth ----------------------------- */

static void weight_bytes(uint8_t *b)
{
	sys_put_le32(gross_mg - tare_mg, b);
	sys_put_le32(k_uptime_get_32(), b + 4);
	b[8] = flags;
	sys_put_le32(gross_mg, b + 9);
}

static bool allowed(struct bt_conn *c)
{
	return !kept.paired_only || bt_conn_get_security(c) >= BT_SECURITY_L2;
}

static ssize_t read_weight(struct bt_conn *c, const struct bt_gatt_attr *a, void *buf, uint16_t len, uint16_t off)
{
	uint8_t b[13];
	if (!allowed(c)) {
		return BT_GATT_ERR(BT_ATT_ERR_AUTHENTICATION);
	}
	weight_bytes(b);
	return bt_gatt_attr_read(c, a, buf, len, off, b, sizeof(b));
}

static void a_bond(const struct bt_bond_info *i, void *n)
{
	++*(int *)n;
}

static ssize_t read_status(struct bt_conn *c, const struct bt_gatt_attr *a, void *buf, uint16_t len, uint16_t off)
{
	const int64_t left = MAX(0, window_until - k_uptime_get()) / 1000;
	int bonds = 0;
	bt_foreach_bond(BT_ID_DEFAULT, a_bond, &bonds);
	const uint8_t b[4] = {1, (left > 0) | kept.paired_only << 3, (uint8_t)left, (uint8_t)bonds};
	return bt_gatt_attr_read(c, a, buf, len, off, b, sizeof(b));
}

static ssize_t read_settings(struct bt_conn *c, const struct bt_gatt_attr *a, void *buf, uint16_t len, uint16_t off)
{
	return bt_gatt_attr_read(c, a, buf, len, off, &kept, sizeof(kept));
}

static ssize_t write_settings(struct bt_conn *c, const struct bt_gatt_attr *a, const void *buf, uint16_t len,
			      uint16_t off, uint8_t fl)
{
	const uint8_t *b = buf;
	if (len != 3 || off != 0) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
	}
	kept.sleep_s = sys_get_le16(b);
	kept.paired_only = b[2] & 1;
	settings_save_one("gramma/kept", &kept, sizeof(kept));
	return len;
}

static void forget(const struct bt_bond_info *i, void *keep)
{
	if (!bt_addr_le_eq(&i->addr, keep)) {
		bt_unpair(BT_ID_DEFAULT, &i->addr);
	}
}

static ssize_t write_control(struct bt_conn *c, const struct bt_gatt_attr *a, const void *buf, uint16_t len,
			     uint16_t off, uint8_t fl)
{
	const uint8_t *b = buf;
	if (len == 1 && b[0] == 1) {
		tare_mg = gross_mg;
	} else if (len == 5 && b[0] == 2 && raw != kept.zero) {
		kept.mg_per_count = (float)sys_get_le32(b + 1) / (raw - kept.zero);
		settings_save_one("gramma/kept", &kept, sizeof(kept));
	} else if (len == 1 && b[0] == 3) {
		window_until = k_uptime_get() + PAIRING_S * 1000;
	} else if (len == 1 && b[0] == 4) {
		bt_foreach_bond(BT_ID_DEFAULT, forget, (void *)bt_conn_get_dst(c));
	} else {
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}
	return len;
}

BT_GATT_SERVICE_DEFINE(gramma, BT_GATT_PRIMARY_SERVICE(OWN(1)),
	BT_GATT_CHARACTERISTIC(OWN(2), BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_READ, read_weight, NULL, NULL),
	BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
	BT_GATT_CHARACTERISTIC(OWN(3), BT_GATT_CHRC_WRITE, BT_GATT_PERM_WRITE_ENCRYPT, NULL, write_control, NULL),
	BT_GATT_CHARACTERISTIC(OWN(4), BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_READ, read_status, NULL, NULL),
	BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
	BT_GATT_CHARACTERISTIC(OWN(5), BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE,
			       BT_GATT_PERM_READ_ENCRYPT | BT_GATT_PERM_WRITE_ENCRYPT, read_settings, write_settings, NULL),
	BT_GATT_CHARACTERISTIC(OWN(6), BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_NONE, NULL, NULL, NULL),
	BT_GATT_CCC(NULL, BT_GATT_PERM_READ_ENCRYPT | BT_GATT_PERM_WRITE_ENCRYPT));

static const struct bt_data ad[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
	BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_128_ENCODE(0x47d40001, 0x99aa, 0x4f88, 0x926c, 0xdbf4d93e78b8)),
	BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

static void advertise(struct k_work *w)
{
	bt_le_adv_start(BT_LE_ADV_CONN_FAST_2, ad, ARRAY_SIZE(ad), NULL, 0);
}
K_WORK_DEFINE(advertising, advertise);

static void on_connected(struct bt_conn *c, uint8_t err)
{
	if (err == 0 && atomic_inc(&connected) + 1 < CONFIG_BT_MAX_CONN) {
		k_work_submit(&advertising); /* there is room for another */
	}
}
static void on_disconnected(struct bt_conn *c, uint8_t why)
{
	atomic_dec(&connected);
	moved_at = k_uptime_get();
}
static void on_recycled(void)
{
	k_work_submit(&advertising);
}
BT_CONN_CB_DEFINE(conns) = {.connected = on_connected, .disconnected = on_disconnected, .recycled = on_recycled};

static enum bt_security_err may_pair(struct bt_conn *c, const struct bt_conn_pairing_feat *const f)
{
	return k_uptime_get() < window_until ? BT_SECURITY_ERR_SUCCESS : BT_SECURITY_ERR_PAIR_NOT_ALLOWED;
}
static const struct bt_conn_auth_cb auth = {.pairing_accept = may_pair};

static int load_kept(const char *key, size_t len, settings_read_cb rd, void *arg)
{
	return len == sizeof(kept) && rd(arg, &kept, len) == (ssize_t)len ? 0 : -EINVAL;
}
SETTINGS_STATIC_HANDLER_DEFINE(gramma_kept, "gramma", NULL, load_kept, NULL, NULL);

/* -- the amplifier ------------------------------------------------------ */

static struct gpio_callback on_dout;
static void data_ready(const struct device *d, struct gpio_callback *cb, uint32_t pins)
{
	gpio_pin_interrupt_configure_dt(&dout, GPIO_INT_DISABLE);
	k_sem_give(&ready);
}

static int32_t ads1232_read(void)
{
	uint32_t v = 0;
	const unsigned int key = irq_lock();
	for (int i = 0; i < 25; ++i) { /* the 25th puts DOUT back up */
		gpio_pin_set_dt(&sclk, 1);
		k_busy_wait(1);
		if (i < 24) {
			v = v << 1 | gpio_pin_get_dt(&dout);
		}
		gpio_pin_set_dt(&sclk, 0);
		k_busy_wait(1);
	}
	irq_unlock(key);
	return (int32_t)(v << 8) >> 8;
}

static void analog_power(bool on)
{
	if (!on) { /* its pins low first, or it is powered through them */
		gpio_pin_set_dt(&sclk, 0);
		gpio_pin_set_dt(&speed, 0);
		gpio_pin_set_dt(&pdwn, 0);
	}
	gpio_pin_set_dt(&analog, on);
	if (on) {
		k_msleep(5);
		gpio_pin_set_dt(&speed, 1);
		gpio_pin_set_dt(&pdwn, 1);
		k_busy_wait(30);
		gpio_pin_set_dt(&pdwn, 0);
		k_busy_wait(30);
		gpio_pin_set_dt(&pdwn, 1);
	}
}

/* -- warmth, battery, sleep --------------------------------------------- */

static void read_warmth(void)
{
	int16_t v = 0;
	struct adc_sequence s = {.buffer = &v, .buffer_size = sizeof(v)};
	adc_sequence_init_dt(&warmth, &s);
	if (adc_read_dt(&warmth, &s) == 0 && v > 0 && v < 4095) {
		const float ohms = 10000.0f * v / (4095 - v);
		const float c = 1.0f / (1.0f / 298.15f + logf(ohms / 10000.0f) / 3435.0f) - 273.15f;
		cell_c += 0.1f * (c - cell_c);
	}
}

static void read_battery(void)
{
	struct sensor_value v;
	if (sensor_sample_fetch(charger) == 0 && sensor_channel_get(charger, SENSOR_CHAN_GAUGE_VOLTAGE, &v) == 0) {
		battery_mv = sensor_value_to_milli(&v);
		bt_bas_set_battery_level(CLAMP((battery_mv - 3500) / 7, 0, 100));
	}
	static bool was_usb;
	if (sensor_channel_get(charger, (enum sensor_channel)SENSOR_CHAN_NPM13XX_CHARGER_VBUS_STATUS, &v) == 0) {
		if (v.val1 != 0 && !was_usb) {
			window_until = k_uptime_get() + PAIRING_S * 1000;
		}
		was_usb = v.val1 != 0;
	}
}

static void knocked(const struct device *d, const struct sensor_trigger *t)
{
	moved_at = k_uptime_get();
}

int main(void)
{
	static const struct sensor_trigger knock = {.type = SENSOR_TRIG_MOTION, .chan = SENSOR_CHAN_ACCEL_XYZ};
	static uint8_t raw_bytes[12];
	int64_t sum = 0;
	int n = 0, sent = 0, skip = 4;
	int32_t recent[10] = {0};

	gpio_pin_configure_dt(&sclk, GPIO_OUTPUT_LOW);
	gpio_pin_configure_dt(&pdwn, GPIO_OUTPUT_LOW);
	gpio_pin_configure_dt(&speed, GPIO_OUTPUT_LOW);
	gpio_pin_configure_dt(&analog, GPIO_OUTPUT_LOW);
	gpio_pin_configure_dt(&dout, GPIO_INPUT);
	gpio_init_callback(&on_dout, data_ready, BIT(dout.pin));
	gpio_add_callback_dt(&dout, &on_dout);
	adc_channel_setup_dt(&warmth);
	sensor_trigger_set(motion, &knock, knocked);

	bt_enable(NULL);
	bt_conn_auth_cb_register(&auth);
	settings_load();
	advertise(NULL);
	analog_power(true);

	for (;;) {
		gpio_pin_interrupt_configure_dt(&dout, GPIO_INT_LEVEL_LOW);
		if (k_sem_take(&ready, K_MSEC(100)) != 0) {
			continue;
		}
		const int32_t v = ads1232_read();
		if (skip > 0) {
			--skip;
			continue;
		}
		sum += v;
		if (++n < 8) {
			continue;
		}
		raw = (int32_t)(sum / 8);
		sum = n = 0;
		read_warmth();
		const float g = (raw - kept.zero - (cell_c - kept.zero_c) * kept.counts_per_c) * kept.mg_per_count;
		const int32_t now_mg = (int32_t)lroundf(g);
		if (abs(now_mg - gross_mg) > 1000) {
			moved_at = k_uptime_get();
		}
		gross_mg = now_mg;
		recent[sent % 10] = gross_mg;
		int32_t lo = gross_mg, hi = gross_mg;
		for (int i = 0; i < 10; ++i) {
			lo = MIN(lo, recent[i]);
			hi = MAX(hi, recent[i]);
		}
		flags = (hi - lo <= 150) | (gross_mg > 5000000) << 1;

		uint8_t b[13];
		weight_bytes(b);
		bt_gatt_notify(NULL, &gramma.attrs[2], b, sizeof(b));
		sys_put_le32(raw, raw_bytes);
		sys_put_le32(k_uptime_get_32(), raw_bytes + 4);
		sys_put_le16((int16_t)(cell_c * 100.0f), raw_bytes + 8);
		sys_put_le16(battery_mv, raw_bytes + 10);
		bt_gatt_notify(NULL, &gramma.attrs[13], raw_bytes, sizeof(raw_bytes));
		if (++sent % 50 == 0) {
			read_battery();
			printk("%d mg, %d mV\n", gross_mg, battery_mv);
		}
		if (atomic_get(&connected) == 0 && k_uptime_get() - moved_at > kept.sleep_s * 1000LL) {
			analog_power(false);
			bt_le_adv_stop();
			sys_poweroff(); /* the LIS2DW12's INT1 wakes it */
		}
	}
}
