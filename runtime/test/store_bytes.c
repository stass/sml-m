/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "store_bytes.h"

#include <stdlib.h>
#include <string.h>

#include "kept_bytes.h"

enum {
	SLOT = 256,
	FORMAT = 4, USED = 6, TURN = 8, ENTRIES = 12,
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

void
store_bytes_begin(smlm_store_slot_t *slot, uint32_t turn)
{
	memset(slot->bytes, 0xff, SLOT);
	put_number(slot->bytes + FORMAT, 1, 2);
	put_number(slot->bytes + USED, 0, 2);
	put_number(slot->bytes + TURN, turn, 4);
	kept_bytes_seal(slot);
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
	kept_bytes_seal(slot);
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
	    !kept_bytes_is_whole(slot))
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
