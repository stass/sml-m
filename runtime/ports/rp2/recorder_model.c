/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The model of the recorder's part of the RP2040: recorder_model.h. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "recorder_model.h"

enum { MACHINES = 2, DEPTH = 4, FLAGS = 8, PLACES = 32 };

/*
 * What a pad's level takes to fall when the block pulls it, and to rise by its pull-up:
 * a slow pad with a long wire.
 */
enum { FALL_NS = 500, RISE_NS = 1500 };

/* The most polls of one handler: more is a wait that nothing ends. */
enum { POLLS = 100000 };

typedef struct queue {
	uint32_t	words[DEPTH];
	uint32_t	count;
} queue_t;

typedef struct machine {
	uint32_t	x, y, in, out;	/* the scratch and the shift registers */
	uint32_t	in_count;
	uint32_t	place;
	uint32_t	delay;
	bool		enabled;
	/* The configuration. */
	bool		listens;	/* or plays, with one side pin */
	uint32_t	pad;
	bool		directions;
	uint32_t	wrap_from, wrap_to;
	queue_t		sent, taken;	/* to the machine and from it */
} machine_t;

/* A pad as the block has it, and as the processor does. */
typedef struct pad {
	bool		configured, given, low_at_rest;
	bool		high, driven;	/* by the block */
	bool		moved;
	uint64_t	since;
} pad_t;

static struct {
	uint16_t	program[PLACES];
	machine_t	machines[MACHINES];
	bool		flags[FLAGS];
	uint32_t	cycle_ns;
	bool		stood_still;
	pad_t		pads[RECORDER_MODEL_PADS];

	uint16_t	*room;
	uint32_t	to_come;
	uint64_t	carried_at;	/* the last transfer's beginning */
	bool		flying;
	uint16_t	flown;
	uint64_t	lands_at;

	bool		attended;
	bool		masked;
	bool		pending;
	bool		stale;		/* pending behind its flag */
	uint64_t	pending_since;
	uint32_t	polls;
} chip;

recorder_model_t recorder_model;

/* What the chip cannot do, or no program of the driver's needs, ends the test. */
static void
require(bool holds, const char *what)
{
	if (holds)
		return;
	fprintf(stderr, "recorder_model: %s\n", what);
	exit(EXIT_FAILURE);
}

static void
put(queue_t *queue, uint32_t word)
{
	require(queue->count < DEPTH, "a queue overrun");
	queue->words[queue->count++] = word;
}

static uint32_t
take(queue_t *queue)
{
	const uint32_t word = queue->words[0];

	require(queue->count > 0, "a word taken from an empty queue");
	queue->count--;
	memmove(queue->words, queue->words + 1, queue->count * sizeof(word));
	return (word);
}

/* ------------------------------------------------------------------ the pads */

static bool
nothing_pulls(uint32_t pad, uint64_t ns)
{
	(void)pad;
	(void)ns;
	return (false);
}

/* The block's level or direction of a pad, by a side pin or a set. */
static void
move(uint32_t number, bool directions, bool value)
{
	pad_t *const pad = &chip.pads[number];
	recorder_pad_t *const seen = &recorder_model.pads[number];
	bool moved;

	if (directions)
		pad->driven = value;
	else
		pad->high = value;
	if (!pad->given)
		return;
	seen->shorted |= pad->driven && pad->high && !pad->low_at_rest;
	moved = pad->low_at_rest ? pad->driven && pad->high : pad->driven;
	if (moved == pad->moved)
		return;
	pad->moved = moved;
	pad->since = recorder_model.now;
	if (moved) {
		seen->pulses++;
		seen->from = recorder_model.now;
	} else {
		seen->to = recorder_model.now;
	}
}

static bool
level(uint32_t number)
{
	const pad_t *const pad = &chip.pads[number];
	const uint64_t now = recorder_model.now;

	require(pad->configured, "a pad that nobody configured");
	if (pad->low_at_rest)
		return (pad->moved);
	if (recorder_model.part_pulls(number, now))
		return (false);
	if (pad->moved)
		return (now < pad->since + FALL_NS);
	return (pad->since == 0 || now >= pad->since + RISE_NS);
}

/* -------------------------------------------------------------- the machines */

/* A jump's condition, with its count's step. */
static bool
jumps(machine_t *machine, uint32_t condition)
{
	switch (condition) {
	case 0:
		return (true);
	case 2:
		return (machine->x-- != 0);
	case 4:
		return (machine->y-- != 0);
	case 6:
		return (level(machine->pad));
	default:
		require(false, "a jump of another condition");
		return (false);
	}
}

