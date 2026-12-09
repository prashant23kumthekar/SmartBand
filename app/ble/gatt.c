/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Activity service: steps and a moving flag.
 *
 *  Service  fb5a0001-6c4b-4a5a-9f10-b1c2d3e4f500
 *  Steps    fb5a0002-6c4b-4a5a-9f10-b1c2d3e4f500  uint32 little-endian
 *  Moving   fb5a0003-6c4b-4a5a-9f10-b1c2d3e4f500  uint8, 1 while the IMU
 *                                                 reports motion
 *  Enter DFU fb5a0004-6c4b-4a5a-9f10-b1c2d3e4f500  write 0x01 → stay in
 *                                                 bootloader after reboot
 *  HRV      fb5a0005  uint16 LE, RMSSD in 0.1 ms (0 = none)
 *  RR       fb5a0006  uint16 LE, breaths/min × 10 (0 = none)
 *  RHR      fb5a0007  uint8 bpm, quiet-burst rest HR (0 = none)
 *  Skin T   fb5a0008  int16 LE, centi-degrees C
 */

#include "gatt.h"

#include "band.h"

#include <hal/nrf_power.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/reboot.h>

#define DFU_STAY_MAGIC 0xB1u

static const struct bt_uuid_128 activity_svc_uuid =
	BT_UUID_INIT_128(BT_UUID_128_ENCODE(0xfb5a0001, 0x6c4b, 0x4a5a, 0x9f10, 0xb1c2d3e4f500));
static const struct bt_uuid_128 steps_uuid =
	BT_UUID_INIT_128(BT_UUID_128_ENCODE(0xfb5a0002, 0x6c4b, 0x4a5a, 0x9f10, 0xb1c2d3e4f500));
static const struct bt_uuid_128 moving_uuid =
	BT_UUID_INIT_128(BT_UUID_128_ENCODE(0xfb5a0003, 0x6c4b, 0x4a5a, 0x9f10, 0xb1c2d3e4f500));
static const struct bt_uuid_128 enter_dfu_uuid =
	BT_UUID_INIT_128(BT_UUID_128_ENCODE(0xfb5a0004, 0x6c4b, 0x4a5a, 0x9f10, 0xb1c2d3e4f500));
static const struct bt_uuid_128 hrv_uuid =
	BT_UUID_INIT_128(BT_UUID_128_ENCODE(0xfb5a0005, 0x6c4b, 0x4a5a, 0x9f10, 0xb1c2d3e4f500));
static const struct bt_uuid_128 rr_uuid =
	BT_UUID_INIT_128(BT_UUID_128_ENCODE(0xfb5a0006, 0x6c4b, 0x4a5a, 0x9f10, 0xb1c2d3e4f500));
static const struct bt_uuid_128 rhr_uuid =
	BT_UUID_INIT_128(BT_UUID_128_ENCODE(0xfb5a0007, 0x6c4b, 0x4a5a, 0x9f10, 0xb1c2d3e4f500));
static const struct bt_uuid_128 skin_uuid =
	BT_UUID_INIT_128(BT_UUID_128_ENCODE(0xfb5a0008, 0x6c4b, 0x4a5a, 0x9f10, 0xb1c2d3e4f500));

static bool steps_notify;
static bool moving_notify;
static bool hrv_notify;
static bool rr_notify;
static bool rhr_notify;
static bool skin_notify;

static void steps_ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	ARG_UNUSED(attr);
	steps_notify = (value == BT_GATT_CCC_NOTIFY);
}

static void moving_ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	ARG_UNUSED(attr);
	moving_notify = (value == BT_GATT_CCC_NOTIFY);
}

static void hrv_ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	ARG_UNUSED(attr);
	hrv_notify = (value == BT_GATT_CCC_NOTIFY);
}

static void rr_ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	ARG_UNUSED(attr);
	rr_notify = (value == BT_GATT_CCC_NOTIFY);
}

static void rhr_ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	ARG_UNUSED(attr);
	rhr_notify = (value == BT_GATT_CCC_NOTIFY);
}

static void skin_ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	ARG_UNUSED(attr);
	skin_notify = (value == BT_GATT_CCC_NOTIFY);
}

static ssize_t read_steps(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			  void *buf, uint16_t len, uint16_t offset)
{
	uint32_t steps;

	ARG_UNUSED(attr);
	k_mutex_lock(&band.lock, K_FOREVER);
	steps = sys_cpu_to_le32(band.steps);
	k_mutex_unlock(&band.lock);

	return bt_gatt_attr_read(conn, attr, buf, len, offset, &steps, sizeof(steps));
}

static void enter_dfu_work(struct k_work *work)
{
	ARG_UNUSED(work);
	printk("app: reboot into DFU bootloader\n");
	nrf_power_gpregret_set(NRF_POWER, 0, DFU_STAY_MAGIC);
	sys_reboot(SYS_REBOOT_COLD);
}

static K_WORK_DELAYABLE_DEFINE(dfu_reboot_work, enter_dfu_work);

static ssize_t write_enter_dfu(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			       const void *buf, uint16_t len, uint16_t offset,
			       uint8_t flags)
{
	const uint8_t *p = buf;

	ARG_UNUSED(conn);
	ARG_UNUSED(attr);
	ARG_UNUSED(flags);

	if (offset != 0 || len < 1 || p[0] != 0x01) {
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}

	k_work_schedule(&dfu_reboot_work, K_MSEC(250));
	return len;
}

