/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The first code of a start of the nRF54L15 under Zephyr.
 *
 * A soft reset that falls in with a power domain going idle, and a lockup of the
 * core, can leave a peripheral at work (erratum 63), which then writes the memory of
 * the start behind it.  The erratum's workaround is a reset made in constant latency.
 * So behind each of those, whoever made it, the start makes one such reset more, and
 * leaves a mark for the next start to go on by.  Nothing else writes the mark.
 *
 * The record of reasons adds up until a program clears it, and another firmware need not.
 * This one clears it in every start, so what fails behind that stands there alone when this
 * code first sees it.  A failure with a reason beside it is taken for one of a firmware that
 * was here before, and out of the record.
 *
 * It runs before static storage has its values, and before SystemInit, which drops
 * the other reasons where the reset pin is among them.  So it keeps nothing in
 * storage and calls nothing that does.
 *
 * Seeds: SMLM_NRF54L15_SEED_SYSTEM_INIT_FIRST calls SystemInit before the reasons are
 * read, _MARK_FORGOTTEN leaves no mark, _MARK_KEPT never clears one, _NOT_READ_BACK
 * takes the mark for written, _NOT_AWAITED resets while the chip is not in constant
 * latency yet, and _FAILURE_ADDS_UP leaves every failure in the record.
 */

#include <stdbool.h>
#include <stdint.h>

#include <hal/nrf_power.h>
#include <hal/nrf_reset.h>
#include <nrfx.h>
#include <zephyr/platform/hooks.h>

#include "nrf54l15_start.h"

enum {
	/*
	 * The mark, a byte in each retained register: not a value that they have
	 * from the chip, and no pair that another firmware is known to leave.
	 */
	MARK_0 = 0xa6,
	MARK_1 = 0x39,
	/* Reads of the status before the reset is made all the same. */
	LATENCY_READS = 10000,
};

/* A reason counts whatever stands beside it. */
static bool
wants_reset(uint32_t reasons, bool marked)
{
	const uint32_t partial = NRF_RESET_RESETREAS_SREQ_MASK |
	    NRF_RESET_RESETREAS_CTRLAPSOFT_MASK | NRF_RESET_RESETREAS_LOCKUP_MASK;

	return (!marked && (reasons & partial) != 0);
}

static bool
mark_stands(void)
{
	return (nrf_power_gpregret_get(NRF_POWER, 0) == MARK_0 &&
	    nrf_power_gpregret_get(NRF_POWER, 1) == MARK_1);
}

static bool
take_mark(void)
{
	const bool marked = mark_stands();

#ifndef SMLM_NRF54L15_SEED_MARK_KEPT
	if (marked) {
		nrf_power_gpregret_set(NRF_POWER, 0, 0);
		nrf_power_gpregret_set(NRF_POWER, 1, 0);
	}
#endif
	return (marked);
}

static void
enter_constant_latency(void)
{
	nrf_power_task_trigger(NRF_POWER, NRF_POWER_TASK_CONSTLAT);
#ifndef SMLM_NRF54L15_SEED_NOT_AWAITED
	for (uint32_t n = 0; n < LATENCY_READS; n++)
		if ((NRF_POWER->CONSTLATSTAT & POWER_CONSTLATSTAT_STATUS_Msk) != 0)
			return;
#endif
}

/*
 * Returns only where the registers do not take the mark: without it the next start
 * would reset again, and so without end.  Such a reset keeps them, and every reset that
 * clears them clears the reasons too.  The chip is in constant latency before the
 * mark stands, so that a debugger's reset behind the mark is complete too.
 */
static void
reset_once_more(void)
{
	enter_constant_latency();
#ifndef SMLM_NRF54L15_SEED_MARK_FORGOTTEN
	nrf_power_gpregret_set(NRF_POWER, 0, MARK_0);
	nrf_power_gpregret_set(NRF_POWER, 1, MARK_1);
#endif
#ifndef SMLM_NRF54L15_SEED_NOT_READ_BACK
	if (mark_stands())
#endif
		NVIC_SystemReset();
	nrf_power_task_trigger(NRF_POWER, NRF_POWER_TASK_LOWPWR);
}

/* Before a reset of this start's own, which would stand beside a failure of ours too. */
static void
drop_earlier_failure(uint32_t reasons)
{
#ifdef SMLM_NRF54L15_SEED_FAILURE_ADDS_UP
	const uint32_t failure = 0;
#else
	const uint32_t failure = NRF54L15_FAILURE;
#endif

	if ((reasons & failure) != 0 && (reasons & ~failure) != 0)
		nrf_reset_resetreas_clear(NRF_RESET, failure);
}

/* Zephyr calls SystemInit under this name where nobody defines it. */
void
soc_reset_hook(void)
{
	uint32_t reasons;
	bool marked;

#ifdef SMLM_NRF54L15_SEED_SYSTEM_INIT_FIRST
	SystemInit();
#endif
	reasons = nrf_reset_resetreas_get(NRF_RESET);
	marked = take_mark();
	if (!marked)
		drop_earlier_failure(reasons);
	if (wants_reset(reasons, marked))
		reset_once_more();
#ifndef SMLM_NRF54L15_SEED_SYSTEM_INIT_FIRST
	SystemInit();
#endif
}
