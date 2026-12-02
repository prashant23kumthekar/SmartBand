#ifndef BTL_FLASH_IMG_H_
#define BTL_FLASH_IMG_H_

#include "img.h"

#include <stddef.h>
#include <stdint.h>

int flash_img_init(void);
uint32_t flash_img_slot_size(void);
uintptr_t flash_img_slot_addr(void);
int flash_img_erase_slot(void);
int flash_img_write(uint32_t off, const void *data, size_t len);
int flash_img_read(uint32_t off, void *data, size_t len);
int flash_img_write_trailer(const struct img_trailer *t);
int flash_img_read_trailer(struct img_trailer *t);
int flash_img_hash(uint32_t size, uint8_t digest[32]);
int flash_img_vectors_ok(void);

#endif