static ssize_t read_moving(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			   void *buf, uint16_t len, uint16_t offset)
{
	uint8_t moving;

	ARG_UNUSED(attr);
	k_mutex_lock(&band.lock, K_FOREVER);
	moving = band.moving ? 1U : 0U;
	k_mutex_unlock(&band.lock);

	return bt_gatt_attr_read(conn, attr, buf, len, offset, &moving, sizeof(moving));
}

static ssize_t read_hrv(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			void *buf, uint16_t len, uint16_t offset)
{
	uint16_t value;

	ARG_UNUSED(attr);
	k_mutex_lock(&band.lock, K_FOREVER);
	value = sys_cpu_to_le16(band.hrv_rmssd_deci);
	k_mutex_unlock(&band.lock);
	return bt_gatt_attr_read(conn, attr, buf, len, offset, &value, sizeof(value));
}

static ssize_t read_rr(struct bt_conn *conn, const struct bt_gatt_attr *attr,
		       void *buf, uint16_t len, uint16_t offset)
{
	uint16_t value;

	ARG_UNUSED(attr);
	k_mutex_lock(&band.lock, K_FOREVER);
	value = sys_cpu_to_le16(band.rr_deci);
	k_mutex_unlock(&band.lock);
	return bt_gatt_attr_read(conn, attr, buf, len, offset, &value, sizeof(value));
}

static ssize_t read_rhr(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			void *buf, uint16_t len, uint16_t offset)
{
	uint8_t value;

	ARG_UNUSED(attr);
	k_mutex_lock(&band.lock, K_FOREVER);
	value = band.rhr_bpm;
	k_mutex_unlock(&band.lock);
	return bt_gatt_attr_read(conn, attr, buf, len, offset, &value, sizeof(value));
}

static ssize_t read_skin(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			 void *buf, uint16_t len, uint16_t offset)
{
	int16_t value = 0;

	ARG_UNUSED(attr);
	k_mutex_lock(&band.lock, K_FOREVER);
	if (band.skin_temp_present) {
		value = sys_cpu_to_le16((uint16_t)band.skin_temp_centi);
	}
	k_mutex_unlock(&band.lock);
	return bt_gatt_attr_read(conn, attr, buf, len, offset, &value, sizeof(value));
}

BT_GATT_SERVICE_DEFINE(activity_svc,
	BT_GATT_PRIMARY_SERVICE(&activity_svc_uuid),
	BT_GATT_CHARACTERISTIC(&steps_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_READ, read_steps, NULL, NULL),
	BT_GATT_CCC(steps_ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
	BT_GATT_CHARACTERISTIC(&moving_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_READ, read_moving, NULL, NULL),
	BT_GATT_CCC(moving_ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
	BT_GATT_CHARACTERISTIC(&hrv_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_READ, read_hrv, NULL, NULL),
	BT_GATT_CCC(hrv_ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
	BT_GATT_CHARACTERISTIC(&rr_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_READ, read_rr, NULL, NULL),
	BT_GATT_CCC(rr_ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
	BT_GATT_CHARACTERISTIC(&rhr_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_READ, read_rhr, NULL, NULL),
	BT_GATT_CCC(rhr_ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
	BT_GATT_CHARACTERISTIC(&skin_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_READ, read_skin, NULL, NULL),
	BT_GATT_CCC(skin_ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
	BT_GATT_CHARACTERISTIC(&enter_dfu_uuid.uuid,
			       BT_GATT_CHRC_WRITE,
			       BT_GATT_PERM_WRITE, NULL, write_enter_dfu, NULL),
);

void gatt_activity_notify(void)
{
	uint32_t steps;
	uint8_t moving;
	uint16_t hrv;
	uint16_t rr;
	uint8_t rhr;
	int16_t skin = 0;
	bool skin_ok;

	k_mutex_lock(&band.lock, K_FOREVER);
	steps = sys_cpu_to_le32(band.steps);
	moving = band.moving ? 1U : 0U;
	hrv = sys_cpu_to_le16(band.hrv_rmssd_deci);
	rr = sys_cpu_to_le16(band.rr_deci);
	rhr = band.rhr_bpm;
	skin_ok = band.skin_temp_present;
	if (skin_ok) {
		skin = sys_cpu_to_le16((uint16_t)band.skin_temp_centi);
	}
	k_mutex_unlock(&band.lock);

	if (steps_notify) {
		(void)bt_gatt_notify(NULL, &activity_svc.attrs[2], &steps, sizeof(steps));
	}
	if (moving_notify) {
		(void)bt_gatt_notify(NULL, &activity_svc.attrs[5], &moving, sizeof(moving));
	}
	if (hrv_notify) {
		(void)bt_gatt_notify(NULL, &activity_svc.attrs[8], &hrv, sizeof(hrv));
	}
	if (rr_notify) {
		(void)bt_gatt_notify(NULL, &activity_svc.attrs[11], &rr, sizeof(rr));
	}
	if (rhr_notify) {
		(void)bt_gatt_notify(NULL, &activity_svc.attrs[14], &rhr, sizeof(rhr));
	}
	if (skin_notify && skin_ok) {
		(void)bt_gatt_notify(NULL, &activity_svc.attrs[17], &skin, sizeof(skin));
	}
}
