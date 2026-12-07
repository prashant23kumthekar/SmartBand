/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * If the DFU button is held, or the application slot is empty/bad, stay
 * here and accept a BLE image. Otherwise hash slot0 and jump.
 */

#include "ble_dfu.h"
#include "dfu_flag.h"
#include "flash_img.h"
#include "img.h"
#include "jump.h"

#include <string.h>

#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#define LED0_NODE DT_ALIAS(led0)

static bool dfu_button_held(void)
{
#if DT_NODE_EXISTS(DT_ALIAS(sw0))
	const struct gpio_dt_spec btn = GPIO_DT_SPEC_GET(DT_ALIAS(sw0), gpios);

	if (!gpio_is_ready_dt(&btn)) {
		return false;
	}
	if (gpio_pin_configure_dt(&btn, GPIO_INPUT) != 0) {
		return false;
	}
	k_msleep(20);
	return gpio_pin_get_dt(&btn) != 0;
#else
	return false;
#endif
}

static bool app_is_valid(void)
{
	struct img_trailer t;
	uint8_t digest[32];

	if (flash_img_read_trailer(&t) != 0) {
		return false;
	}
	if (t.magic != IMG_MAGIC || t.valid != IMG_VALID || t.size == 0) {
		return false;
	}
	if (flash_img_hash(t.size, digest) != 0) {
		return false;
	}
	if (memcmp(digest, t.sha256, 32) != 0) {
		printk("btl: stored hash mismatch\n");
		return false;
	}
	if (!flash_img_vectors_ok()) {
		printk("btl: vectors rejected\n");
		return false;
	}
	return true;
}

int main(void)
{
	bool led_ready = false;
	const struct gpio_dt_spec led = GPIO_DT_SPEC_GET_OR(LED0_NODE, gpios, {0});

	printk("SmartBand bootloader\n");

	if (flash_img_init() != 0) {
		return 0;
	}

	if (dfu_stay_requested()) {
		printk("btl: application requested DFU, staying\n");
	} else if (!dfu_button_held() && app_is_valid()) {
		jump_to_application();
	}

	if (led.port && gpio_is_ready_dt(&led) &&
	    gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE) == 0) {
		led_ready = true;
	}

	(void)ble_dfu_start();

	while (1) {
		if (led_ready) {
			(void)gpio_pin_toggle_dt(&led);
		}
		k_msleep(400);
	}

	return 0;
}
