/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The model of uart_model.h. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "timer.h"

/* The levels of the two queues at which the UART interrupts. */
enum { FEW = 8, LOW = 4 };

typedef struct {
	uint32_t	received[UART_BLOCK_DEPTH];
	uint32_t	waiting;
	uint8_t		sent[UART_BLOCK_DEPTH];
	uint32_t	queued;
	uint8_t		wire;		/* the byte that goes out */
	bool		busy;		/* there is one */
	bool		begun;		/* out of its reset */
	bool		receives, transmits;
	bool		listens, asks;
	bool		silent;		/* for 32 bits behind the last byte */
	bool		overrun;	/* the raw status */
	bool		mark;		/* the next byte carries the overrun */
	bool		fell;		/* the queue to send, to its level */
	uart_model_state_t told;
} uart_model_t;

uart_model_timer_t uart_model_timer;

static struct {
	uart_model_t	uarts[SMLM_CHIP_UARTS];
	uint64_t	now;
	uint64_t	alarm;
	uint32_t	pads;		/* that are a UART's half */
	uint32_t	pulled_up;
	uint32_t	high;		/* and those that fell from there */
	uint32_t	fell;
	bool		alarm_line;
	bool		masked;		/* by the driver or as a handler runs */
	bool		held;		/* by the test */
} model;

/* The pads of the chip that receive, by their UART, and those that send. */
static const uint32_t receiving[SMLM_CHIP_UARTS] = { 0x20022002, 0x02200220 };
static const uint32_t sending[SMLM_CHIP_UARTS] = { 0x10011001, 0x01100110 };

/* What the driver never does ends the test. */
static void
require(bool holds)
{
	if (holds)
		return;
	(void)puts("FAIL: the driver broke the terms of its hardware");
	exit(1);
}

static uart_model_t *
at_work(uint32_t uart)
{
	require(uart < SMLM_CHIP_UARTS && model.uarts[uart].begun);
	return (&model.uarts[uart]);
}

static bool
interrupts(uint32_t uart)
{
	const uart_model_t *const u = &model.uarts[uart];

	return (u->told.line && u->begun && ((u->listens && u->waiting > 0 &&
	    (u->waiting >= FEW || u->silent)) || (u->asks && u->fell)));
}

static void
deliver(void)
{
	for (uint32_t storm = 0; !model.masked && !model.held; storm++) {
		uint32_t uart = 0;

		require(storm < 100);
		while (uart < SMLM_CHIP_UARTS && !interrupts(uart))
			uart++;
		if (uart == SMLM_CHIP_UARTS && !(model.alarm_line &&
		    model.now >= model.alarm))
			return;
		model.masked = true;
		if (uart == SMLM_CHIP_UARTS) {
			smlm_rp2_shared_irq();
		} else {
			model.uarts[uart].told.interrupts++;
			(uart == 0 ? smlm_rp2_uart_0 : smlm_rp2_uart_1)();
		}
		model.masked = false;
	}
}

/* ------------------------------------------------------ the core and the timer */

uint32_t
save_and_disable_interrupts(void)
{
	const uint32_t before = model.masked;

	model.masked = true;
	return (before);
}

void
restore_interrupts(uint32_t before)
{
	model.masked = before != 0;
	deliver();
}

void
hw_set_bits(uint32_t *word, uint32_t bits)
{
	*word |= bits;
}

void
hw_clear_bits(uint32_t *word, uint32_t bits)
{
	*word &= ~bits;
}

void
smlm_core_line_on(uint32_t line)
{
	require(line == SMLM_RP2_ALARM_LINE(SMLM_RP2_ALARM_SHARED));
	model.alarm_line = true;
}

void
smlm_core_line_off(uint32_t line)
{
	require(line == SMLM_RP2_ALARM_LINE(SMLM_RP2_ALARM_SHARED));
	model.alarm_line = false;
}

void
smlm_rp2_alarm_arm(uint32_t alarm, uint64_t at)
{
	require(model.masked && alarm == SMLM_RP2_ALARM_SHARED &&
	    uart_model_timer.inte == 1u << alarm);
	model.alarm = at;
}

void
smlm_rp2_alarm_off(uint32_t alarm)
{
	require(alarm == SMLM_RP2_ALARM_SHARED);
	model.alarm = SMLM_NEVER;
}

bool
smlm_rp2_alarm_reached(uint32_t alarm, uint64_t at)
{
	require(alarm == SMLM_RP2_ALARM_SHARED);
	if (model.now >= at)
		return (true);
	smlm_rp2_alarm_arm(alarm, at);
	return (false);
}

uint64_t
smlm_rp2_now_us(void)
{
	return (model.now);
}

/* ---------------------------------------------------------------- the block */

/*
 * The levels of the pads, behind each step that may change one.  A pad that
 * sends has its UART's, high but in the UART's reset; any other has its pull's.
 */
static void
see_levels(void)
{
	uint32_t high = model.pulled_up;

	for (uint32_t uart = 0; uart < SMLM_CHIP_UARTS; uart++) {
		const uint32_t driven = model.pads & sending[uart];

		high = model.uarts[uart].begun ? high | driven : high & ~driven;
	}
	model.fell |= model.high & ~high;
	model.high = high;
}

void
uart_block_begin(uint32_t uart, uint32_t divider)
{
	const uart_model_state_t told = model.uarts[uart].told;

	model.uarts[uart].begun = false;
	see_levels();
	require(divider == 1 || (divider >= 64 && divider < 65536 * 64));
	model.uarts[uart] = (uart_model_t){ .begun = true, .told = told };
	model.uarts[uart].told.begun++;
	model.uarts[uart].told.divider = divider;
	see_levels();
}

