/* Anyone may read the weight, as in ../access.md. Nothing can be written. */

#include "radio.h"

#include <string.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/kernel.h>

#define OWN_ENCODED(x) BT_UUID_128_ENCODE(0x47d40000 + (x), 0x99aa, 0x4f88, 0x926c, 0xdbf4d93e78b8)
#define OWN(x) BT_UUID_DECLARE_128(OWN_ENCODED(x))

static uint8_t latest[13];
static struct k_spinlock lock;
static atomic_t connected;

static void copy_latest(uint8_t *b)
{
	K_SPINLOCK(&lock) {
		memcpy(b, latest, sizeof(latest));
	}
}

static ssize_t read_weight(struct bt_conn *c, const struct bt_gatt_attr *a, void *buf, uint16_t len,
			   uint16_t off)
{
	uint8_t b[sizeof(latest)];
	copy_latest(b);
	return bt_gatt_attr_read(c, a, buf, len, off, b, sizeof(b));
}

BT_GATT_SERVICE_DEFINE(gramma, BT_GATT_PRIMARY_SERVICE(OWN(1)),
	BT_GATT_CHARACTERISTIC(OWN(2), BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_READ,
			       read_weight, NULL, NULL),
	BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE));

static const struct bt_data ad[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
	BT_DATA_BYTES(BT_DATA_UUID128_ALL, OWN_ENCODED(1)),
	BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

static void advertise(struct k_work *w)
{
	bt_le_adv_start(BT_LE_ADV_CONN_FAST_2, ad, ARRAY_SIZE(ad), NULL, 0);
}
static K_WORK_DEFINE(advertising, advertise);

static void on_connected(struct bt_conn *c, uint8_t err)
{
	if (err == 0) {
		atomic_inc(&connected);
	}
	k_work_submit(&advertising); /* there may be room for another */
}
static void on_disconnected(struct bt_conn *c, uint8_t why)
{
	atomic_dec(&connected);
}
static void on_recycled(void)
{
	k_work_submit(&advertising);
}
BT_CONN_CB_DEFINE(conns) = {
	.connected = on_connected, .disconnected = on_disconnected, .recycled = on_recycled};

/* On a queue of its own: a phone that walked off must not hold up the weighing. */
static K_THREAD_STACK_DEFINE(sender_stack, 2048);
static struct k_work_q sender;

static void send(struct k_work *w)
{
	uint8_t b[sizeof(latest)];
	copy_latest(b);
	bt_gatt_notify(NULL, &gramma.attrs[2], b, sizeof(b));
}
static K_WORK_DEFINE(sending, send);

int radio_start(void)
{
	k_work_queue_start(&sender, sender_stack, K_THREAD_STACK_SIZEOF(sender_stack), 10, NULL);
	const int err = bt_enable(NULL);
	if (err) {
		return err;
	}
	return bt_le_adv_start(BT_LE_ADV_CONN_FAST_2, ad, ARRAY_SIZE(ad), NULL, 0);
}

void radio_weight(const uint8_t message[13])
{
	K_SPINLOCK(&lock) {
		memcpy(latest, message, sizeof(latest));
	}
	if (atomic_get(&connected) > 0) {
		k_work_submit_to_queue(&sender, &sending);
	}
}

int radio_connected(void)
{
	return (int)atomic_get(&connected);
}