/* Sixteen bits of X taken in, which are an entry; false while the queue is full. */
static bool
takes_in(machine_t *machine, uint32_t operands)
{
	require(machine->listens && operands == (1u << 5 | 16u) &&
	    machine->in_count == 0, "bits taken in otherwise");
	if (machine->taken.count == DEPTH) {
		chip.stood_still = true;
		return (false);
	}
	put(&machine->taken, machine->x & 0xffff);
	if (machine->taken.count > recorder_model.fullest)
		recorder_model.fullest = machine->taken.count;
	return (true);
}

static void
shift_out(machine_t *machine, uint32_t operands)
{
	require((operands & 31) == 0, "a part of a word shifted out");
	if (operands >> 5 == 1)
		machine->x = machine->out;
	else if (operands >> 5 == 2)
		machine->y = machine->out;
	else
		require(false, "a word shifted out elsewhere");
}

static void
set(machine_t *machine, uint32_t operands)
{
	require(!machine->listens && (operands >> 5 == 0 || operands >> 5 == 4) &&
	    (operands & 31) <= 1, "a set of something else");
	move(machine->pad, operands >> 5 == 4, (operands & 31) != 0);
}

/*
 * One instruction, but for its delay; false while it stalls.  The side pin of one that
 * stalls would move all the same, but none of the player's does.
 */
static bool
execute(machine_t *machine, uint32_t word, bool *jumped)
{
	const uint32_t operands = word & 0xff;

	*jumped = false;
	switch (word >> 13) {
	case 0:
		*jumped = jumps(machine, operands >> 5);
		if (*jumped)
			machine->place = operands & 31;
		break;
	case 1:
		require((operands & 0xf8) == 0xc0, "a wait for no flag");
		if (!chip.flags[operands & 7])
			return (false);
		chip.flags[operands & 7] = false;
		break;
	case 2:
		if (!takes_in(machine, operands))
			return (false);
		break;
	case 3:
		shift_out(machine, operands);
		break;
	case 4:
		require(operands == 0xa0, "a push, or a pull that does not wait");
		if (machine->sent.count == 0)
			return (false);
		machine->out = take(&machine->sent);
		break;
	case 6:
		require(operands < FLAGS, "a flag lowered, or waited for");
		chip.flags[operands] = true;
		break;
	case 7:
		set(machine, operands);
		break;
	default:
		require(false, "a move");
	}
	/* A side pin wins over a set of the same pad. */
	if (!machine->listens)
		move(machine->pad, machine->directions, (word >> 12 & 1) != 0);
	return (true);
}

static void
step(machine_t *machine)
{
	uint32_t word, delay;
	bool jumped;

	if (!machine->enabled)
		return;
	if (machine->delay > 0) {
		machine->delay--;
		return;
	}
	word = chip.program[machine->place];
	delay = word >> 8 & (machine->listens ? 31 : 15);
	if (!execute(machine, word, &jumped))
		return;
	machine->delay = delay;
	if (!jumped)
		machine->place = machine->place == machine->wrap_from ?
		    machine->wrap_to : (machine->place + 1) % PLACES;
}

/* --------------------------------------------------------------- the channel */

static void
carry(void)
{
	queue_t *const queue = &chip.machines[RECORDER_LISTENER].taken;
	const uint64_t now = recorder_model.now;

	if (chip.flying && now >= chip.lands_at) {
		*chip.room++ = chip.flown;
		chip.flying = false;
	}
	if (chip.flying || chip.to_come == 0 || queue->count == 0 ||
	    now < chip.carried_at + recorder_model.carry_every_ns ||
	    (now >= recorder_model.pause_from && now < recorder_model.pause_to))
		return;
	chip.flown = (uint16_t)take(queue);
	chip.flying = true;
	chip.lands_at = now + recorder_model.carry_ns;
	chip.carried_at = now;
	chip.to_come--;
}

/* ------------------------------------------------------------- time and the core */

static void
handle(void)
{
	chip.masked = true;
	chip.polls = 0;
	recorder_model.interrupts++;
	smlm_rp2_recorder_irq();
	chip.masked = false;
}

static void
interrupt(void)
{
	bool raised = chip.flags[RECORDER_END_FLAG];

#ifdef SMLM_RP2_SEED_EACH_INTERRUPTS
	/* Seeded fault: every entry of the listener's queue interrupts too. */
	raised |= chip.machines[RECORDER_LISTENER].taken.count > 0;
#endif
	if (chip.stale && chip.attended && !chip.masked) {
		chip.stale = false;
		handle();
		return;
	}
	if (!raised || !chip.attended || chip.masked) {
		chip.pending = false;
		return;
	}
	if (!chip.pending) {
		chip.pending = true;
		chip.pending_since = recorder_model.now;
	}
	if (recorder_model.now < chip.pending_since + recorder_model.handler_ns)
		return;
	chip.pending = false;
	handle();
}

static void
cycle(void)
{
	for (uint32_t i = 0; i < MACHINES; i++)
		step(&chip.machines[i]);
	carry();
	recorder_model.now += chip.cycle_ns;
}

