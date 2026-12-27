/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The scripted mode (scripted.h) on this port: its half of the mode's
 * interface, and the firmware that replays the schedule linked into it.
 */

#include <stddef.h>
#include <stdint.h>

#include "scripted.h"
#include "virt.h"

static const uint8_t schedule[] = {
#embed SMLM_VIRT_SCHEDULE
};

/* Every record has a line: the console's lines have no bound. */
bool
smlm_scripted_record(const uint8_t *record, size_t count)
{
	static const char hex[] = "0123456789abcdef";

	smlm_virt_puts("trace ");
	for (size_t i = 0; i < count; i++) {
		smlm_virt_write(&hex[record[i] >> 4], 1);
		smlm_virt_write(&hex[record[i] & 0xf], 1);
	}
	smlm_virt_puts("\n");
	return (true);
}

void
smlm_scripted_say(const char *line)
{
	smlm_virt_puts(line);
	smlm_virt_puts("\n");
}

smlm_arena_t
smlm_scripted_arena(smlm_memory_class memory_class)
{
	const smlm_virt_arena_t place = smlm_virt_arenas();

	switch (memory_class) {
	case SMLM_MEMORY_FAST:
		return ((smlm_arena_t){ .base = place.fast,
		    .bytes = place.fast_bytes, .memory_class = memory_class });
	case SMLM_MEMORY_NORMAL:
		return ((smlm_arena_t){ .base = place.normal,
		    .bytes = place.normal_bytes, .memory_class = memory_class });
	default:
		return ((smlm_arena_t){ .memory_class = memory_class });
	}
}

smlm_err
smlm_scripted_init(smlm_engine_t **out, const smlm_arena_t arenas[],
    size_t count, const smlm_config_t *config, const smlm_port_t *port)
{
	return (smlm_virt_init_scripted(out, arenas, count, config, port));
}

void
smlm_scripted_quiesce(void)
{
	smlm_virt_quiesce();
}

int
smlm_virt_main(void)
{
	return (smlm_scripted(schedule, sizeof(schedule)));
}
