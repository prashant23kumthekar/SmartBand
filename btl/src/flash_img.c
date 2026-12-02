/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Application-slot flash driver on top of Zephyr flash_area (nRF NVMC).
 * Writes are 4-byte aligned; a small pad buffer absorbs GATT chunk tails.
 */

#include "flash_img.h"
#include "sha256.h"

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/util.h>

static const struct flash_area *slot;
static uint8_t pending[4];
static uint8_t pending_len;
static uint32_t pending_off;

int flash_img_init(void)
{
	int err = flash_area_open(FIXED_PARTITION_ID(slot0_partition), &slot);

	if (err) {
		printk("flash: open slot0 failed %d\n", err);
		return err;
	}

	printk("flash: slot0 0x%lx size %u\n",
	       (unsigned long)slot->fa_off, slot->fa_size);
	return 0;
}

uint32_t flash_img_slot_size(void)
{
	return slot->fa_size;
}

uintptr_t flash_img_slot_addr(void)
{
	return (uintptr_t)slot->fa_off;
}

int flash_img_erase_slot(void)
{
	pending_len = 0;
	pending_off = 0;
	return flash_area_erase(slot, 0, slot->fa_size);
}

static int flush_pending(void)
{
	int err;

	if (pending_len == 0) {
		return 0;
	}

	memset(pending + pending_len, 0xff, sizeof(pending) - pending_len);
	err = flash_area_write(slot, pending_off, pending, 4);
	pending_len = 0;
	return err;
}

int flash_img_write(uint32_t off, const void *data, size_t len)
{
	const uint8_t *p = data;
	int err;

	if ((off + len) > (slot->fa_size - IMG_TRAILER_SIZE)) {
		return -ENOSPC;
	}

	if (pending_len) {
		if (off != (pending_off + pending_len)) {
			return -EINVAL;
		}
		while (len && pending_len < 4) {
			pending[pending_len++] = *p++;
			off++;
			len--;
		}
		if (pending_len < 4) {
			return 0;
		}
		err = flash_area_write(slot, pending_off, pending, 4);
		pending_len = 0;
		if (err) {
			return err;
		}
	} else if (off & 0x3u) {
		return -EINVAL;
	}

	if (len >= 4) {
		size_t aligned = len & ~0x3u;

		err = flash_area_write(slot, off, p, aligned);
		if (err) {
			return err;
		}
		off += aligned;
		p += aligned;
		len -= aligned;
	}

	if (len) {
		pending_off = off;
		memcpy(pending, p, len);
		pending_len = (uint8_t)len;
	}

	return 0;
}

int flash_img_read(uint32_t off, void *data, size_t len)
{
	if ((off + len) > slot->fa_size) {
		return -EINVAL;
	}

	return flash_area_read(slot, off, data, len);
}

int flash_img_write_trailer(const struct img_trailer *t)
{
	uint32_t off = slot->fa_size - IMG_TRAILER_SIZE;
	int err = flush_pending();

	if (err) {
		return err;
	}

	return flash_area_write(slot, off, t, sizeof(*t));
}

int flash_img_read_trailer(struct img_trailer *t)
{
	uint32_t off = slot->fa_size - IMG_TRAILER_SIZE;

	return flash_area_read(slot, off, t, sizeof(*t));
}

int flash_img_hash(uint32_t size, uint8_t digest[32])
{
	struct sha256_ctx ctx;
	uint8_t buf[256];
	uint32_t off = 0;

	if (size > (slot->fa_size - IMG_TRAILER_SIZE)) {
		return -EINVAL;
	}

	sha256_init(&ctx);
	while (off < size) {
		uint32_t n = MIN(sizeof(buf), size - off);
		int err = flash_area_read(slot, off, buf, n);

		if (err) {
			return err;
		}
		sha256_update(&ctx, buf, n);
		off += n;
	}
	sha256_final(&ctx, digest);
	return 0;
}

int flash_img_vectors_ok(void)
{
	uint32_t vec[2];
	int err = flash_area_read(slot, 0, vec, sizeof(vec));
	uint32_t sp;
	uint32_t reset;
	uint32_t base;
	uint32_t end;

	if (err) {
		return 0;
	}

	sp = vec[0];
	reset = vec[1] & ~1u;
	base = (uint32_t)slot->fa_off;
	end = base + slot->fa_size - IMG_TRAILER_SIZE;

	if ((sp < 0x20000000u) || (sp > 0x20040000u)) {
		return 0;
	}
	if ((reset < base) || (reset >= end)) {
		return 0;
	}
	return 1;
}
