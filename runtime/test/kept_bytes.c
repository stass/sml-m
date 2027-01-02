/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "kept_bytes.h"

enum { PAGE = 256, CHECK = 4 };

/* The CRC-32 of IEEE 802.3 of the bytes behind the check, four bits at a time. */
static uint32_t
check_of(const smlm_kept_page_t *page)
{
	static const uint32_t steps[16] = {
		0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac,
		0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
		0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c,
		0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c,
	};
	uint32_t crc = UINT32_MAX;

	for (uint32_t i = CHECK; i < PAGE; i++) {
		crc ^= page->bytes[i];
		crc = crc >> 4 ^ steps[crc & 15];
		crc = crc >> 4 ^ steps[crc & 15];
	}
	return (~crc);
}

void
kept_bytes_seal(smlm_kept_page_t *page)
{
	const uint32_t check = check_of(page);

	for (uint32_t i = 0; i < CHECK; i++)
		page->bytes[i] = (uint8_t)(check >> 8 * i);
}

bool
kept_bytes_is_whole(const smlm_kept_page_t *page)
{
	uint32_t check = 0;

	for (uint32_t i = 0; i < CHECK; i++)
		check |= (uint32_t)page->bytes[i] << 8 * i;
	return (check == check_of(page));
}
