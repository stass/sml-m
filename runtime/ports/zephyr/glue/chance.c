/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The start of what programs draw by chance, from the entropy device that the board's
 * devicetree chooses.
 *
 * The device is asked by the call that gives the bytes that are there and never waits,
 * again and again until there are enough or the time is over.  The other call may wait
 * for an interrupt that never comes.  The ESP32's driver has that one alone, and waits
 * for the processor's count of cycles, which ends.  The nRF54L15's driver waits in
 * either call, so there the generator is asked itself.
 */

#include <zephyr/kernel.h>

#include "smlm_zephyr.h"

#ifdef CONFIG_SMLMICRO_CHANCE

/* By when the source has given its bytes, or is taken for one that gives none. */
#define	LIMIT_MS	10

#ifdef CONFIG_SOC_SERIES_NRF54L

static bool
source_start(void)
{
	smlm_zephyr_generator_start();
	return (true);
}

/* The bytes that are there, at most as many as asked for, or an error below 0. */
static int
source_bytes(uint8_t *to, uint16_t room)
{
	return (smlm_zephyr_generator_read(to, room));
}

static void
source_stop(void)
{
	smlm_zephyr_generator_stop();
}

#else

#include <zephyr/devicetree.h>
#include <zephyr/drivers/entropy.h>

static const struct device *const source =
    DEVICE_DT_GET(DT_CHOSEN(zephyr_entropy));

static bool
source_start(void)
{
	return (device_is_ready(source));
}

static int
source_bytes(uint8_t *to, uint16_t room)
{
#ifdef CONFIG_ENTROPY_ESP32_RNG
	const int err = entropy_get_entropy(source, to, room);

	return (err == 0 ? room : err);
#else
	return (entropy_get_entropy_isr(source, to, room, 0));
#endif
}

static void
source_stop(void)
{
}

#endif

uint32_t
smlm_zephyr_chance(void)
{
	const int64_t from = k_uptime_ticks();
	const int64_t limit = k_ms_to_ticks_ceil64(LIMIT_MS);
	uint8_t bytes[4];
	uint16_t have = 0;
	int got;
	bool late;

	if (!source_start())
		return (SMLM_ZEPHYR_CHANCE_STATED);
	do {
		late = k_uptime_ticks() - from >= limit;
#ifdef SMLM_ZEPHYR_SEED_CHANCE_UNBOUNDED
		/* Seeded fault: a source that never answers holds the start. */
		late = false;
#endif
		got = source_bytes(bytes + have,
		    (uint16_t)(sizeof(bytes) - have));
		if (got > 0)
			have += (uint16_t)got;
	} while (got >= 0 && have < sizeof(bytes) && !late);
	source_stop();
#ifdef SMLM_ZEPHYR_SEED_CHANCE_UNHEARD
	/* Seeded fault: chance begins alike at each start. */
	return (SMLM_ZEPHYR_CHANCE_STATED);
#endif
	if (have < sizeof(bytes))
		return (SMLM_ZEPHYR_CHANCE_STATED);
	return ((uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 |
	    (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24);
}

#else

uint32_t
smlm_zephyr_chance(void)
{
	return (SMLM_ZEPHYR_CHANCE_STATED);
}

#endif
