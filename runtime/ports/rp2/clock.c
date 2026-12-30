/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The engine's clock and its one alarm on the RP2040's timer, the engine
 * pointer the port's handlers use, and the port's part of a quiet machine.
 *
 * The clock is the 64-bit microsecond counter, zero at reset, read from its
 * raw halves, which any context may read.
 *
 * An alarm compares the counter's low half for equality.  A match armed for
 * a time that passed meanwhile would wait for a lap of that half, about 72
 * minutes, so arming reads the counter afterwards and pends the alarm's
 * interrupt itself when the time has come: the handler is the one place
 * that acts.  A time more than a lap ahead matches at each lap before it, so
 * the handler acts only when the whole count has reached the time, and else
 * arms the alarm again.  A second interrupt for one time is harmless.
 *
 * The time the handler compares with is written with interrupts masked, with
 * the alarm it belongs to, so the handler never finds half of it.
 *
 * The engine pointer is the only one the port hands to a handler, set
 * before the alarm's line is enabled and cleared only after every line but
 * the console's, the color LEDs', the two buses', the recorder's and the UARTs' is
 * disabled, so a handler that loads it finds the engine or null, never a stale one.  The
 * handlers of those lines reach no engine, and the lines stay on.  A generator's handler
 * and its DMA channel use the arena, the place of the strip whose frame is out, and a
 * bus's read and write the storage of its parts, which lies there too, as do the times
 * that the recorder's channel writes and the bytes that a UART sends.  Each has its line
 * on for as long as it may.  A panel's DMA channels read its place for as long as its
 * list is sent, whatever lines are on.  So an arena serves nobody else before the port
 * is quiet.
 */

#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>

#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pwm.h"
#include "hardware/sync.h"

#include "chance.h"
#include "chip_registers.h"
#include "core.h"
#include "rp2.h"
#include "timer.h"

/* The one line that a quiet machine may have on. */
#define CONSOLE_LINE	SMLM_CORE_LINE_SET(USBCTRL_IRQ)

/* The ends of the color LEDs' frames. */
#define GENERATOR_LINES							\
	(SMLM_CORE_LINE_SET(PIO0_IRQ_0) | SMLM_CORE_LINE_SET(PIO0_IRQ_1))

/*
 * The buses' and the serial lines': their alarm, the I2C controllers, the UARTs, and the
 * DMA's line that is the SPI bus's; and the end of a turn of timed pulses.
 */
#ifndef SMLM_RP2_SEED_TURN_CUT
#define RECORDER_LINES	SMLM_CORE_LINE_SET(SMLM_CHIP_RECORDER_LINE)
#else
/* Seeded fault: quiet while a turn's times are still written to their room. */
#define RECORDER_LINES	0
#endif
#define DRIVER_LINES							\
	(SMLM_CORE_LINE_SET(SMLM_RP2_ALARM_LINE(SMLM_RP2_ALARM_SHARED)) | \
	SMLM_CORE_LINE_SET(I2C0_IRQ) | SMLM_CORE_LINE_SET(I2C1_IRQ) |	\
	SMLM_CORE_LINE_SET(UART0_IRQ) | SMLM_CORE_LINE_SET(UART1_IRQ) |	\
	SMLM_CORE_LINE_SET(DMA_IRQ_1) | RECORDER_LINES)

/* The alarms' lines. */
#define ALARM_LINES							\
	((SMLM_CORE_LINE_SET(SMLM_RP2_ALARMS) - 1) << SMLM_CHIP_TIMER_LINE)

/* The linker script's symbols. */
extern uint8_t smlm_rp2_arena_start[];
extern uint8_t smlm_rp2_arena_end[];

/* The engine the port's handlers serve: a port's static. */
static smlm_engine_t *_Atomic served;

/* The time the engine's alarm is set to. */
static uint64_t alarm_at;

void
smlm_rp2_alarm_off(uint32_t alarm)
{
	SMLM_CHIP_TIMER->armed = 1u << alarm;
	SMLM_CHIP_TIMER->intr = 1u << alarm;
	/* The read back lowers the line before its pending bit goes. */
	(void)SMLM_CHIP_TIMER->intr;
	__dsb();
	smlm_core_line_unpend(SMLM_RP2_ALARM_LINE(alarm));
}

