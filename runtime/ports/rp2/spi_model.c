/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The model of spi_model.h. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pins.h"

/* The places of each of the controller's queues. */
enum { DEPTH = 8 };

/* A channel: what is left of its move, and where that lies. */
typedef struct {
	volatile uint8_t	*at;
	uint32_t		 left;
	bool			 run;
} channel_t;

static struct {
	smlm_spi_wire_t	*wire;
	const uint32_t	*selects;
	uint64_t	 now;		/* in nanoseconds */
	uint64_t	 dma_at;	/* when the DMA works next */
	uint32_t	 dma_late;
	/* The controller. */
	bool		 enabled;
	uint32_t	 divisor, mode;
	uint8_t		 sending[DEPTH], received[DEPTH];
	uint32_t	 to_send, waiting;
	uint8_t		 leaving;	/* the byte that is on the wire next */
	bool		 loaded;	/* there is one */
	uint64_t	 busy_until;
	/* The DMA. */
	channel_t	 sends, takes;
	bool		 ended, halted;
	/* The core. */
	bool		 pended, masked;
	spi_model_state_t told;
} model;

/* What the driver never does ends the test. */
static void
require(bool holds)
{
	if (holds)
		return;
	(void)puts("FAIL: the driver broke the terms of its hardware");
	exit(1);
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
}

uint64_t
smlm_rp2_now_us(void)
{
	return (model.now / 1000);
}

void
spi_block_line_on(void)
{
	model.told.line = true;
}

void
spi_block_line_off(void)
{
	model.told.line = false;
}

void
spi_block_pend(void)
{
	model.pended = true;
}

void (*spi_model_rung)(void);

void
smlm_rp2_doorbell_ring(void)
{
	if (spi_model_rung != NULL)
		spi_model_rung();
}

/* ----------------------------------------------------------------- the selects */

static uint32_t
select_of(uint32_t pad)
{
	uint32_t part = 0;

	while (part < SPI_PARTS && model.selects[part] != pad)
		part++;
	require(part < SPI_PARTS);
	return (part);
}

void
smlm_pin_release(uint32_t pin)
{
	(void)select_of(pin);
}

void
smlm_pin_drive(uint32_t pin, bool high)
{
	smlm_spi_wire_select(model.wire, select_of(pin), high, model.now);
}

/* ---------------------------------------------------------------- the controller */

void
spi_block_set_up(spi_block_t *block, uint32_t spi)
{
	require(spi == 0 && !block->is_set_up);
	block->is_set_up = true;
}

bool
spi_block_is_set_up(const spi_block_t *block)
{
	return (block->is_set_up);
}

void
spi_block_prepare(uint32_t pad, bool pulled_up)
{
	model.told.pulled_up |= pulled_up ? 1u << pad : 0;
}

/* The lines of the bus move here, so no select may float. */
void
spi_block_claim(uint32_t pad)
{
	if ((model.told.pads & 1u << pad) == 0 && !smlm_spi_wire_rests(model.wire))
		(void)puts("FAIL: the bus's pads are taken before every select is high");
	model.told.pads |= 1u << pad;
}

/* The word is the model's own. */
uint32_t
spi_block_clock_word(uint32_t even, uint32_t then, uint32_t mode)
{
	require(even >= 2 && even <= 254 && even % 2 == 0 && then >= 1 && then <= 256 &&
	    mode < 4);
	return (even * then << 2 | mode);
}

void
spi_block_clock(const spi_block_t *block, uint32_t word)
{
	require(block->is_set_up && model.takes.left == 0 && !model.loaded &&
	    model.waiting == 0 && model.now >= model.busy_until);
	model.divisor = word >> 2;
	model.mode = word & 3;
	model.enabled = true;
	smlm_spi_wire_clock(model.wire, SPI_BLOCK_CLOCK_HZ / model.divisor, model.mode);
}

bool
spi_block_clocking(const spi_block_t *block)
{
	require(block->is_set_up);
	if (model.now >= model.busy_until)
		return (model.loaded && spi_model_byte());
	/* The look itself takes some time. */
	model.now += 8;
	return (true);
}

