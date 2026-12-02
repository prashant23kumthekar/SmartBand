/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Stop the BLE stack, then remap VTOR and enter the application reset
 * handler in slot0.
 */

#include "jump.h"
#include "flash_img.h"

#include <cmsis_core.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/drivers/timer/system_timer.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

void jump_to_application(void)
{
	uint32_t vtor = (uint32_t)flash_img_slot_addr();
	uint32_t *vec = (uint32_t *)vtor;
	uint32_t sp = vec[0];
	uint32_t reset = vec[1];
	unsigned int key;
	int i;

	printk("jump to app 0x%x sp 0x%x reset 0x%x\n", vtor, sp, reset);
	(void)bt_disable();

	key = irq_lock();
	sys_clock_disable();

	for (i = 0; i < 8; i++) {
		NVIC->ICER[i] = 0xffffffffu;
		NVIC->ICPR[i] = 0xffffffffu;
	}

#if defined(CONFIG_ARM_MPU)
	MPU->CTRL = 0;
#endif

	SCB->VTOR = vtor;
	__DSB();
	__ISB();
	__set_MSP(sp);
	((void (*)(void))reset)();

	irq_unlock(key);
}