void
smlm_rp2_alarm_arm(uint32_t alarm, uint64_t at)
{
	smlm_rp2_alarm_off(alarm);
	SMLM_CHIP_TIMER->alarm[alarm] = (uint32_t)at;
#ifndef SMLM_RP2_SEED_PASSED_UNSEEN
	if (smlm_rp2_now_us() >= at)
		smlm_core_line_pend(SMLM_RP2_ALARM_LINE(alarm));
#endif
}

bool
smlm_rp2_alarm_reached(uint32_t alarm, uint64_t at)
{
	SMLM_CHIP_TIMER->intr = 1u << alarm;
	(void)SMLM_CHIP_TIMER->intr;
#ifndef SMLM_RP2_SEED_LAP_UNSEEN
	if (smlm_rp2_now_us() < at) {
		smlm_rp2_alarm_arm(alarm, at);
		return (false);
	}
#else
	(void)at;
#endif
	return (true);
}

#ifdef SMLM_RP2_SEED_ENGINE_HANG
/* The engines attached so far. */
static uint32_t engines;
#endif

static uint64_t
port_now([[maybe_unused]] void *ctx)
{
#ifdef SMLM_RP2_SEED_ENGINE_HANG
	/* The seed: the second engine never returns from its first run. */
	if (engines == 2)
		for (;;)
			;
#endif
	return (smlm_rp2_now_us());
}

static void
port_alarm([[maybe_unused]] void *ctx, uint64_t at)
{
	smlm_rp2_alarm(at);
}

void
smlm_rp2_alarm(uint64_t at)
{
	uint32_t mask = save_and_disable_interrupts();

	alarm_at = at;
	smlm_rp2_alarm_arm(SMLM_RP2_ALARM_ENGINE, at);
	restore_interrupts(mask);
}

void
smlm_rp2_alarm_irq(void)
{
	smlm_engine_t *engine;

	if (!smlm_rp2_alarm_reached(SMLM_RP2_ALARM_ENGINE, alarm_at))
		return;
	engine = atomic_load_explicit(&served, memory_order_acquire);
	if (engine != NULL)
		smlm_request_stop(engine);
}

bool
smlm_rp2_post(uint32_t queue, const smlm_event_t *event)
{
	/*
	 * Masked, so that no other handler or the thread posts between the
	 * ring's load of its index and its publication.
	 */
	uint32_t mask = save_and_disable_interrupts();
	smlm_engine_t *engine = atomic_load_explicit(&served,
	    memory_order_acquire);
	bool posted = engine != NULL && smlm_post_isr(engine, queue, event);

	restore_interrupts(mask);
	return (posted);
}

/*
 * A line that is off interrupts nothing, whatever its device holds pending:
 * the boot ROM leaves some so.  The alarms' lines the port turns on, so
 * nothing may wait there.  A panel's DMA goes on with every line off, so it is
 * asked for itself.
 */
bool
smlm_rp2_quiet(void)
{
	return (SMLM_CHIP_TIMER->armed == 0 && SMLM_CHIP_TIMER->inte == 0 &&
	    SMLM_CHIP_TIMER->intr == 0 && smlm_core_lines_are_off_but(CONSOLE_LINE) &&
	    !smlm_core_lines_pend(ALARM_LINES) &&
#ifndef SMLM_RP2_SEED_PANEL_UNASKED
	    smlm_rp2_panel_rests());
#else
	    /* Seeded fault: quiet while a panel's DMA reads its place. */
	    true);
#endif
}

smlm_arena_t
smlm_rp2_arena(void)
{
	return ((smlm_arena_t){ .base = smlm_rp2_arena_start,
	    .bytes = (size_t)(smlm_rp2_arena_end - smlm_rp2_arena_start),
	    .memory_class = SMLM_MEMORY_NORMAL });
}

