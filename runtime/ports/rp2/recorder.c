/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The recorder of timed pulses (recorder.h) over its part of the chip
 * (recorder_block.h).
 *
 * Two state machines start on one cycle, each with a word that says what the turn is.
 * The player plays the pulse and raises a flag between the two.  The listener looks at
 * the pad once in each microsecond, on whatever path of its program, and counts these
 * looks down; where the level has changed, it hands over the count.  So a time is a
 * difference of two counts, which nothing adds up, and the last look is the end of the
 * turn, whenever a handler runs.  Behind it each waits for the word of the next turn, so
 * their program is loaded once, before the first.
 *
 * The listener hands over an entry for each time that was asked for, in every turn: at
 * the last look a mark that is no time for each that did not come.  So the DMA channel
 * ends by its own count, whatever the wire did, and no transfer is ever broken off.
 * Where the channel does not empty the queue in time, the listener stands still, and
 * the block keeps note of it: that turn is lost.
 */

#include "pins.h"
#include "recorder.h"
#include "recorder_block.h"
#include "rp2.h"
#include "state_machine.h"
#include "unit_turn.h"

/* The machines' cycles in a microsecond, and what a look and its count take of them. */
enum {
	CYCLES = 5,
#ifndef SMLM_RP2_SEED_COARSE
	STEADY = CYCLES - 1,	/* behind a look that found no change */
#else
	/* Seeded fault: a look that comes a cycle late where nothing changed. */
	STEADY = CYCLES,
#endif
	CHANGED = CYCLES - 3,	/* behind one that did, and handed its count over */
#ifndef SMLM_RP2_SEED_SHORT_PULSE
	PULSE = CYCLES		/* of each microsecond of the pulse */
#else
	/* Seeded fault: a pulse whose microseconds are short. */
	PULSE = CYCLES - 1
#endif
};

/* The count at the first look; the mark is what a look behind the last would count. */
enum {
#ifndef SMLM_RP2_SEED_LATE_CUT
	FIRST = SMLM_PULSE_TURN - 1,
#else
	/* Seeded fault: a turn that is longer than its time. */
	FIRST = SMLM_PULSE_TURN + 9,
#endif
	NO_TIME = 0xffff
};

static_assert(SMLM_PULSE_TURN + SMLM_PULSE_TIMES <= SMLM_RP2_TURN_STANDS_US / 4,
    "a turn that is far from too old");

/* The flag of the pulse's end, which does not interrupt. */
enum { PLAYED_FLAG = 4 };

/*
 * The program.  The listener's word has the times asked for in its low bits and the count
 * at the first look, one ahead, above; the player's is the pulse in microseconds.  X is
 * then the listener's count of looks and Y that of the entries to come, and X the
 * player's microseconds to come.
 *
 * From its word each takes four cycles to where the turn begins: the listener to LOW_ON,
 * which gives a pad that the pulse pulls low four more to fall before the first look; the
 * player to PLAY, or to PLAYED where there is no pulse.  Where no time was asked for the
 * listener goes to DONE, a cycle later, and only awaits the player there.
 */
enum {
	LISTEN = 0, LOW = 5, LOW_ON = 6, ROSE = 8, HIGH_NEXT = 11, HIGH = 13,
	LOW_NEXT = 17, HIGH_ON = 19, TIME_UP = 20, DONE = 22, END = 23,
	PLAYER = 24, PLAY = 27, PLAYED = 28, WORDS = 30
};
enum { ASKED_BITS = 8 };
static_assert(SMLM_PULSE_TIMES < 1 << ASKED_BITS, "the times of a listener's word");
static const uint16_t program[] = {
	[LISTEN] = PULL,
	OUT(Y, ASKED_BITS),
	OUT(X, 32 - ASKED_BITS),
#ifndef SMLM_RP2_SEED_EARLY_LOOK
	JUMP_Y_DOWN(LOW_ON),
#else
	/* Seeded fault: a look before the pad can have fallen. */
	JUMP_Y_DOWN(LOW),
#endif
	JUMP(DONE),
	[LOW] = JUMP_HIGH(ROSE),
	[LOW_ON] = JUMP_X_DOWN(LOW) | TAKING(STEADY),
	JUMP(TIME_UP),
	[ROSE] = IN(X, 16),
	JUMP_Y_DOWN(HIGH_NEXT),
	JUMP(DONE),
	[HIGH_NEXT] = JUMP_X_DOWN(HIGH) | TAKING(CHANGED),
	JUMP(TIME_UP),
	[HIGH] = JUMP_HIGH(HIGH_ON),
	IN(X, 16),
	JUMP_Y_DOWN(LOW_NEXT),
	JUMP(DONE),
	[LOW_NEXT] = JUMP_X_DOWN(LOW) | TAKING(CHANGED),
	JUMP(TIME_UP),
	[HIGH_ON] = JUMP_X_DOWN(HIGH) | TAKING(STEADY),
	/* X went below 0, so it is the mark. */
#ifndef SMLM_RP2_SEED_NOT_FILLED
	[TIME_UP] = IN(X, 16),
#else
	/* Seeded fault: the entries of the times that did not come are left out. */
	[TIME_UP] = JUMP(DONE),
#endif
	/* As far apart as the looks, so that the channel has as long for each. */
	JUMP_Y_DOWN(TIME_UP) | TAKING(STEADY),
	[DONE] = AWAIT_FLAG(PLAYED_FLAG),
	[END] = RAISE(RECORDER_END_FLAG),
	[PLAYER] = PULL,
	OUT(X, 32),
	JUMP_X_NONE(PLAYED) | TAKING(2),
	/* A microsecond more than was asked for, so that a slow edge makes none less. */
	[PLAY] = JUMP_X_DOWN(PLAY) | SIDE(1u) | TAKING(PULSE),
	[PLAYED] = RAISE(PLAYED_FLAG) | SIDE(0u),
	JUMP(PLAYER),
};
static_assert(sizeof(program) == WORDS * sizeof(program[0]) && WORDS <= PLACES,
    "the program's words");

