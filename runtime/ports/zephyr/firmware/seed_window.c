/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Seed: a doorbell that is a flag, and an idle that tests it and then sleeps,
 * in two steps with interrupts open between them.  A ring wakes the sleeping
 * thread, so only one that falls between the two is lost.
 *
 * A sweep has to find a window of a few microseconds.  Under the emulator whose
 * clock is its host's, the host decides where a post falls, and a sweep may miss
 * so short a window.  There, if a post was asked for before the last run, the
 * idle keeps the window open until it has come; only the sweeps ask so early.
 * So there the seed shows that a lost ring is noticed, and not that the sweep
 * finds a short window.
 */

#include <zephyr/kernel.h>

#include "test_source.h"

extern const k_tid_t smlmicro;

static atomic_t rung;

/* A post was asked for since the last clear. */
static bool asked;
/* One was asked for between the last two clears, so before the last run. */
static bool asked_before_run;

void	__real_smlm_zephyr_source_at(uint64_t at, bool by_thread,
	    void (*fired)(void));
void	__wrap_smlm_zephyr_source_at(uint64_t at, bool by_thread,
	    void (*fired)(void));
void	__wrap_smlm_zephyr_doorbell_ring(void);
void	__wrap_smlm_zephyr_doorbell_clear(void);
void	__wrap_smlm_zephyr_idle_until(uint64_t wake);

void
__wrap_smlm_zephyr_source_at(uint64_t at, bool by_thread, void (*fired)(void))
{
	asked = true;
	__real_smlm_zephyr_source_at(at, by_thread, fired);
}

void
__wrap_smlm_zephyr_doorbell_ring(void)
{
	atomic_set(&rung, 1);
	k_wakeup(smlmicro);
}

void
__wrap_smlm_zephyr_doorbell_clear(void)
{
	asked_before_run = asked;
	asked = false;
	atomic_clear(&rung);
}

void
__wrap_smlm_zephyr_idle_until(uint64_t wake)
{
	if (atomic_clear(&rung) != 0)
		return;
	if (IS_ENABLED(CONFIG_ESPRESSIF_QEMU))
		while (asked_before_run && atomic_get(&rung) == 0)
			;
	else
		/* Long enough for a sweep's steps to fall into. */
		k_busy_wait(5);
	k_sleep(wake < (uint64_t)INT64_MAX / 2 ?
	    K_TIMEOUT_ABS_TICKS((int64_t)wake) : K_FOREVER);
}
