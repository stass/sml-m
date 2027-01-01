/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "store_bytes.h"

#include <stdlib.h>
#include <string.h>

enum {
	SLOT = 256,
	CHECK = 0, FORMAT = 4, USED = 6, TURN = 8, ENTRIES = 12,
	KEY = 0, KIND = 8, LENGTH = 9, VALUE = 10,
};

static uint64_t
number(const uint8_t *bytes, uint32_t size)
{
	uint64_t value = 0;

	while (size-- > 0)
		value = value << 8 | bytes[size];
	return (value);
}

static void
put_number(uint8_t *bytes, uint64_t value, uint32_t size)
{
	for (uint32_t i = 0; i < size; i++, value >>= 8)
		bytes[i] = (uint8_t)value;
}

/* The CRC-32 of IEEE 802.3 of the bytes behind the check, four bits at a time. */
static uint32_t
check_of(const smlm_store_slot_t *slot)
{
	static const uint32_t steps[16] = {
		0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac,
		0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
		0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c,
		0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c,
	};
	uint32_t crc = UINT32_MAX;

	for (uint32_t i = FORMAT; i < SLOT; i++) {
		crc ^= slot->bytes[i];
		crc = crc >> 4 ^ steps[crc & 15];
		crc = crc >> 4 ^ steps[crc & 15];
	}
	return (~crc);
}

void
store_bytes_seal(smlm_store_slot_t *slot)
{
	put_number(slot->bytes + CHECK, check_of(slot), 4);
}

void
store_bytes_begin(smlm_store_slot_t *slot, uint32_t turn)
{
	memset(slot->bytes, 0xff, SLOT);
	put_number(slot->bytes + FORMAT, 1, 2);
	put_number(slot->bytes + USED, 0, 2);
	put_number(slot->bytes + TURN, turn, 4);
	store_bytes_seal(slot);
}

void
store_bytes_add(smlm_store_slot_t *slot, const store_entry_t *entry)
{
	const uint32_t used = (uint32_t)number(slot->bytes + USED, 2);
	uint8_t *to = slot->bytes + ENTRIES + used;

	if (ENTRIES + used + VALUE + entry->length > SLOT)
		abort();
	put_number(to + KEY, entry->key, 8);
	put_number(to + KIND, entry->kind, 1);
	put_number(to + LENGTH, entry->length, 1);
	memcpy(to + VALUE, entry->value, entry->length);
	put_number(slot->bytes + USED, used + VALUE + entry->length, 2);
	store_bytes_seal(slot);
}

bool
store_bytes_read(const smlm_store_slot_t *slot, store_content_t *content)
{
	const uint8_t *at = slot->bytes + ENTRIES;
	const uint8_t *end = at + number(slot->bytes + USED, 2);

	content->count = 0;
	content->turn = (uint32_t)number(slot->bytes + TURN, 4);
	if (number(slot->bytes + FORMAT, 2) != 1 ||
	    end > slot->bytes + SLOT ||
	    number(slot->bytes + CHECK, 4) != check_of(slot))
		return (false);
	while (at != end) {
		if (end - at < VALUE || end - at < VALUE + at[LENGTH]) {
			content->count = 0;
			return (false);
		}
		content->entries[content->count++] = (store_entry_t){
			.key = number(at + KEY, 8),
			.value = at + VALUE,
			.kind = at[KIND],
			.length = at[LENGTH],
		};
		at += VALUE + at[LENGTH];
	}
	return (true);
}
