/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The case of the watchdog that the firmware did not start: a hang at each stage of
 * Zephyr's start, and in the loop a hang, a halt, a hang with interrupts masked, an
 * engine's thread that never runs again, and a fault.  Each ends in the watchdog's
 * reset, five seconds after the last feed or, in the start, after the first stage's.
 *
 * The seed is a feed placed before the loop: a timer's, from the start of the kernel's
 * services on.  A hang behind it that leaves interrupts on then never ends.
 */

#include <zephyr/init.h>
#include <zephyr/kernel.h>

#include <mdk/nrf.h>

#include "banglejs2.h"
#include "cases.h"

/* The letters. */
enum {
	AT_EARLY = 'a',
	AT_PRE_KERNEL_1,
	AT_PRE_KERNEL_2,
	AT_POST_KERNEL,
	AT_APPLICATION,
	IN_LOOP,
	HALTED,
	MASKED,
	STARVED,
	FAULT,
};

enum {
	ABOVE_THE_LOOP = 0,
	STACK_BYTES = 512,
};

/* The last place of a stage, which its section's name takes as a number. */
#define	LAST	99

const char smlm_case_name[] = "hangs";

#define	HANG_AT(stage, order)						\
static int								\
hang_at_##stage(void)							\
{									\
	if (smlm_rehearsal_step() == AT_##stage)			\
		smlm_rehearsal_hang();					\
	return (0);							\
}									\
SYS_INIT(hang_at_##stage, stage, order)

/* Behind the firmware's own at this stage, which has read the step. */
HANG_AT(EARLY, 1);
HANG_AT(PRE_KERNEL_1, LAST);
HANG_AT(PRE_KERNEL_2, LAST);
HANG_AT(POST_KERNEL, LAST);
HANG_AT(APPLICATION, LAST);

#ifdef CONFIG_REHEARSAL_SEED
static void
feed(struct k_timer *timer)
{
	ARG_UNUSED(timer);
	smlm_banglejs2_feed();
}

static K_TIMER_DEFINE(feeder, feed, NULL);

static int
feed_before_the_loop(void)
{
	k_timer_start(&feeder, K_SECONDS(1), K_SECONDS(1));
	return (0);
}

SYS_INIT(feed_before_the_loop, POST_KERNEL, 0);
#endif

/* Nothing wakes the processor: no interrupt is left enabled. */
_Noreturn static void
halt(void)
{
	size_t word;

	__disable_irq();
	for (word = 0; word < ARRAY_SIZE(NVIC->ICER); word++)
		NVIC->ICER[word] = UINT32_MAX;
	for (;;)
		__WFI();
}

static void
starve(void *first, void *second, void *third)
{
	ARG_UNUSED(first);
	ARG_UNUSED(second);
	ARG_UNUSED(third);
	smlm_rehearsal_hang();
}

static K_THREAD_STACK_DEFINE(starver_stack, STACK_BYTES);
static struct k_thread starver;

void
smlm_case_begin(uint32_t step)
{
	switch (step) {
	case IN_LOOP:
		smlm_rehearsal_hang();
	case HALTED:
		halt();
	case MASKED:
		__disable_irq();
		smlm_rehearsal_hang();
	case STARVED:
		(void)k_thread_create(&starver, starver_stack, STACK_BYTES,
		    starve, NULL, NULL, NULL, ABOVE_THE_LOOP, 0, K_NO_WAIT);
		break;
	case FAULT:
		__builtin_trap();
	default:
		break;
	}
}

void
smlm_case_turn(uint32_t step)
{
	ARG_UNUSED(step);
}

smlm_clock_left_t
smlm_case_clock(uint32_t step)
{
	ARG_UNUSED(step);
	return (SMLM_CLOCK_BY_WATCHDOG);
}

void
smlm_case_say(char *text, size_t bytes)
{
	ARG_UNUSED(bytes);
	text[0] = '\0';
}
