/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The model of the I2C bus's hardware: i2c_model.h. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "i2c_model.h"
#include "i2c_pads.h"
#include "unit_turn.h"

/* What the pads' pull-ups alone take to bring the clock up. */
enum { RISE_US = 8 };

i2c_model_t i2c_model = { .now = 1, .alarm = SMLM_NEVER };

/* The controller but for what a test reads. */
static struct {
	i2c_command_t	commands[I2C_BLOCK_DEPTH];
	uint32_t	command_count;
	uint8_t		replies[I2C_BLOCK_DEPTH];
	uint32_t	reply_count;
	bool		gave_up;
	bool		unacknowledged;
	bool		stopped;
	bool		listens_on;
	bool		listens_more;
	bool		clock_low;
	uint64_t	clock_up_at;	/* the line has risen by then */
	bool		ends_late;	/* i2c_model_end_late's byte is still to come */
	uint8_t		late;
	bool		attended;	/* the line of the interrupt is on */
	bool		pending;
	bool		masked;		/* by the driver, or in a handler */
} block;

/* What the controller cannot do, or a storm of interrupts, ends the test. */
static void
require(bool holds)
{
	if (holds)
		return;
	fputs("i2c_model: no controller does that\n", stderr);
	exit(EXIT_FAILURE);
}

i2c_model_user_t i2c_model_users[SMLM_CHIP_PADS];

static i2c_model_user_t *
user_of(uint32_t pad)
{
	require(pad < SMLM_CHIP_PADS);
	return (&i2c_model_users[pad]);
}

bool
i2c_model_reaches(uint32_t pad)
{
	return (i2c_model.running && i2c_block_given(pad) &&
	    SMLM_RP2_I2C_OF(pad) == SMLM_RP2_I2C_OF(i2c_model.data));
}

static bool
interrupts(void)
{
	return (block.pending || (i2c_model.running && (block.stopped ||
	    (block.listens_on && (block.gave_up ||
	    block.reply_count >= I2C_BLOCK_DEPTH / 2)) ||
	    (block.listens_more &&
	    block.command_count <= I2C_BLOCK_DEPTH / 4))));
}

/* The handlers of what is due, neither inside the other. */
static void
deliver(void)
{
	for (uint32_t storm = 0; !block.masked; storm++) {
		const bool controller = block.attended && interrupts();

		require(storm < 100);
		if (!controller && i2c_model.now < i2c_model.alarm)
			return;
		block.masked = true;
		if (controller) {
			block.pending = false;
			i2c_model.interrupts++;
			smlm_rp2_i2c_irq();
		} else {
			smlm_rp2_bus_due();
		}
		block.masked = false;
	}
}

uint32_t
save_and_disable_interrupts(void)
{
	const uint32_t before = block.masked;

	block.masked = true;
	return (before);
}

void
restore_interrupts(uint32_t before)
{
	block.masked = before != 0;
	deliver();
}

uint64_t
smlm_rp2_now_us(void)
{
	return (I2C_MODEL_HELD_US + i2c_model.now);
}

void (*i2c_model_rung)(void);

void
smlm_rp2_doorbell_ring(void)
{
	if (i2c_model_rung != NULL)
		i2c_model_rung();
}

/* ------------------------------------------------- the controller's functions */

static void
of_the_pair(uint32_t data)
{
	require(data == i2c_model.data);
}

static void
running(uint32_t data)
{
	of_the_pair(data);
	require(i2c_model.running);
}

bool
i2c_block_high(uint32_t data, uint32_t lines)
{
	const bool clock_high = !i2c_model.clock_held && !block.clock_low &&
	    i2c_model.now >= block.clock_up_at;

	of_the_pair(data);
	return (((lines & I2C_DATA) == 0 || !i2c_model.data_held) &&
	    ((lines & I2C_CLOCK) == 0 || clock_high));
}

void
i2c_block_begin(uint32_t data, uint32_t address, uint32_t hz)
{
	of_the_pair(data);
	require(!i2c_model.running && address < 0x80);
	block.command_count = block.reply_count = 0;
	block.gave_up = block.stopped = false;
	block.listens_on = block.listens_more = false;
	i2c_model.running = true;
	i2c_model.aborting = false;
	i2c_model.address = address;
	i2c_model.hz = hz;
	i2c_model.begins++;
}

void
i2c_block_end(uint32_t data)
{
	of_the_pair(data);
	i2c_model.running = false;
	block.attended = false;
}

void
i2c_block_attend(uint32_t data)
{
	of_the_pair(data);
	block.pending = false;
	block.attended = true;
}

void
i2c_block_pend(uint32_t data)
{
	of_the_pair(data);
	block.pending = true;
}

bool
i2c_block_room(uint32_t data)
{
	running(data);
	return (block.command_count < I2C_BLOCK_DEPTH);
}

static void
push(uint32_t data, i2c_command_t command)
{
	running(data);
	/* A command behind an abort would begin a transfer of its own. */
	require(block.command_count < I2C_BLOCK_DEPTH && !block.gave_up &&
	    !i2c_model.aborting);
	block.commands[block.command_count++] = command;
}