/*
 * The one way to an engine, in either time: on a quiet machine with no
 * engine served, the engine on port, stored for the port's handlers, and
 * then, in real time alone, the alarm's interrupt enabled.
 */
static smlm_err
attach(smlm_engine_t **out, const smlm_arena_t arenas[], size_t count,
    const smlm_config_t *cfg, const smlm_port_t *port, bool alarm)
{
	smlm_engine_t *engine;
	smlm_err err;

	if (atomic_load_explicit(&served, memory_order_relaxed) != NULL ||
	    !smlm_rp2_quiet())
		return (SMLM_ERR_PORT);
	err = smlm_init(&engine, arenas, count, cfg, port);
	if (err != SMLM_OK)
		return (err);
	atomic_store_explicit(&served, engine, memory_order_release);
#ifdef SMLM_RP2_SEED_ENGINE_HANG
	engines++;
#endif
	if (alarm) {
		SMLM_CHIP_TIMER->inte = 1u << SMLM_RP2_ALARM_ENGINE;
		smlm_core_line_on(
		    SMLM_RP2_ALARM_LINE(SMLM_RP2_ALARM_ENGINE));
	}
	*out = engine;
	return (SMLM_OK);
}

smlm_err
smlm_rp2_init_in(smlm_engine_t **out, const smlm_arena_t *arena,
    const smlm_config_t *cfg, uint32_t chance)
{
	const smlm_port_t port = {
		.now = port_now,
		.alarm = port_alarm,
		.tick_hz = SMLM_RP2_TICK_HZ,
		.chance = chance,
	};

	return (attach(out, arena, 1, cfg, &port, true));
}

smlm_err
smlm_rp2_init(smlm_engine_t **out, const smlm_config_t *cfg)
{
	const smlm_arena_t arena = smlm_rp2_arena();

	return (smlm_rp2_init_in(out, &arena, cfg,
	    SMLM_RP2_CHANCE_STATED));
}

smlm_err
smlm_rp2_init_scripted(smlm_engine_t **out, const smlm_arena_t arenas[],
    size_t count, const smlm_config_t *cfg, const smlm_port_t *port)
{
	return (attach(out, arenas, count, cfg, port, false));
}

/*
 * Disables every line but the console's and those whose handlers reach no engine: the
 * color LEDs' generators', the buses', the recorder's and the UARTs'.  So no handler that
 * could reach the engine starts any more, though a bus's may still be at a part's room
 * in its arena, the recorder's channel at a line's, and a UART's at the bytes that it
 * sends.
 *
 * The rest ends here: what the serial lines receive, the loads of the PWM slices, the
 * levels that inputs were asked for, and the timer's alarms but for the one that those
 * drivers share; and a panel's list, which would go round for ever with no interrupt.
 * Only then is the engine forgotten.  The counter keeps counting.
 */
void
smlm_rp2_quiesce(void)
{
#ifndef SMLM_RP2_SEED_FRAME_CUT
	smlm_core_lines_off_but(CONSOLE_LINE | GENERATOR_LINES | DRIVER_LINES);
#else
	/* Seeded fault: quiet while a frame is out, which has no end any more. */
	smlm_core_lines_off_but(CONSOLE_LINE | DRIVER_LINES);
#endif
	__dsb();
	__isb();
	smlm_rp2_shared_end();
	hw_clear_bits(&SMLM_CHIP_TIMER->inte, ~(1u << SMLM_RP2_ALARM_SHARED));
#ifndef SMLM_RP2_SEED_LOAD_LEFT_DUE
	pwm_hw->inte = 0;
#endif
	for (uint32_t i = 0; i < SMLM_RP2_INPUT_REGISTERS; i++)
		io_bank0_hw->proc0_irq_ctrl.inte[i] = 0;
	for (uint32_t alarm = 0; alarm < SMLM_RP2_ALARM_SHARED; alarm++)
		smlm_rp2_alarm_off(alarm);
#ifndef SMLM_RP2_SEED_PANEL_WALKS
	smlm_rp2_panel_stop();
#endif
	atomic_store_explicit(&served, NULL, memory_order_relaxed);
}
