/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The recorder of timed pulses (recorder.h) over its part of the chip
 * (recorder_block.h).
 *
 * Two state machines start on one cycle.  The player plays the pulse and raises a flag
 * between the two.  The listener looks at the pad once in each microsecond, on
 * whatever path of its program, and counts these looks down; where the level has
 * changed, it hands over the count.  So a time is a difference of two counts, which
 * nothing adds up, and the last look is the end of the turn, whenever a handler runs.
 *
 * The listener hands over an entry for each time that was asked for, in every turn: at
 * the last look a mark that is no time for each that did not come.  So the DMA channel
 * ends by its own count, whatever the wire did, and no transfer is ever broken off.
 * Where the channel does not empty the queue in time, the listener stands still, and
 * the block keeps note of it: that turn is lost.
 */

#include "recorder.h"
#include "recorder_block.h"
#include "state_machine.h"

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
	FIRST = SMLM_RP2_TURN_US - 1,
#else
	/* Seeded fault: a turn that is longer than its time. */
	FIRST = SMLM_RP2_TURN_US + 9,
#endif
	NO_TIME = 0xffff
};

/* The flag of the pulse's end, which does not interrupt. */
enum { PLAYED_FLAG = 4 };

/*
 * The program.  X is the listener's count of looks and Y that of the entries to come;
 * X is the player's microseconds to come.  The listener starts at LOW_ON, which gives
 * a pad that the pulse pulls low four cycles to fall before the first look, or at DONE
 * where no time was asked for; the player at PLAY, or at PLAYED where there is no pulse.
 */
enum {
	LOW = 0, LOW_ON = 1, ROSE = 3, HIGH_NEXT = 6, HIGH = 8, LOW_NEXT = 12,
	HIGH_ON = 14, TIME_UP = 15, DONE = 17, END = 18, PLAY = 19, PLAYED = 20,
	HALT = 21
};
static const uint16_t program[] = {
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
	/* A microsecond more than was asked for, so that a slow edge makes none less. */
	[PLAY] = JUMP_X_DOWN(PLAY) | SIDE(1u) | TAKING(PULSE),
	[PLAYED] = RAISE(PLAYED_FLAG) | SIDE(0u),
	[HALT] = JUMP(HALT) | SIDE(0u),
};
static_assert(sizeof(program) == (HALT + 1) * sizeof(program[0]) && HALT < PLACES,
    "the program's last place");

static smlm_rp2_turn_t under_way;

void
smlm_rp2_recorder_configure(smlm_rp2_line_t line)
{
	recorder_block_rest(line.heard, false);
	if (line.played != line.heard)
		recorder_block_rest(line.played, true);
}

/* A register of a machine that does not run yet. */
static void
load(uint32_t machine, uint32_t place, uint32_t value)
{
	recorder_block_hand(machine, value);
	recorder_block_execute(machine, PULL);
	recorder_block_execute(machine, OUT(place, 32));
}

/*
 * The player holds its pad at rest before the pad is the block's.  Each instruction
 * that is executed for it has its side pin at rest too.
 */
static void
prepare_player(const smlm_rp2_turn_t *turn)
{
	const uint32_t pad = turn->line.played;
	const bool pulls = pad == turn->line.heard;

	recorder_block_player(pad, pulls);
	recorder_block_execute(RECORDER_PLAYER, SET(PINS, 0));
	recorder_block_execute(RECORDER_PLAYER, SET(DIRECTIONS, pulls ? 0 : 1));
	recorder_block_give(pad);
	load(RECORDER_PLAYER, X, turn->pulse_us);
	recorder_block_execute(RECORDER_PLAYER,
	    JUMP(turn->pulse_us > 0 ? PLAY : PLAYED));
}

static void
prepare_listener(const smlm_rp2_turn_t *turn)
{
#ifndef SMLM_RP2_SEED_TRIGGER_RECORDED
	recorder_block_listener(turn->line.heard, END, DONE);
#else
	/* Seeded fault: the pad that the pulse is played on. */
	recorder_block_listener(turn->line.played, END, DONE);
#endif
	if (turn->count == 0) {
		recorder_block_execute(RECORDER_LISTENER, JUMP(DONE));
		return;
	}
	load(RECORDER_LISTENER, Y, turn->count - 1);
#ifndef SMLM_RP2_SEED_EARLY_LOOK
	load(RECORDER_LISTENER, X, FIRST + 1);
	recorder_block_execute(RECORDER_LISTENER, JUMP(LOW_ON));
#else
	/* Seeded fault: a look before the pad can have fallen. */
	load(RECORDER_LISTENER, X, FIRST);
	recorder_block_execute(RECORDER_LISTENER, JUMP(LOW));
#endif
	recorder_block_carry(turn->times, turn->count);
}

void
smlm_rp2_recorder_start(const smlm_rp2_turn_t *turn)
{
	under_way = *turn;
	recorder_block_prepare(program, HALT + 1, CYCLES);
	prepare_player(turn);
	prepare_listener(turn);
	recorder_block_run();
}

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

bool
smlm_rp2_recorder_end(smlm_rp2_reply_t *reply)
{
#ifndef SMLM_RP2_SEED_ANY_END
	if (!recorder_block_ended())
		return (false);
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
#ifndef SMLM_RP2_SEED_STALL_UNSEEN
	reply->lost = recorder_block_stood_still();
#else
	/* Seeded fault: times that a full queue held up, handed on as good ones. */
	reply->lost = false;
#endif
	reply->count = reply->lost ? 0 : lengths(under_way.times, under_way.count);
	return (true);
}
