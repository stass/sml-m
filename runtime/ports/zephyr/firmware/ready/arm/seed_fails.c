/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A firmware that fails a second after its loop has begun, for what a board alone shows of
 * the watchdog.  The load mode does not fail, so each failure can be read and answered by
 * a load, behind which the firmware fails again.
 *
 *   SMLM_FAILS_BUSY       the engine's thread runs on, and every interrupt is served
 *   SMLM_FAILS_MASKED     it runs on, and no interrupt is
 *   SMLM_FAILS_HALTED     the processor faults in the engine's thread
 *   SMLM_FAILS_ASSERTS    it faults in an interrupt, by the instruction that a failed check
 *                         of the radio's controller runs
 *   SMLM_FAILS_UNWATCHED  as the first, in a firmware whose watchdog was never started
 */

#include <zephyr/kernel.h>

#include "smlm_zephyr.h"
#include "smlm_zephyr_ready.h"

#define	FAILS_AFTER	K_SECONDS(1)

smlm_zephyr_range_t	__real_smlm_zephyr_arena(void);
smlm_zephyr_range_t	__wrap_smlm_zephyr_arena(void);
void			__real_smlm_zephyr_watchdog_feed(void);
void			__wrap_smlm_zephyr_watchdog_feed(void);

static volatile bool fails;

static void
fail_soon(struct k_timer *timer)
{
	ARG_UNUSED(timer);
#ifdef SMLM_FAILS_ASSERTS
	__asm__ volatile (".inst.n 0xde00");
#endif
	fails = true;
}

static K_TIMER_DEFINE(failure, fail_soon, NULL);

/* The normal mode asks for the arena as it begins, and the load mode never does. */
smlm_zephyr_range_t
__wrap_smlm_zephyr_arena(void)
{
	k_timer_start(&failure, FAILS_AFTER, K_NO_WAIT);
	return (__real_smlm_zephyr_arena());
}

/* The loop comes here in each of its passes, and the load mode's does. */
void
__wrap_smlm_zephyr_watchdog_feed(void)
{
	if (!fails) {
		__real_smlm_zephyr_watchdog_feed();
		return;
	}
#if defined(SMLM_FAILS_MASKED)
	(void)irq_lock();
#elif defined(SMLM_FAILS_HALTED)
	__builtin_trap();
#elif !defined(SMLM_FAILS_BUSY) && !defined(SMLM_FAILS_ASSERTS) && \
    !defined(SMLM_FAILS_UNWATCHED)
#error "no way to fail is named"
#endif
	for (;;)
		k_busy_wait(1000);
}

#ifdef SMLM_FAILS_UNWATCHED
bool	__wrap_smlm_zephyr_watchdog_start(void);

bool
__wrap_smlm_zephyr_watchdog_start(void)
{
	return (true);
}
#endif
