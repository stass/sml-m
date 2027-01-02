/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What is kept from the engine's thread (time_kept.h), by the calls that Zephyr makes at
 * each beginning and end of an interrupt and at each change of the thread.  Interrupts are
 * held off for the length of each of these calls, so no two meet.
 */

#include <zephyr/kernel.h>

#include "smlm_zephyr.h"
#include "time_kept.h"

BUILD_ASSERT(IS_ENABLED(CONFIG_TRACING_USER) && IS_ENABLED(CONFIG_TRACING_ISR) &&
    IS_ENABLED(CONFIG_TRACING_THREAD), "nothing would say what is kept from the engine");

static smlm_time_kept_t kept;
static bool is_counted;		/* once the clock runs, and not at Zephyr's own start */
static bool is_told;		/* the driver's thread, of the debt that is */

void
smlm_zephyr_messages_begin_counting(void)
{
	const unsigned int key = irq_lock();

	smlm_time_kept_begin(&kept, sys_clock_hw_cycles_per_sec(), k_cycle_get_32());
	is_counted = true;
	irq_unlock(key);
}

void
smlm_zephyr_messages_end_counting(void)
{
	const unsigned int key = irq_lock();

	is_counted = false;
	irq_unlock(key);
}

void
smlm_zephyr_messages_begin_turn(void)
{
	const unsigned int key = irq_lock();

	smlm_time_kept_listens(&kept, k_cycle_get_32());
	is_told = false;
	irq_unlock(key);
}

static void
interrupt_begins(void)
{
	if (is_counted)
		smlm_time_kept_interrupt_begins(&kept, k_cycle_get_32());
}

/*
 * Zephyr's scheduler may be at work where a thread's time is counted, so that the driver's
 * thread is not woken there.  A debt that a thread made is told of here as well: the radio
 * has an interrupt for whatever it hears.
 */
static void
interrupt_ends(void)
{
	const unsigned int key = irq_lock();
	bool is_due;

#ifdef SMLM_ZEPHYR_SEED_DEBT_UNTOLD
	/* Seeded fault: only a debt that the interrupt itself made is told of. */
	is_told = kept.is_spent;
#endif
	if (is_counted)
		smlm_time_kept_interrupt_ends(&kept, k_cycle_get_32());
	is_due = is_counted && kept.is_spent && !is_told;
	is_told = kept.is_spent;
	irq_unlock(key);
	if (is_due)
		smlm_zephyr_bluetooth_wake_now();
}

#ifndef CONFIG_XTENSA
void
sys_trace_isr_enter_user(void)
{
	const unsigned int key = irq_lock();

	interrupt_begins();
	irq_unlock(key);
}

void
sys_trace_isr_exit_user(void)
{
	interrupt_ends();
}
#else
/*
 * On this core Zephyr tells of each beginning and of no end.  Behind the outermost
 * interrupt, and there alone, it asks its scheduler what runs next, and the link puts the
 * function here before the scheduler's.  So all from the outermost beginning to there is one
 * interrupt.  One within it says nothing here, also where it comes behind that question and
 * before the core is back in a thread: nothing would say its end.  Its time is then counted
 * for what runs next.  A call behind a fault in a thread finds none that has begun.
 */
static bool has_begun;

void
sys_trace_isr_enter_user(void)
{
	const unsigned int key = irq_lock();

	if (arch_curr_cpu()->nested == 1) {
		interrupt_begins();
		has_begun = true;
	}
	irq_unlock(key);
}

void *__real_z_get_next_switch_handle(void *interrupted);
void *__wrap_z_get_next_switch_handle(void *interrupted);

void *
__wrap_z_get_next_switch_handle(void *interrupted)
{
	if (has_begun) {
		has_begun = false;
		interrupt_ends();
	}
	return (__real_z_get_next_switch_handle(interrupted));
}
#endif

/* Zephyr calls it as the thread is the current one, with its scheduler at work. */
void
sys_trace_thread_switched_in_user(void)
{
	const unsigned int key = irq_lock();

	if (is_counted)
		smlm_time_kept_thread_runs(&kept, k_cycle_get_32(),
		    k_thread_priority_get(k_current_get()) < K_LOWEST_APPLICATION_THREAD_PRIO);
	irq_unlock(key);
}

uint32_t
smlm_zephyr_messages_owes_ms(void)
{
	const unsigned int key = irq_lock();
	const uint32_t ticks = smlm_time_kept_wait(&kept, k_cycle_get_32());

	irq_unlock(key);
	return ((uint32_t)k_cyc_to_ms_ceil64(ticks));
}
