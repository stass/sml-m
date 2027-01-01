/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "rows_bytes.h"

#include <stdlib.h>
#include <string.h>

enum {
	PAGE = 256,
	CHECK = 0, LAYOUT = 4, COLUMNS = 5,
	NUMBER = 6, NAMES = 8,
	COUNT = 6, BEFORE = 8, TIME = 12, ROWS = 20,
};

static void
put_number(uint8_t *bytes, uint64_t value, uint32_t size)
{
	for (uint32_t i = 0; i < size; i++, value >>= 8)
		bytes[i] = (uint8_t)value;
}

/* The CRC-32 of IEEE 802.3 of the bytes behind the check, four bits at a time. */
static uint32_t
check_of(const smlm_rows_page_t *page)
{
	static const uint32_t steps[16] = {
		0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac,
		0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
		0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c,
		0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c,
	};
	uint32_t crc = UINT32_MAX;

	for (uint32_t i = LAYOUT; i < PAGE; i++) {
		crc ^= page->bytes[i];
		crc = crc >> 4 ^ steps[crc & 15];
		crc = crc >> 4 ^ steps[crc & 15];
	}
	return (~crc);
}

void
rows_bytes_seal(smlm_rows_page_t *page)
{
	put_number(page->bytes + CHECK, check_of(page), 4);
}

void
rows_bytes_head(smlm_rows_page_t *page, uint32_t number,
    const char *const *names, uint32_t count)
{
	uint8_t *at = page->bytes + NAMES;

	memset(page->bytes, 0xff, PAGE);
	page->bytes[LAYOUT] = 1;
	page->bytes[COLUMNS] = (uint8_t)(count - 2);
	put_number(page->bytes + NUMBER, number, 2);
	for (uint32_t i = 0; i < count; i++) {
		const size_t length = strlen(names[i]);

		if (length + 1 > (size_t)(page->bytes + PAGE - at))
			abort();
		*at++ = (uint8_t)length;
		memcpy(at, names[i], length);
		at += length;
	}
	rows_bytes_seal(page);
}

void
rows_bytes_begin(smlm_rows_page_t *page, uint32_t columns, uint32_t before,
    uint64_t time)
{
	memset(page->bytes, 0xff, PAGE);
	page->bytes[LAYOUT] = 2;
	page->bytes[COLUMNS] = (uint8_t)columns;
	put_number(page->bytes + COUNT, 0, 2);
	put_number(page->bytes + BEFORE, before, 4);
	put_number(page->bytes + TIME, time, 8);
	rows_bytes_seal(page);
}

void
rows_bytes_add(smlm_rows_page_t *page, uint32_t later, const int32_t *numbers)
{
	const uint32_t columns = page->bytes[COLUMNS];
	const uint32_t count = page->bytes[COUNT];
	const uint32_t at = ROWS + count * 4 * (1 + columns);

	if (at + 4 * (1 + columns) > PAGE)
		abort();
	put_number(page->bytes + at, later, 4);
	for (uint32_t i = 0; i < columns; i++)
		put_number(page->bytes + at + 4 * (1 + i), (uint32_t)numbers[i], 4);
	page->bytes[COUNT] = (uint8_t)(count + 1);
	rows_bytes_seal(page);
}