void
spi_block_pause(void)
{
	model.now += 1000;
}

/* ----------------------------------------------------------------------- the DMA */

/* The first of the queue goes on to the wire, which has no byte. */
static void
load(void)
{
	if (model.loaded || model.to_send == 0)
		return;
	model.leaving = model.sending[0];
	model.loaded = true;
	memmove(model.sending, model.sending + 1, --model.to_send);
}

/* What the two channels can do now. */
static void
transfer(void)
{
	while (model.sends.left > 0 && model.to_send < DEPTH) {
		model.sending[model.to_send++] = *model.sends.at;
		model.sends.at += model.sends.run ? 1 : 0;
		model.sends.left--;
		load();
	}
	while (model.takes.left > 0 && model.waiting > 0 && !model.halted) {
		*model.takes.at = model.received[0];
		model.takes.at += model.takes.run ? 1 : 0;
		memmove(model.received, model.received + 1, --model.waiting);
		if (--model.takes.left == 0)
			model.ended = true;
	}
	model.dma_at = model.now + model.dma_late;
}

void
spi_block_move(const spi_block_t *block, const volatile uint8_t *from,
    volatile uint8_t *to, bool receives, uint32_t count)
{
	require(block->is_set_up && model.enabled && count > 0 && model.takes.left == 0 &&
	    model.sends.left == 0 && !model.loaded && model.waiting == 0);
	model.sends = (channel_t){ (volatile uint8_t *)(uintptr_t)from, count, !receives };
	model.takes = (channel_t){ to, count, receives };
	model.told.sent_from = from;
	model.told.received_into = to;
	model.ended = false;
	transfer();
}

spi_block_end_t
spi_block_end(void)
{
	if (!model.ended)
		return (SPI_BLOCK_NOT_YET);
	model.ended = false;
	return (model.halted ? SPI_BLOCK_HALTED : SPI_BLOCK_THROUGH);
}

/* -------------------------------------------------------------- the test's side */

void
spi_model_reset(smlm_spi_wire_t *wire, const uint32_t selects[SPI_PARTS],
    uint32_t late_ns)
{
	memset(&model, 0, sizeof(model));
	model.wire = wire;
	model.selects = selects;
	model.dma_late = late_ns;
}

/* The DMA works where its time has come, or as the controller stands still for it. */
static void
let_transfer(void)
{
	if (!model.loaded && model.now < model.dma_at)
		model.now = model.dma_at;
	if (model.now >= model.dma_at)
		transfer();
}

bool
spi_model_byte(void)
{
	/* The clocks of a byte, with the pause between two in the modes 0 and 2. */
	const uint32_t periods = model.mode % 2 == 0 ? 10 : 8;
	const uint32_t period = 1000000000u / (SPI_BLOCK_CLOCK_HZ / model.divisor);
	uint64_t from;
	uint8_t in;

	if (model.now < model.busy_until)
		model.now = model.busy_until;
	let_transfer();
	if (!model.loaded)
		return (false);
	from = model.now;
	model.busy_until = from + (uint64_t)periods * period;
	in = smlm_spi_wire_byte(model.wire, model.leaving, from, model.busy_until);
	model.loaded = false;
	load();
	/* It is taken in the middle of its last clock. */
	model.now = model.busy_until - period / 2;
	if (model.waiting < DEPTH)
		model.received[model.waiting++] = in;
	else
		model.told.lost++;
	/* Behind the last byte nothing goes on but the DMA. */
	let_transfer();
	return (true);
}

bool
spi_model_interrupt(void)
{
	require(!model.masked);
	if (!model.told.line || !(model.pended || model.ended))
		return (false);
	model.pended = false;
	model.masked = true;
	model.told.interrupts++;
	smlm_rp2_spi_irq();
	model.masked = false;
	return (true);
}

void
spi_model_halt(void)
{
	model.halted = model.ended = true;
}

void
spi_model_pass(uint64_t ns)
{
	model.now += ns;
}

spi_model_state_t
spi_model_state(void)
{
	return (model.told);
}
