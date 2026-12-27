/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The clock, the timers, and the one engine that the port's handlers serve.
 *
 * The core has one comparator, which holds its interrupt line high for as long
 * as the count is at or past it.  So the comparator always holds the least of
 * the timers' times, one that has passed interrupts at once, and arming never
 * races the clock.  Whoever changes a timer's time has interrupts masked.
 */

#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>

#include "virt.h"

/* The count and the comparator, each two words of a 64-bit device register. */
#define	smlm_virt_mtime		((volatile uint32_t *)0x0200bff8u)
#define	smlm_virt_mtimecmp	((volatile uint32_t *)0x02004000u)

/* The machine timer's bit of the interrupts enabled. */
enum { MIE_TIMER = 1u << 7 };

static smlm_engine_t *_Atomic served;
static _Atomic uint32_t doorbell;
static uint64_t times[SMLM_VIRT_TIMERS];

void	smlm_virt_timer_irq(void);

uint64_t
smlm_virt_now(void)
{
	uint32_t high, low;

	do {
		high = smlm_virt_mtime[1];
		low = smlm_virt_mtime[0];
	} while (smlm_virt_mtime[1] != high);
	return ((uint64_t)high << 32 | low);
}

/*
 * The time goes to the comparator by its high word raised first, so no half of
 * it is a time that has passed.
 */
static void
compare_with(uint64_t at)
{
	smlm_virt_mtimecmp[1] = UINT32_MAX;
	smlm_virt_mtimecmp[0] = (uint32_t)at;
	smlm_virt_mtimecmp[1] = (uint32_t)(at >> 32);
}

void
smlm_virt_timer_set(smlm_virt_timer_t timer, uint64_t at)
{
	uint32_t status = smlm_virt_mask();
	uint64_t least = SMLM_NEVER;

	times[timer] = at;
	for (size_t i = 0; i < SMLM_VIRT_TIMERS; i++)
		if (times[i] < least)
			least = times[i];
	compare_with(least);
	smlm_virt_unmask(status);
}

bool
smlm_virt_timer_due(smlm_virt_timer_t timer)
{
	return (times[timer] != SMLM_NEVER && times[timer] <= smlm_virt_now());
}

void
smlm_virt_timers_enable(void)
{
	__asm__ volatile ("csrs mie, %0" : : "r"(MIE_TIMER) : "memory");
}

/* A firmware without a device never sets its timer. */
[[gnu::weak]] void
smlm_virt_device_irq(void)
{
	smlm_virt_puts("clock: a device's timer with no handler\n");
	smlm_virt_exit(SMLM_VIRT_EXIT_FAULT);
}

/* The machine timer's interrupt: each timer that is due. */
[[gnu::interrupt("machine")]] void
smlm_virt_timer_irq(void)
{
	if (smlm_virt_timer_due(SMLM_VIRT_TIMER_ALARM)) {
		smlm_engine_t *engine =
		    atomic_load_explicit(&served, memory_order_acquire);

		smlm_virt_timer_set(SMLM_VIRT_TIMER_ALARM, SMLM_NEVER);
		if (engine != NULL)
			smlm_request_stop(engine);
	}
	if (smlm_virt_timer_due(SMLM_VIRT_TIMER_WAKE))
		smlm_virt_timer_set(SMLM_VIRT_TIMER_WAKE, SMLM_NEVER);
	if (smlm_virt_timer_due(SMLM_VIRT_TIMER_DEVICE))
		smlm_virt_device_irq();
}

static uint64_t
port_now(void *ctx)
{
	(void)ctx;
	return (smlm_virt_now());
}

static void
port_alarm(void *ctx, uint64_t at)
{
	(void)ctx;
#ifdef SMLM_VIRT_SEED_NO_ALARM
	at = SMLM_NEVER;
#endif
	smlm_virt_timer_set(SMLM_VIRT_TIMER_ALARM, at);
}

bool
smlm_virt_quiet(void)
{
	uint32_t enabled;

	__asm__ volatile ("csrr %0, mie" : "=r"(enabled));
	for (size_t i = 0; i < SMLM_VIRT_TIMERS; i++)
		if (times[i] != SMLM_NEVER)
			return (false);
	return (enabled == 0);
}

smlm_err
smlm_virt_init_scripted(smlm_engine_t **out, const smlm_arena_t arenas[],
    size_t count, const smlm_config_t *config, const smlm_port_t *port)
{
	smlm_err err;

	if (atomic_load_explicit(&served, memory_order_relaxed) != NULL ||
	    !smlm_virt_quiet())
		return (SMLM_ERR_PORT);
	err = smlm_init(out, arenas, count, config, port);
	if (err == SMLM_OK)
		atomic_store_explicit(&served, *out, memory_order_release);
	return (err);
}

smlm_err
smlm_virt_init(smlm_engine_t **out, const smlm_arena_t arenas[], size_t count,
    const smlm_config_t *config)
{
	static const smlm_port_t port = {
		.now = port_now,
		.alarm = port_alarm,
		.tick_hz = SMLM_VIRT_TICK_HZ,
	};
	smlm_err err = smlm_virt_init_scripted(out, arenas, count, config,
	    &port);

	if (err == SMLM_OK)
		smlm_virt_timers_enable();
	return (err);
}

/* The engine is forgotten last, when no handler can start. */
void
smlm_virt_quiesce(void)
{
	__asm__ volatile ("csrw mie, zero" : : : "memory");
	for (size_t i = 0; i < SMLM_VIRT_TIMERS; i++)
		smlm_virt_timer_set((smlm_virt_timer_t)i, SMLM_NEVER);
	atomic_store_explicit(&served, NULL, memory_order_release);
}

bool
smlm_virt_post(uint32_t queue, const smlm_event_t *event)
{
	uint32_t status = smlm_virt_mask();
	smlm_engine_t *engine =
	    atomic_load_explicit(&served, memory_order_acquire);
	bool posted = engine != NULL && smlm_post_isr(engine, queue, event);

	smlm_virt_unmask(status);
	return (posted);
}

void
smlm_virt_doorbell_ring(void)
{
	atomic_store_explicit(&doorbell, 1, memory_order_release);
}

void
smlm_virt_doorbell_clear(void)
{
	atomic_store_explicit(&doorbell, 0, memory_order_relaxed);
}

/*
 * The wait ends on an interrupt that is enabled and pending though it is
 * masked, so a doorbell rung after the test of it is not slept through.  The
 * timer's interrupt is enabled for the wait alone where no engine has it enabled.
 */
void
smlm_virt_idle_until(uint64_t wake)
{
	uint32_t status = smlm_virt_mask();

	if (atomic_load_explicit(&doorbell, memory_order_acquire) == 0 &&
	    smlm_virt_now() < wake) {
		uint32_t enabled;

		__asm__ volatile ("csrrs %0, mie, %1" : "=r"(enabled)
		    : "r"(MIE_TIMER) : "memory");
		smlm_virt_timer_set(SMLM_VIRT_TIMER_WAKE, wake);
		__asm__ volatile ("wfi" : : : "memory");
		smlm_virt_timer_set(SMLM_VIRT_TIMER_WAKE, SMLM_NEVER);
		__asm__ volatile ("csrw mie, %0" : : "r"(enabled) : "memory");
	}
	smlm_virt_unmask(status);
}
