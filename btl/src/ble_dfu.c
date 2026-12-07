/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * GATT DFU in the bootloader.
 *
 *  Service   fb5a00e0-6c4b-4a5a-9f10-b1c2d3e4f500
 *  Control   fb5a00e1  START / ABORT / VALIDATE / ACTIVATE
 *  Data      fb5a00e2  offset(le32) + crc16(le16) + payload
 *  Version   fb5a00e3  hw_id[16] + bl_version(le32) + app_version(le32)
 *  Progress  fb5a00e4  bytes written (le32), notify
 *  Status    fb5a00e5  uint8 + error id
 */

#include "ble_dfu.h"
#include "dfu_flag.h"
#include "flash_img.h"
#include "img.h"

#include <string.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/crc.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/reboot.h>

#define OTA_OP_START	0x01
#define OTA_OP_ABORT	0x02
#define OTA_OP_VALIDATE	0x03
#define OTA_OP_ACTIVATE	0x04

#define ST_IDLE		0
#define ST_RX		1
#define ST_VERIFY	2
#define ST_VALID	3
#define ST_ERROR	4

#define ERR_HASH	7
#define ERR_ROLLBACK	8
#define ERR_HWID	9
#define ERR_NOSPC	10
#define ERR_CRC		4
#define ERR_TIMEOUT	5
#define ERR_SIZE	1

#define START_FAIL_LIMIT	5
#define SESSION_TIMEOUT_MS	(1800 * 1000)

static const struct bt_uuid_128 svc_uuid =
	BT_UUID_INIT_128(BT_UUID_128_ENCODE(0xfb5a00e0, 0x6c4b, 0x4a5a, 0x9f10,
					    0xb1c2d3e4f500));
static const struct bt_uuid_128 ctrl_uuid =
	BT_UUID_INIT_128(BT_UUID_128_ENCODE(0xfb5a00e1, 0x6c4b, 0x4a5a, 0x9f10,
					    0xb1c2d3e4f500));
static const struct bt_uuid_128 data_uuid =
	BT_UUID_INIT_128(BT_UUID_128_ENCODE(0xfb5a00e2, 0x6c4b, 0x4a5a, 0x9f10,
					    0xb1c2d3e4f500));
static const struct bt_uuid_128 ver_uuid =
	BT_UUID_INIT_128(BT_UUID_128_ENCODE(0xfb5a00e3, 0x6c4b, 0x4a5a, 0x9f10,
					    0xb1c2d3e4f500));
static const struct bt_uuid_128 prog_uuid =
	BT_UUID_INIT_128(BT_UUID_128_ENCODE(0xfb5a00e4, 0x6c4b, 0x4a5a, 0x9f10,
					    0xb1c2d3e4f500));
static const struct bt_uuid_128 st_uuid =
	BT_UUID_INIT_128(BT_UUID_128_ENCODE(0xfb5a00e5, 0x6c4b, 0x4a5a, 0x9f10,
					    0xb1c2d3e4f500));

static uint8_t status = ST_IDLE;
static uint8_t err_id;
static uint32_t expect_size;
static uint32_t expect_ver;
static uint8_t expect_sha[32];
static uint32_t bytes_got;
static uint32_t last_prog;
static uint32_t min_version;
static uint8_t start_fails;
static bool prog_notify;
static bool st_notify;

