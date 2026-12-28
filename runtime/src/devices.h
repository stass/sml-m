/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The kinds of device and the board's table that a host hands an engine: what an
 * engine asks of the two before it keeps them, the kind that an image names by
 * its identification, and what an entry admits.
 */

#ifndef SMLM_DEVICES_H
#define SMLM_DEVICES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "smlmicro.h"

/*
 * Whether the tables of cfg are whole: no part is missing, each kind has an
 * identification of its own and at least one operation, each operation is
 * within the bounds of a call's words and of its price, and of the board's
 * table everything holds that smlmicro.h says of an entry, a unit and a pin.
 * Nothing checks any of it again.
 */
bool		smlm_device_tables_whole(const smlm_config_t *cfg);

/*
 * The kind among the count at kinds with the identification in the
 * SMLM_KIND_IDENTIFICATION bytes at identification, or NULL.
 */
const smlm_kind_t *smlm_kind_identified(const smlm_kind_t kinds[],
    uint32_t count, const uint8_t *identification);

/* The bytes of a printed name before its zero byte, or more than a name has. */
uint32_t	smlm_name_bytes(const char *name);

/*
 * The first of values, one for each parameter of the kind of the entry device,
 * that the entry does not admit, or SMLM_NONE.
 */
uint32_t	smlm_device_value_refused(const smlm_device_t *device,
    const int64_t values[]);

/* How many ranges the entry device admits of the parameter at the place i. */
static inline uint32_t
smlm_device_ranges(const smlm_device_t *device, uint32_t i)
{
	return (device->range_counts == NULL ? 1 : device->range_counts[i]);
}

/* Whether each place of the entry device has storage. */
static inline bool
smlm_device_stores(const smlm_device_t *device)
{
	return (device->storage.fixed != 0 || device->storage.each != 0);
}

/*
 * What storage takes of an arena for a place whose parameter counts count: a
 * multiple of SMLM_ARENA_ALIGN, or SIZE_MAX where no arena could have it.  A whole
 * table has no entry that admits such a count.
 */
size_t		smlm_storage_bytes(const smlm_storage_t *storage,
		    uint32_t count);

/* Whether the entry device admits the end policy of number end. */
bool		smlm_device_ends(const smlm_device_t *device, uint32_t end);

#endif /* !SMLM_DEVICES_H */
