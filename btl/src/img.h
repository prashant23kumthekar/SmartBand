/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Trailer written at the end of the application slot after a successful
 * VALIDATE. The bootloader hashes the payload and jumps to the slot base.
 */

#ifndef BTL_IMG_H_
#define BTL_IMG_H_

#include <stdint.h>

#include <zephyr/sys/util.h>

#define IMG_MAGIC		0x53424e44u /* 'SBND' */
#define IMG_VALID		0xa5u
#define IMG_TRAILER_SIZE	256u
#define IMG_HW_ID		"NRF52840-PM-A"
#define IMG_HW_ID_LEN		16u
#define BTL_VERSION		0x00020100u /* 2.1.0 */

struct img_trailer {
	uint32_t magic;
	uint32_t size;
	uint32_t version;
	uint8_t sha256[32];
	uint8_t valid;
	uint8_t reserved[211];
};

BUILD_ASSERT(sizeof(struct img_trailer) == IMG_TRAILER_SIZE);

#endif
