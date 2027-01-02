/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The check of the values that a board keeps without power: store_check.h. */

#include <stdbool.h>

#include "smlm_kind_Store_bytes.h"
#include "smlm_kind_Store_number.h"
#include "smlm_kinds.h"
#include "smlm_store.h"
#include "store_check.h"

/* The entries admit keys of this length alone, and a key is the one string of each kind. */
static_assert(SMLM_KINDS_LEAST_Store_number_key == SMLM_STORE_KEY_BYTES &&
    SMLM_KINDS_GREATEST_Store_number_key == SMLM_STORE_KEY_BYTES &&
    SMLM_KINDS_LEAST_Store_bytes_key == SMLM_STORE_KEY_BYTES &&
    SMLM_KINDS_GREATEST_Store_bytes_key == SMLM_STORE_KEY_BYTES);

static smlm_unit_binding_t
binding_at(const smlm_unit_bindings_t *bindings, uint32_t index)
{
	smlm_unit_binding_t binding;

	bindings->at(bindings->of, index, &binding);
	return (binding);
}

static bool
has_key_of_earlier(const smlm_unit_bindings_t *bindings, uint32_t index)
{
	const smlm_unit_binding_t binding = binding_at(bindings, index);

	for (uint32_t i = 0; i < index; i++) {
		const smlm_unit_binding_t earlier = binding_at(bindings, i);

		if (__builtin_memcmp(earlier.strings, binding.strings,
		    SMLM_STORE_KEY_BYTES) == 0)
			return (true);
	}
	return (false);
}

/* What a value takes of a snapshot at its most. */
static uint32_t
room_of(const smlm_unit_binding_t *value)
{
	const bool is_bytes = value->entry->kind ==
	    &smlm_kinds_table[SMLM_KINDS_KIND_Store_bytes];

	return (SMLM_STORE_ENTRY_SIZE + (is_bytes ?
	    (uint32_t)value->parameters[SMLM_KINDS_PARAMETER_Store_bytes_bytes] :
	    SMLM_STORE_NUMBER_BYTES));
}

/* Whether the values up to the one at index have no room beside each other. */
static bool
is_past_the_room(const smlm_unit_bindings_t *bindings, uint32_t index)
{
	uint32_t room = 0;

	for (uint32_t i = 0; i <= index; i++) {
		const smlm_unit_binding_t value = binding_at(bindings, i);

		room += room_of(&value);
	}
	return (room > SMLM_STORE_ENTRIES_BYTES);
}

/* Whether the value at index, of the app that is judged, breaks the rule. */
static bool
breaks(const smlm_unit_bindings_t *bindings, uint32_t index,
    smlm_store_rule_t rule)
{
	switch (rule) {
	case SMLM_STORE_RULE_ONE_APP:
		return (binding_at(bindings, 0).app !=
		    binding_at(bindings, index).app);
	case SMLM_STORE_RULE_ROOM:
		return (is_past_the_room(bindings, index));
	case SMLM_STORE_RULE_KEY_TWICE:
		return (has_key_of_earlier(bindings, index));
	case SMLM_STORE_RULE_NONE:
	case SMLM_STORE_RULE_COUNT:
		break;
	}
	return (false);
}

uint32_t
smlm_store_check(const smlm_unit_bindings_t *bindings, uint32_t *index)
{
	/* The app that is judged has the last binding. */
	const uint32_t judged = binding_at(bindings, bindings->count - 1).app;

	for (uint32_t rule = SMLM_STORE_RULE_NONE + 1;
	    rule < SMLM_STORE_RULE_COUNT; rule++) {
#ifdef SMLM_STORE_CHECK_SEED_WITHOUT
		/* Seeded fault: the rule of this number is not asked. */
		if (rule == SMLM_STORE_CHECK_SEED_WITHOUT)
			continue;
#endif
		for (uint32_t i = 0; i < bindings->count; i++) {
			if (binding_at(bindings, i).app != judged ||
			    !breaks(bindings, i, (smlm_store_rule_t)rule))
				continue;
			*index = i;
			return (rule);
		}
	}
	return (SMLM_STORE_RULE_NONE);
}