void
recorder_model_pass(uint64_t ns)
{
	/* A turn that begins meanwhile begins its own time. */
	for (uint64_t passed = 0; passed < ns; passed += chip.cycle_ns) {
		cycle();
		interrupt();
	}
}

void
recorder_model_reset(void)
{
	memset(&chip, 0, sizeof(chip));
	chip.cycle_ns = 1000;
	recorder_model = (recorder_model_t){ .part_pulls = nothing_pulls };
}

bool
recorder_model_settled(void)
{
	for (uint32_t i = 0; i < MACHINES; i++)
		if (chip.machines[i].enabled || chip.machines[i].sent.count > 0 ||
		    chip.machines[i].taken.count > 0)
			return (false);
	for (uint32_t i = 0; i < FLAGS; i++)
		if (chip.flags[i])
			return (false);
	return (!chip.flying && chip.to_come == 0 && !chip.attended);
}

bool
recorder_model_rests(uint32_t number, bool driven)
{
	const pad_t *const pad = &chip.pads[number];

	return (pad->configured && pad->low_at_rest == driven && !pad->high &&
	    (!pad->given || pad->driven == driven));
}

/* ---------------------------------------------------- the functions of the block */

void
recorder_block_rest(uint32_t pad, bool driven)
{
	chip.pads[pad] = (pad_t){ .configured = true, .low_at_rest = driven };
}

void
recorder_block_prepare(const uint16_t program[], uint32_t words, uint32_t cycles)
{
	require(words <= PLACES && 1000 % cycles == 0, "a program too long");
	memset(chip.program, 0, sizeof(chip.program));
	memcpy(chip.program, program, words * sizeof(program[0]));
	for (uint32_t i = 0; i < MACHINES; i++) {
		chip.machines[i].enabled = false;
		chip.machines[i].delay = 0;
	}
	memset(chip.flags, 0, sizeof(chip.flags));
	chip.stood_still = false;
	chip.cycle_ns = 1000 / cycles;
	/* The turn's own time, in which its pads have rested for ever. */
	recorder_model.now = 0;
	chip.carried_at = 0;
	memset(recorder_model.pads, 0, sizeof(recorder_model.pads));
	for (uint32_t i = 0; i < RECORDER_MODEL_PADS; i++)
		chip.pads[i].since = 0;
}

void
recorder_block_listener(uint32_t pad, uint32_t wrap_from, uint32_t wrap_to)
{
	machine_t *const machine = &chip.machines[RECORDER_LISTENER];

	machine->listens = true;
	machine->pad = pad;
	machine->wrap_from = wrap_from;
	machine->wrap_to = wrap_to;
}

void
recorder_block_player(uint32_t pad, bool directions)
{
	machine_t *const machine = &chip.machines[RECORDER_PLAYER];

	require(chip.pads[pad].configured, "a pulse on a pad that nobody configured");
	machine->pad = pad;
	machine->directions = directions;
	machine->wrap_from = PLACES - 1;
}

void
recorder_block_give(uint32_t pad)
{
	const pad_t *const given = &chip.pads[pad];

	require(!given->high && given->driven == given->low_at_rest,
	    "a pad that the block takes over from its rest");
	chip.pads[pad].given = true;
}

void
recorder_block_hand(uint32_t machine, uint32_t word)
{
	put(&chip.machines[machine].sent, word);
}

void
recorder_block_execute(uint32_t machine, uint32_t instruction)
{
	bool jumped;

	require(!chip.machines[machine].enabled &&
	    execute(&chip.machines[machine], instruction, &jumped),
	    "an instruction handed over that stalls");
}

void
recorder_block_carry(uint16_t *room, uint32_t count)
{
	require(!chip.flying && chip.to_come == 0,
	    "a channel started while it is at work");
	chip.room = room;
	chip.to_come = count;
}

bool
recorder_block_carries(void)
{
	require(chip.polls++ < POLLS, "a transfer that nothing ends");
	cycle();
	return (chip.flying || chip.to_come > 0);
}

void
recorder_block_run(void)
{
	require(chip.machines[RECORDER_LISTENER].taken.count == 0,
	    "a time of an earlier turn in the queue");
	chip.attended = true;
	for (uint32_t i = 0; i < MACHINES; i++)
		chip.machines[i].enabled = true;
}

bool
recorder_block_ended(void)
{
	return (chip.flags[RECORDER_END_FLAG]);
}

void
recorder_block_stop(void)
{
	for (uint32_t i = 0; i < MACHINES; i++)
		chip.machines[i].enabled = false;
	chip.attended = false;
	chip.flags[RECORDER_END_FLAG] = false;
	chip.stale = recorder_model.stays_pending;
}

bool
recorder_block_stood_still(void)
{
	return (chip.stood_still);
}