void
uart_block_receive(uint32_t uart)
{
	at_work(uart)->receives = true;
}

void
uart_block_transmit(uint32_t uart)
{
	at_work(uart)->transmits = true;
}

void
uart_block_pull_up(uint32_t pad)
{
	model.pulled_up |= 1u << pad;
	see_levels();
}

void
uart_block_give(uint32_t pad)
{
	model.pads |= 1u << pad;
	see_levels();
}

bool
uart_block_given(uint32_t pad)
{
	return ((model.pads >> pad & 1) != 0);
}

void
uart_block_let_go(uint32_t pad)
{
	model.pads &= ~(1u << pad);
#ifdef SMLM_RP2_SEED_PAD_FALLS
	/* Seeded fault: a pad between two engines is pulled down. */
	model.pulled_up &= ~(1u << pad);
#endif
	see_levels();
}

void
uart_block_listen(uint32_t uart, bool listens)
{
	at_work(uart)->listens = listens;
}

void
uart_block_ask_on(uint32_t uart, bool more)
{
	at_work(uart)->asks = more;
}

bool
uart_block_arrived(uint32_t uart)
{
	return (at_work(uart)->waiting > 0);
}

uint32_t
uart_block_take(uint32_t uart)
{
	uart_model_t *const u = at_work(uart);
	const uint32_t taken = u->received[0];

	require(u->waiting > 0);
	u->waiting--;
	memmove(u->received, u->received + 1, u->waiting * sizeof(u->received[0]));
	return (taken);
}

bool
uart_block_overrun(uint32_t uart)
{
	return (at_work(uart)->overrun);
}

void
uart_block_clear_overrun(uint32_t uart)
{
	at_work(uart)->overrun = false;
}

bool
uart_block_room(uint32_t uart)
{
	return (at_work(uart)->queued < UART_BLOCK_DEPTH);
}

/* The next byte of the queue goes on the wire, once the wire is free. */
static void
load(uart_model_t *u)
{
	if (u->busy || u->queued == 0)
		return;
	u->wire = u->sent[0];
	u->busy = true;
	memmove(u->sent, u->sent + 1, --u->queued);
	/* The interrupt comes of the passage, not of standing below the level. */
	if (u->queued == LOW)
		u->fell = true;
}

void
uart_block_send(uint32_t uart, uint8_t byte)
{
	uart_model_t *const u = at_work(uart);

	require(u->transmits && u->queued < UART_BLOCK_DEPTH);
	u->sent[u->queued++] = byte;
	if (u->queued > LOW)
		u->fell = false;
	load(u);
}

bool
uart_block_busy(uint32_t uart)
{
	return (at_work(uart)->busy);
}

void
uart_block_line_on(uint32_t uart)
{
	at_work(uart)->told.line = true;
	deliver();
}

void
uart_block_line_off(uint32_t uart)
{
	at_work(uart)->told.line = false;
}

/* -------------------------------------------------------------- the test's side */

void
uart_model_reset(void)
{
	memset(&model, 0, sizeof(model));
	model.alarm = SMLM_NEVER;
	uart_model_timer.inte = 0;
}

uart_model_state_t
uart_model_state(uint32_t uart)
{
	uart_model_state_t told = model.uarts[uart].told;

	told.waiting = model.uarts[uart].waiting;
	told.queued = model.uarts[uart].queued + (model.uarts[uart].busy ? 1 : 0);
	return (told);
}

uint32_t
uart_model_pads(void)
{
	return (model.pads);
}

uint32_t
uart_model_high(void)
{
	return (model.high);
}

uint32_t
uart_model_fell(void)
{
	return (model.fell);
}

bool
uart_model_quiet(void)
{
	return (!model.uarts[0].told.line && !model.uarts[1].told.line &&
	    !model.alarm_line && model.alarm == SMLM_NEVER &&
	    uart_model_timer.inte == 0);
}

void
uart_model_mask(bool masked)
{
	model.held = masked;
	deliver();
}

void
uart_model_arrive(uint32_t uart, uint8_t byte, uint32_t marks)
{
	uart_model_t *const u = &model.uarts[uart];

	if (!u->begun || !u->receives ||
	    __builtin_popcount(model.pads & receiving[uart]) != 1)
		return;
	u->silent = false;
	if (u->waiting == UART_BLOCK_DEPTH) {
		u->overrun = u->mark = true;
	} else {
		u->received[u->waiting++] = byte | marks |
		    (u->mark ? UART_BLOCK_OVERRUN : 0);
		u->mark = false;
	}
	deliver();
}

void
uart_model_fall_silent(uint32_t uart)
{
	model.uarts[uart].silent = true;
	deliver();
}

bool
uart_model_leave(uint32_t uart, uint8_t *byte)
{
	uart_model_t *const u = &model.uarts[uart];

	if (!u->busy)
		return (false);
	*byte = u->wire;
	u->busy = false;
	/* Ten bits of 16 times the divider, in cycles of the clock. */
	model.now += (uint64_t)10 * 16 * u->told.divider / 64 /
	    (UART_BLOCK_CLOCK_HZ / 1000000);
	load(u);
	deliver();
	return (true);
}

bool
uart_model_pass(void)
{
	if (model.alarm == SMLM_NEVER)
		return (false);
	if (model.now < model.alarm)
		model.now = model.alarm;
	deliver();
	return (true);
}