static void session_timeout(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(session_work, session_timeout);

static ssize_t write_ctrl(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			  const void *buf, uint16_t len, uint16_t offset,
			  uint8_t flags);
static ssize_t write_data(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			  const void *buf, uint16_t len, uint16_t offset,
			  uint8_t flags);

static void set_status(uint8_t st, uint8_t err)
{
	status = st;
	err_id = err;
}

static void arm_session(void)
{
	k_work_reschedule(&session_work, K_MSEC(SESSION_TIMEOUT_MS));
}

static void session_timeout(struct k_work *work)
{
	ARG_UNUSED(work);
	set_status(ST_ERROR, ERR_TIMEOUT);
	printk("dfu: session timeout\n");
}

static ssize_t read_version(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			    void *buf, uint16_t len, uint16_t offset)
{
	uint8_t out[24];
	struct img_trailer t;
	uint32_t app_ver = 0;

	memset(out, 0, sizeof(out));
	memcpy(out, IMG_HW_ID, strlen(IMG_HW_ID));
	sys_put_le32(BTL_VERSION, &out[16]);
	if (flash_img_read_trailer(&t) == 0 && t.magic == IMG_MAGIC &&
	    t.valid == IMG_VALID) {
		app_ver = t.version;
		if (t.version > min_version) {
			min_version = t.version;
		}
	}
	sys_put_le32(app_ver, &out[20]);
	return bt_gatt_attr_read(conn, attr, buf, len, offset, out, sizeof(out));
}

static ssize_t read_progress(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			     void *buf, uint16_t len, uint16_t offset)
{
	uint8_t out[4];

	sys_put_le32(bytes_got, out);
	return bt_gatt_attr_read(conn, attr, buf, len, offset, out, sizeof(out));
}

static ssize_t read_status(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			   void *buf, uint16_t len, uint16_t offset)
{
	uint8_t out[2] = { status, err_id };

	return bt_gatt_attr_read(conn, attr, buf, len, offset, out, sizeof(out));
}

static void prog_ccc(const struct bt_gatt_attr *attr, uint16_t value)
{
	ARG_UNUSED(attr);
	prog_notify = (value == BT_GATT_CCC_NOTIFY);
}

static void st_ccc(const struct bt_gatt_attr *attr, uint16_t value)
{
	ARG_UNUSED(attr);
	st_notify = (value == BT_GATT_CCC_NOTIFY);
}

BT_GATT_SERVICE_DEFINE(ota_svc,
	BT_GATT_PRIMARY_SERVICE(&svc_uuid),
	BT_GATT_CHARACTERISTIC(&ctrl_uuid.uuid,
			       BT_GATT_CHRC_WRITE,
			       BT_GATT_PERM_WRITE,
			       NULL, write_ctrl, NULL),
	BT_GATT_CHARACTERISTIC(&data_uuid.uuid,
			       BT_GATT_CHRC_WRITE | BT_GATT_CHRC_WRITE_WITHOUT_RESP,
			       BT_GATT_PERM_WRITE,
			       NULL, write_data, NULL),
	BT_GATT_CHARACTERISTIC(&ver_uuid.uuid,
			       BT_GATT_CHRC_READ,
			       BT_GATT_PERM_READ,
			       read_version, NULL, NULL),
	BT_GATT_CHARACTERISTIC(&prog_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_READ,
			       read_progress, NULL, NULL),
	BT_GATT_CCC(prog_ccc, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
	BT_GATT_CHARACTERISTIC(&st_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_READ,
			       read_status, NULL, NULL),
	BT_GATT_CCC(st_ccc, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
);

static void notify_progress(void)
{
	uint8_t out[4];

	if (!prog_notify) {
		return;
	}
	if ((bytes_got - last_prog) < 4096 && bytes_got != expect_size) {
		return;
	}
	last_prog = bytes_got;
	sys_put_le32(bytes_got, out);
	(void)bt_gatt_notify(NULL, &ota_svc.attrs[8], out, sizeof(out));
}

static void notify_status(void)
{
	uint8_t out[2] = { status, err_id };

	if (st_notify) {
		(void)bt_gatt_notify(NULL, &ota_svc.attrs[11], out, sizeof(out));
	}
}

static ssize_t handle_start(const uint8_t *data, uint16_t len)
{
	char hw[IMG_HW_ID_LEN + 1];
	int err;

	if (start_fails >= START_FAIL_LIMIT) {
		set_status(ST_ERROR, ERR_SIZE);
		return BT_GATT_ERR(BT_ATT_ERR_AUTHORIZATION);
	}

	if (len < (1 + 4 + 4 + 32 + IMG_HW_ID_LEN)) {
		start_fails++;
		set_status(ST_ERROR, ERR_SIZE);
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
	}

	memset(hw, 0, sizeof(hw));
	memcpy(hw, &data[1 + 4 + 4 + 32], IMG_HW_ID_LEN);
	if (strncmp(hw, IMG_HW_ID, strlen(IMG_HW_ID)) != 0) {
		start_fails++;
		set_status(ST_ERROR, ERR_HWID);
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}

	expect_size = sys_get_le32(&data[1]);
	expect_ver = sys_get_le32(&data[5]);
	memcpy(expect_sha, &data[9], 32);

	if (expect_size == 0 ||
	    expect_size > (flash_img_slot_size() - IMG_TRAILER_SIZE)) {
		start_fails++;
		set_status(ST_ERROR, ERR_NOSPC);
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}

	if (expect_ver < min_version) {
		start_fails++;
		set_status(ST_ERROR, ERR_ROLLBACK);
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}

	err = flash_img_erase_slot();
	if (err) {
		set_status(ST_ERROR, ERR_NOSPC);
		return BT_GATT_ERR(BT_ATT_ERR_UNLIKELY);
	}

	bytes_got = 0;
	last_prog = 0;
	set_status(ST_RX, 0);
	arm_session();
	printk("dfu: start size %u ver 0x%x\n", expect_size, expect_ver);
	return (ssize_t)len;
}

static ssize_t handle_abort(void)
{
	k_work_cancel_delayable(&session_work);
	bytes_got = 0;
	set_status(ST_IDLE, 0);
	printk("dfu: abort\n");
	return 1;
}

static ssize_t handle_validate(void)
{
	uint8_t digest[32];
	struct img_trailer t;
	int err;

	set_status(ST_VERIFY, 0);
	notify_status();

	if (bytes_got != expect_size) {
		set_status(ST_ERROR, ERR_SIZE);
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}

	err = flash_img_hash(expect_size, digest);
	if (err || memcmp(digest, expect_sha, 32) != 0) {
		set_status(ST_ERROR, ERR_HASH);
		printk("dfu: hash mismatch\n");
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}

	if (!flash_img_vectors_ok()) {
		set_status(ST_ERROR, ERR_HASH);
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}

	memset(&t, 0xff, sizeof(t));
	t.magic = IMG_MAGIC;
	t.size = expect_size;
	t.version = expect_ver;
	memcpy(t.sha256, digest, 32);
	t.valid = IMG_VALID;
	err = flash_img_write_trailer(&t);
	if (err) {
		set_status(ST_ERROR, ERR_NOSPC);
		return BT_GATT_ERR(BT_ATT_ERR_UNLIKELY);
	}

	if (expect_ver > min_version) {
		min_version = expect_ver;
	}
	k_work_cancel_delayable(&session_work);
	set_status(ST_VALID, 0);
	printk("dfu: image valid\n");
	return 1;
}

static ssize_t handle_activate(void)
{
	if (status != ST_VALID) {
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}

	printk("dfu: activate, reboot\n");
	dfu_clear_stay();
	k_msleep(200);
	sys_reboot(SYS_REBOOT_COLD);
	return 1;
}

static ssize_t write_ctrl(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			  const void *buf, uint16_t len, uint16_t offset,
			  uint8_t flags)
{
	const uint8_t *p = buf;
	ssize_t rc;

	ARG_UNUSED(conn);
	ARG_UNUSED(attr);
	ARG_UNUSED(flags);

	if (offset != 0 || len < 1) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}

	switch (p[0]) {
	case OTA_OP_START:
		rc = handle_start(p, len);
		break;
	case OTA_OP_ABORT:
		rc = handle_abort();
		break;
	case OTA_OP_VALIDATE:
		rc = handle_validate();
		break;
	case OTA_OP_ACTIVATE:
		rc = handle_activate();
		break;
	default:
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}

	notify_status();
	if (rc < 0) {
		return rc;
	}
	return len;
}

static ssize_t write_data(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			  const void *buf, uint16_t len, uint16_t offset,
			  uint8_t flags)
{
	const uint8_t *p = buf;
	uint32_t off;
	uint16_t crc;
	uint16_t got;
	const uint8_t *payload;
	uint16_t plen;
	int err;

	ARG_UNUSED(conn);
	ARG_UNUSED(attr);
	ARG_UNUSED(offset);
	ARG_UNUSED(flags);

	if (status != ST_RX) {
		return BT_GATT_ERR(BT_ATT_ERR_WRITE_NOT_PERMITTED);
	}
	if (len < 6) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
	}

	off = sys_get_le32(p);
	crc = sys_get_le16(&p[4]);
	payload = &p[6];
	plen = len - 6;
	got = crc16_itu_t(0, payload, plen);
	if (got != crc) {
		set_status(ST_ERROR, ERR_CRC);
		notify_status();
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}
	if (off != bytes_got || (off + plen) > expect_size) {
		set_status(ST_ERROR, ERR_SIZE);
		notify_status();
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}

	err = flash_img_write(off, payload, plen);
	if (err) {
		set_status(ST_ERROR, ERR_NOSPC);
		notify_status();
		return BT_GATT_ERR(BT_ATT_ERR_UNLIKELY);
	}

	bytes_got += plen;
	arm_session();
	notify_progress();
	return len;
}

static const struct bt_data ad[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
	BT_DATA_BYTES(BT_DATA_UUID128_ALL,
		      BT_UUID_128_ENCODE(0xfb5a00e0, 0x6c4b, 0x4a5a, 0x9f10,
					 0xb1c2d3e4f500)),
};

static const struct bt_data sd[] = {
	BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME,
		sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

static void connected(struct bt_conn *conn, uint8_t err)
{
	ARG_UNUSED(conn);
	printk("dfu: connected (%u)\n", err);
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	ARG_UNUSED(conn);
	printk("dfu: disconnected (%u)\n", reason);
}

BT_CONN_CB_DEFINE(dfu_conn) = {
	.connected = connected,
	.disconnected = disconnected,
};

int ble_dfu_start(void)
{
	int err;
	struct img_trailer t;

	if (flash_img_read_trailer(&t) == 0 && t.magic == IMG_MAGIC &&
	    t.valid == IMG_VALID) {
		min_version = t.version;
	}

	err = bt_enable(NULL);
	if (err) {
		printk("dfu: bt_enable %d\n", err);
		return err;
	}

	err = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, ad, ARRAY_SIZE(ad), sd,
			      ARRAY_SIZE(sd));
	if (err) {
		printk("dfu: adv %d\n", err);
		return err;
	}

	printk("dfu: advertising %s\n", CONFIG_BT_DEVICE_NAME);
	return 0;
}