smlm_ready_t smlm_rp2_recorder_ready[SMLM_RP2_PULSE_LINES];

/*
 * The two pads of a line are in its state as the block's two machines take them: in the
 * place of the part what both of them have of the line, the pad that is listened to
 * among it, and in the other's the pad that is played on.
 */
void
smlm_rp2_recorder_attach(smlm_pulse_line_t *line)
{
	const uint32_t heard =
	    smlm_number_of(smlm_board.devices[line->client.part].state);
	const uint32_t played =
	    smlm_number_of(smlm_board.devices[line->played].state);
	const bool pulls = played == heard;

	/* Once for every line and every engine: a turn leaves the block fit for the next. */
#ifndef SMLM_RP2_SEED_SET_UP_AGAIN
	if (!recorder_block_is_set_up())
#else
	/* Seeded fault: each line begins the block anew. */
	if (true)
#endif
		recorder_block_set_up(program, WORDS, CYCLES, LISTEN, PLAYER);
	recorder_block_rest(heard, false);
	if (!pulls)
		recorder_block_rest(played, true);
#ifndef SMLM_RP2_SEED_DRIVES_HIGH
	/* The level stays low: the pulse on a line's own pad moves the direction alone. */
	recorder_block_give(played, SET(PINS, 0), SET(DIRECTIONS, pulls ? 0 : 1));
#else
	/* Seeded fault: a pad that is let go and that the pulse then drives high. */
	recorder_block_give(played, SET(PINS, pulls ? 1 : 0),
	    SET(DIRECTIONS, pulls ? 0 : 1));
#endif
#ifndef SMLM_RP2_SEED_TRIGGER_RECORDED
	line->client.part = recorder_block_line(heard, pulls, END, LISTEN);
#else
	/* Seeded fault: the pad that the pulse is played on. */
	line->client.part = recorder_block_line(played, pulls, END, LISTEN);
#endif
	line->played = recorder_block_side(played);
}

static void
recorder_start(smlm_bus_t *unit, const smlm_bus_client_t *client)
{
	const smlm_pulse_line_t *const line = (const smlm_pulse_line_t *)client;
	const uint32_t asked = smlm_pulse_asked(client);

	(void)unit;
	smlm_rp2_turn_begins(SMLM_RP2_TURN_PULSES);
	recorder_block_take(client->part, line->played);
	recorder_block_hand(RECORDER_PLAYER, smlm_pulse_length(client));
	recorder_block_hand(RECORDER_LISTENER, (FIRST + 1) << ASKED_BITS | asked);
	recorder_block_carry(client->bytes, asked);
	recorder_block_run();
}

static const smlm_bus_driver_t driver = { .start = recorder_start,
	.abort = smlm_bus_no_abort, .alarm = smlm_bus_no_alarm,
	.lock = smlm_rp2_unit_lock, .unlock = smlm_rp2_unit_unlock };

smlm_bus_t smlm_rp2_recorder_unit = SMLM_BUS_UNTIMED(&driver);

/*
 * The counts of the looks that found a change become the times between them; how many
 * there are.
 */
static uint32_t
lengths(uint16_t *times, uint32_t asked)
{
	uint16_t before = (uint16_t)FIRST;
	uint32_t count = 0;

	for (; count < asked && times[count] != NO_TIME; count++) {
		const uint16_t at = times[count];

		times[count] = before - at;
		before = at;
	}
#ifdef SMLM_RP2_SEED_COUNT_ASKED
	/* Seeded fault: the times that were asked for, and not those that came. */
	count = asked;
#endif
	return (count);
}

/*
 * The end of the turn.  An interrupt that stayed pending behind its turn is none.  Once
 * nothing of the turn is at work the report may start the next.
 */
void
smlm_rp2_recorder_irq(void)
{
	const smlm_bus_client_t *const client = smlm_rp2_recorder_unit.first;
	uint32_t times;

#ifdef SMLM_RP2_SEED_TURN_NEVER_REPORTS
	/* Seeded fault: a turn that has no end. */
	recorder_block_stop();
	return;
#endif
#ifndef SMLM_RP2_SEED_ANY_END
	if (!recorder_block_ended())
		return;
#else
	/* Seeded fault: any interrupt taken for an end, one that stayed pending too. */
#endif
#ifndef SMLM_RP2_SEED_EARLY_REPORT
	/* The listener has handed over the last entry, which may be on its way. */
	while (recorder_block_carries())
		continue;
#endif
#ifndef SMLM_RP2_SEED_LEFT_RUNNING
	recorder_block_stop();
#endif
	smlm_rp2_turn_ends(SMLM_RP2_TURN_PULSES);
	times = lengths((uint16_t *)(void *)client->bytes, smlm_pulse_asked(client));
#ifndef SMLM_RP2_SEED_STALL_UNSEEN
	if (recorder_block_stood_still())
		times = SMLM_PULSE_LOST;
#else
	/* Seeded fault: times that a full queue held up, handed on as good ones. */
	(void)recorder_block_stood_still();
#endif
	smlm_pulse_report(&smlm_rp2_recorder_unit, times);
	smlm_rp2_doorbell_ring();
}
