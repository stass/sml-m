/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The hand on the button of the watch's firmware on a Dongle where nobody is near: on_dongle.h.
 *
 * It holds the button by the pad's own resistor, pulled down for up, so the pad reads
 * low and whoever watches it is told; and a pad without its pull-up is not fed by, as a
 * held one is not.  Each start but a load start is so ended by a hold that opens the next
 * load start, the one behind a load after its program has run for half a minute.  A hold
 * that opened nothing comes again.
 *
 * Seeds: SMLM_ON_DONGLE_SEED_hangs hangs every start before the firmware's loop, so that the
 * watchdog alone ends it.  SMLM_ON_DONGLE_SEED_late keeps every handler out for some
 * milliseconds again and again beside a loaded program, for which the radio's controller
 * has to be late.  SMLM_ON_DONGLE_SEED_forgets loses the first stage's record once and
 * restarts, and SMLM_ON_DONGLE_SEED_stays holds no button, so that the one start lasts as
 * long as any may: both have to end in the Dongle's own loader.
 */

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include <mdk/nrf.h>

#include "banglejs2.h"
#include "on_dongle.h"

enum {
	PASS_MS = 500,
	/* When the button is first held, in a start of the firmware's own program and in one
	 * of a loaded one, and how long and how often. */
	OWN_PASS = 8000 / PASS_MS,
	LOADED_PASS = 30000 / PASS_MS,
	HOLD_PASSES = 3500 / PASS_MS,
	AGAIN_PASSES = 20000 / PASS_MS,
	/* Behind these the program of a load counts as one that ran. */
	RAN_PASSES = 5000 / PASS_MS,
	SAY_PASSES = 2000 / PASS_MS,
	MOST_PASSES = SMLM_ON_DONGLE_MOST_MS / PASS_MS,
	/* The console's rows in a load start: what it says and what it takes. */
	LOAD_ROWS = 2,
#ifdef SMLM_ON_DONGLE_SEED_forgets
	/* Behind the measures: that the record was lost, which it is once alone, so that
	 * a first stage that takes no notice of it goes back by its count. */
	FORGOT_AT = 0x300,
	FORGOT = 0x0F0E60,
#endif
};

static void	pass(struct k_timer *timer);
static void	say(struct k_work *work);
#ifdef SMLM_ON_DONGLE_SEED_late
static void	keep_handlers_out(void);
#endif

static K_TIMER_DEFINE(passes, pass, NULL);
static K_WORK_DEFINE(saying, say);

static void
pull(uint32_t direction)
{
	volatile uint32_t *const pad = &NRF_P0->PIN_CNF[SMLM_BANGLEJS2_BUTTON];
	const unsigned int key = irq_lock();

	*pad = (*pad & ~GPIO_PIN_CNF_PULL_Msk) |
	    direction << GPIO_PIN_CNF_PULL_Pos;
	irq_unlock(key);
}

static void
pass(struct k_timer *timer)
{
	static uint32_t count;
	const uint32_t rows = smlm_radio_console_rows();
	const uint32_t first = rows == 0 ? OWN_PASS : LOADED_PASS;

	ARG_UNUSED(timer);
	count++;
	/* Ahead of all that the code under test decides. */
	if (count > MOST_PASSES)
		smlm_rehearsal_open_loader();
	if (rows == LOAD_ROWS)
		return;
	if (rows != 0 && count == RAN_PASSES)
		SMLM_REHEARSAL->starts = 0;
	if (rows != 0 && count % SAY_PASSES == 0)
		(void)k_work_submit(&saying);
#ifdef SMLM_ON_DONGLE_SEED_late
	if (rows != 0 && count >= LOADED_PASS / 2)
		keep_handlers_out();
#endif
#ifdef SMLM_ON_DONGLE_SEED_stays
	return;
#endif
	pull(count >= first && (count - first) % AGAIN_PASSES < HOLD_PASSES ?
	    GPIO_PIN_CNF_PULL_Pulldown : GPIO_PIN_CNF_PULL_Pullup);
}

#ifdef SMLM_ON_DONGLE_SEED_late
static void
keep_handlers_out(void)
{
	const unsigned int key = irq_lock();

	k_busy_wait(5000);
	irq_unlock(key);
}
#endif

static void
say(struct k_work *work)
{
	ARG_UNUSED(work);
	smlm_on_dongle_say();
}

static int
begin_passes(void)
{
#ifdef SMLM_ON_DONGLE_SEED_hangs
	for (;;)
		;
#endif
#ifdef SMLM_ON_DONGLE_SEED_forgets
	volatile uint32_t *const forgot =
	    (volatile uint32_t *)((uintptr_t)SMLM_REHEARSAL + FORGOT_AT);

	if (*forgot != FORGOT) {
		*forgot = FORGOT;
		SMLM_REHEARSAL->mark = 0;
		NVIC_SystemReset();
	}
#endif
	k_timer_start(&passes, K_MSEC(PASS_MS), K_MSEC(PASS_MS));
	return (0);
}

SYS_INIT(begin_passes, APPLICATION, 0);
