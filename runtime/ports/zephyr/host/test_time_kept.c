/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What is kept from the engine's thread, from the kernel's own calls at each interrupt and
 * thread to the wake of the driver's thread and the time that it is answered.
 */

#include "fake_traced.h"

#include "smlm_zephyr.h"
#include "unit.h"

enum { TICKS_IN_MS = 1000 };

static const int engine = K_LOWEST_APPLICATION_THREAD_PRIO;
static const int driver = K_LOWEST_APPLICATION_THREAD_PRIO - 1;
static const int receiver = -8;

static k_tid_t current = &engine;
static uint32_t ticks;
static int32_t masked;
static uint32_t wakes;

unsigned int
irq_lock(void)
{
	return ((unsigned int)masked++);
}

void
irq_unlock(unsigned int key)
{
	masked = (int32_t)key;
}

uint32_t
k_cycle_get_32(void)
{
	return (ticks);
}

uint32_t
sys_clock_hw_cycles_per_sec(void)
{
	return (1000 * TICKS_IN_MS);
}

k_tid_t
k_current_get(void)
{
	return (current);
}

int
k_thread_priority_get(k_tid_t thread)
{
	return (*thread);
}

uint64_t
k_cyc_to_ms_ceil64(uint64_t count)
{
	return ((count + TICKS_IN_MS - 1) / TICKS_IN_MS);
}

void
smlm_zephyr_bluetooth_wake_now(void)
{
	wakes++;
}

static void
run(const int *thread)
{
	current = thread;
	sys_trace_thread_switched_in_user();
}

#ifdef CONFIG_XTENSA
static struct fake_core core;
static int interrupted;		/* what the scheduler's function is handed, and answers */
static bool is_late;		/* an interrupt comes behind the scheduler's answer */

struct fake_core *
arch_curr_cpu(void)
{
	return (&core);
}

/* One of a higher level, which comes while the core is in another or in a fault. */
static void
nest(uint32_t length)
{
	core.nested++;
	sys_trace_isr_enter_user();
	ticks += length;
	core.nested--;
}

void *
__real_z_get_next_switch_handle(void *handle)
{
	if (is_late)
		nest(1);
	is_late = false;
	return (handle);
}

static void
enter(void)
{
	core.nested++;
	sys_trace_isr_enter_user();
}

/* The end of the outermost interrupt, or of a fault in a thread. */
static void
leave(void)
{
	if (__wrap_z_get_next_switch_handle(&interrupted) != &interrupted)
		wakes = UINT32_MAX;
	core.nested--;
}
#else
static void
enter(void)
{
	sys_trace_isr_enter_user();
}

static void
leave(void)
{
	sys_trace_isr_exit_user();
}
#endif

static void
interrupt(uint32_t length)
{
	enter();
	ticks += length;
	leave();
}

static void
begin(void)
{
	smlm_zephyr_messages_end_counting();
	run(&engine);
	wakes = 0;
	smlm_zephyr_messages_begin_counting();
	smlm_zephyr_messages_begin_turn();
}

/* The driver's thread is woken once, and answered a time behind which nothing is owed. */
static void
check_told(smlm_unit_t *unit)
{
	uint32_t owes_ms;

	SMLM_CHECK_EQ(unit, wakes, 1);
	interrupt(1);
	SMLM_CHECK_EQ(unit, wakes, 1);
	owes_ms = smlm_zephyr_messages_owes_ms();
	SMLM_CHECK(unit, owes_ms > 0);
	ticks += owes_ms * TICKS_IN_MS;
	SMLM_CHECK_EQ(unit, smlm_zephyr_messages_owes_ms(), 0);
}

static void
test_interrupts(smlm_unit_t *unit)
{
	begin();
	for (uint32_t i = 0; i < 20; i++)
		interrupt(100);
	check_told(unit);
}

#ifdef CONFIG_XTENSA
/* One interrupt within another has a beginning of its own and no end, and a fault has neither. */
static void
test_nested(smlm_unit_t *unit)
{
	begin();
	enter();
	ticks += TICKS_IN_MS / 2;
	nest(2 * TICKS_IN_MS);
	leave();
	check_told(unit);
	ticks += 1000 * TICKS_IN_MS;
	core.nested++;
	leave();
	SMLM_CHECK(unit, wakes == 1 && smlm_zephyr_messages_owes_ms() == 0 && masked == 0);
}

/*
 * One that comes behind the end of the outermost, before the core is back in a thread, is
 * followed by no end: what the engine then does is not kept from it, whether the counting was
 * on or begins behind it.
 */
static void
test_late(smlm_unit_t *unit)
{
	begin();
	is_late = true;
	interrupt(1);
	ticks += 50 * TICKS_IN_MS;
	interrupt(1);
	SMLM_CHECK(unit, wakes == 0 && smlm_zephyr_messages_owes_ms() == 0);

	smlm_zephyr_messages_end_counting();
	is_late = true;
	interrupt(1);
	begin();
	for (uint32_t i = 0; i < 2000; i++) {
		ticks += 5 * TICKS_IN_MS;
		interrupt(20);
	}
	SMLM_CHECK(unit, wakes == 0 && smlm_zephyr_messages_owes_ms() == 0);
}
#endif

/* No thread is woken where the kernel changes threads, so the next interrupt does it. */
static void
test_threads(smlm_unit_t *unit)
{
	begin();
	run(&receiver);
	ticks += 2 * TICKS_IN_MS;
	run(&engine);
	SMLM_CHECK_EQ(unit, wakes, 0);
	interrupt(1);
	check_told(unit);
	/* And again behind the next start, without an interrupt between. */
	wakes = 0;
	run(&driver);
	ticks += 2 * TICKS_IN_MS;
	smlm_zephyr_messages_begin_turn();
	ticks += 2 * TICKS_IN_MS;
	run(&engine);
	interrupt(1);
	SMLM_CHECK_EQ(unit, wakes, 1);
}

/* The engine's own time and the idle thread's are kept from nobody. */
static void
test_engine(smlm_unit_t *unit)
{
	static const int idle = K_LOWEST_APPLICATION_THREAD_PRIO + 1;

	begin();
	ticks += 1000 * TICKS_IN_MS;
	run(&idle);
	ticks += 1000 * TICKS_IN_MS;
	interrupt(1);
	SMLM_CHECK(unit, wakes == 0 && smlm_zephyr_messages_owes_ms() == 0);
}

/* Behind the end nothing is counted, nor anybody woken. */
static void
test_ended(smlm_unit_t *unit)
{
	begin();
	smlm_zephyr_messages_end_counting();
	for (uint32_t i = 0; i < 20; i++)
		interrupt(TICKS_IN_MS);
	SMLM_CHECK(unit, wakes == 0 && masked == 0);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_interrupts),
#ifdef CONFIG_XTENSA
	SMLM_UNIT_CASE(test_nested),
	SMLM_UNIT_CASE(test_late),
#endif
	SMLM_UNIT_CASE(test_threads),
	SMLM_UNIT_CASE(test_engine),
	SMLM_UNIT_CASE(test_ended),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv));
}