void
i2c_block_send(uint32_t data, uint8_t byte, bool last)
{
	push(data, (i2c_command_t){ .byte = byte, .last = last });
}

void
i2c_block_ask(uint32_t data, bool restart, bool last)
{
	push(data, (i2c_command_t){ .read = true, .restart = restart,
	    .last = last });
}

bool
i2c_block_empty(uint32_t data)
{
	running(data);
	return (block.command_count == 0);
}

uint32_t
i2c_block_arrived(uint32_t data)
{
	const uint32_t count = block.reply_count;

	running(data);
	if (count == 0 && block.ends_late) {
		block.ends_late = false;
		block.command_count = 0;
		block.replies[block.reply_count++] = block.late;
		block.stopped = true;
	}
	return (count);
}

uint8_t
i2c_block_take(uint32_t data)
{
	const uint8_t first = block.replies[0];

	running(data);
	require(block.reply_count > 0);
	memmove(block.replies, block.replies + 1, --block.reply_count);
	return (first);
}

bool
i2c_block_gave_up(uint32_t data)
{
	running(data);
	return (block.gave_up);
}

bool
i2c_block_unacknowledged(uint32_t data)
{
	running(data);
	return (block.unacknowledged);
}

bool
i2c_block_stopped(uint32_t data)
{
	const bool stopped = block.stopped;

	running(data);
	block.stopped = false;
	return (stopped);
}

void
i2c_block_listen(uint32_t data, bool goes_on, bool more)
{
	running(data);
	block.listens_on = goes_on;
	block.listens_more = more;
}

void
i2c_block_abort(uint32_t data)
{
	running(data);
	require(!i2c_model.aborting);
	i2c_model.aborting = true;
}

void
i2c_block_clock(uint32_t data, bool low)
{
	of_the_pair(data);
	require(!i2c_model.running && block.clock_low != low);
	block.clock_low = low;
	if (!low)
		block.clock_up_at = i2c_model.now + RISE_US;
	if (!low)
		i2c_model.clocks++;
	else if (i2c_model.data_held && i2c_model.data_clocks > 0 &&
	    --i2c_model.data_clocks == 0)
		i2c_model.data_held = false;
}

void
i2c_block_claim(uint32_t data)
{
	i2c_model.data = data;
	i2c_block_end(data);
	*user_of(data) = *user_of(data + 1) = I2C_MODEL_AN_I2C;
}

bool
i2c_block_given(uint32_t pad)
{
	return (*user_of(pad) == I2C_MODEL_AN_I2C);
}

void
smlm_pin_release(uint32_t pin)
{
	*user_of(pin) = I2C_MODEL_NOBODY;
}

void
i2c_block_alarm(uint64_t at)
{
	if (at == SMLM_NEVER)
		i2c_model.alarm = SMLM_NEVER;
	else
		/* An instant that has passed is due at once. */
		i2c_model.alarm = at < I2C_MODEL_HELD_US ? 0 :
		    at - I2C_MODEL_HELD_US;
}

/* --------------------------------------------------------- what a test plays */

void
i2c_model_reset(void)
{
	const uint32_t data = i2c_model.data;

	smlm_rp2_held_us = I2C_MODEL_HELD_US;
	i2c_model = (i2c_model_t){ .now = 1, .data = data, .alarm = SMLM_NEVER };
	memset(&block, 0, sizeof(block));
}

bool
i2c_model_command(i2c_command_t *command)
{
	require(i2c_model.running && !block.gave_up);
	if (block.command_count == 0)
		return (false);
	*command = block.commands[0];
	block.command_count--;
	memmove(block.commands, block.commands + 1,
	    block.command_count * sizeof(block.commands[0]));
	deliver();
	return (true);
}

void
i2c_model_reply(uint8_t byte)
{
	/* No handler came in time, or more was asked for than there is room. */
	require(i2c_model.running && block.reply_count < I2C_BLOCK_DEPTH);
	for (uint32_t pad = 0; pad < SMLM_CHIP_PADS; pad++)
		if (pad / 2 != i2c_model.data / 2 && i2c_model_reaches(pad))
			byte = UINT8_MAX;
	block.replies[block.reply_count++] = byte;
	deliver();
}

void
i2c_model_stop(void)
{
	require(i2c_model.running);
	block.stopped = true;
	deliver();
}

void
i2c_model_end_late(uint8_t byte)
{
	require(i2c_model.running && !block.ends_late);
	block.ends_late = true;
	block.late = byte;
}

void
i2c_model_lose(i2c_loss_t loss)
{
	require(i2c_model.running);
	block.gave_up = true;
	block.unacknowledged = loss == I2C_MODEL_UNACKNOWLEDGED;
	block.command_count = block.reply_count = 0;
	deliver();
}

void
i2c_model_leap(uint64_t at)
{
	i2c_model.now = at;
	deliver();
}

void
i2c_model_pass(uint64_t at)
{
	while (i2c_model.alarm <= at)
		i2c_model_leap(i2c_model.alarm > i2c_model.now ?
		    i2c_model.alarm : i2c_model.now);
	i2c_model_leap(at);
}

bool
i2c_model_quiet(void)
{
	return (!i2c_model.running && !block.attended &&
	    i2c_model.alarm == SMLM_NEVER);
}
