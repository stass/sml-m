/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The bindings of a board's radio, as test data: bluetooth_bindings.h. */

#include "bluetooth_bindings.h"

#include <string.h>

uint32_t
smlm_stated_lay(const smlm_stated_binding_t *stated,
    int64_t values[static SMLM_STATED_VALUES],
    uint8_t strings[static SMLM_STATED_BYTES])
{
	const smlm_kind_t *kind = &smlm_kinds_table[stated->kind];
	uint32_t bytes = 0;

	for (uint32_t i = 0; i < kind->parameter_count; i++) {
		const smlm_stated_value_t *value = &stated->values[i];

		values[i] = value->number;
		if (kind->parameters[i].sort != SMLM_SORT_STRING ||
		    value->number == 0)
			continue;
		memcpy(&strings[bytes], value->bytes, (size_t)value->number);
		bytes += (uint32_t)value->number;
	}
	return (bytes);
}
