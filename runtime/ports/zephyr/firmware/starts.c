/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Counts the chip's starts (test_starts.h), those included that end in a reset before
 * the firmware's own code.  The counts lie where neither a start nor a reset by
 * software writes, and mean nothing behind a loss of power or a load.
 *
 * Seed: SMLM_STARTS_ONCE has the maker's start alone, as Zephyr has it.
 */

#include <hal/nrf_power.h>
#include <nrfx.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include "test_starts.h"

/* As many reads as the start itself makes. */
#define	READS	10000u

static uint32_t starts __noinit;
static uint32_t latency_reads __noinit;
static smlm_zephyr_starts_t seen __noinit;

void	__real_soc_reset_hook(void);
void	__wrap_soc_reset_hook(void);

/* Enters constant latency and leaves it, as the start behind this finds the chip. */
static uint32_t
reads_to_latency(void)
{
	uint32_t reads = 0;

	nrf_power_task_trigger(NRF_POWER, NRF_POWER_TASK_CONSTLAT);
	while (reads < READS &&
	    (NRF_POWER->CONSTLATSTAT & POWER_CONSTLATSTAT_STATUS_Msk) == 0)
		reads++;
	nrf_power_task_trigger(NRF_POWER, NRF_POWER_TASK_LOWPWR);
	return (reads < READS ? reads : SMLM_ZEPHYR_LATENCY_NEVER);
}

/* In the place of the first code of a start, and before it. */
void
__wrap_soc_reset_hook(void)
{
	const uint32_t reads = reads_to_latency();

	latency_reads = starts == 0 ? reads : MAX(latency_reads, reads);
	starts++;
#ifdef SMLM_STARTS_ONCE
	SystemInit();
#else
	__real_soc_reset_hook();
#endif
}

static int
begin_life(void)
{
	seen = (smlm_zephyr_starts_t){ .now = starts, .before = seen.now,
	    .latency_reads = latency_reads };
	starts = 0;
	return (0);
}

SYS_INIT(begin_life, EARLY, 0);

smlm_zephyr_starts_t
smlm_zephyr_starts(void)
{
	return (seen);
}
