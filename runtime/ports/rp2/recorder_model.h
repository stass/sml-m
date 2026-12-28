/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A model of the recorder's part of the RP2040 for tests on a host: the functions of
 * recorder_block.h, in whose place it stands, over two state machines that execute the
 * words of the driver's program cycle by cycle, their queues, a DMA channel, an
 * interrupt, and pads that the block pulls or drives and a test's part plays.  Its
 * board's table has an entry for each pad, whose place is the pad's number.
 *
 * The model follows the RP2040's datasheet: stalls and flags (3.2), the instructions
 * (3.4), side-set, the entry that is pushed at a count of bits and the words that are
 * shifted out from their low end (3.5).  An instruction or a use that the driver has no need
 * of ends the test.
 */

#ifndef SMLM_RP2_RECORDER_BLOCK_H
#define	SMLM_RP2_RECORDER_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "rp2.h"

enum { RECORDER_LISTENER = 0, RECORDER_PLAYER = 1 };
enum { RECORDER_END_FLAG = 0 };

void	recorder_block_rest(uint32_t pad, bool driven);
bool	recorder_block_is_set_up(void);
void	recorder_block_set_up(const uint16_t program[], uint32_t words,
	    uint32_t cycles, uint32_t listener, uint32_t player);
uint32_t recorder_block_side(uint32_t pad);
void	recorder_block_give(uint32_t pad, uint32_t level, uint32_t direction);
uint32_t recorder_block_line(uint32_t pad, bool directions, uint32_t end,
	    uint32_t beginning);
void	recorder_block_take(uint32_t line, uint32_t side);
void	recorder_block_hand(uint32_t machine, uint32_t word);
void	recorder_block_carry(uint8_t *room, uint32_t count);
bool	recorder_block_carries(void);
void	recorder_block_run(void);
bool	recorder_block_ended(void);
void	recorder_block_stop(void);
bool	recorder_block_stood_still(void);
uint32_t save_and_disable_interrupts(void);
void	restore_interrupts(uint32_t before);

enum { RECORDER_MODEL_PADS = 30 };

/* What a pad has done since the turn began, in nanoseconds of that turn. */
typedef struct recorder_pad {
	uint32_t	pulses;		/* how often the block moved it from its rest */
	uint64_t	from;		/* the last of these */
	uint64_t	to;
	bool		driven_high;	/* a short where a part pulls it low */
} recorder_pad_t;

/*
 * What a test plays and reads.  The part at a pad pulls it low or not at a time of the
 * turn.  The channel begins no transfer sooner than carry_every_ns behind the one
 * before, nor between the two times of its pause, and writes its word carry_ns after
 * taking it from the queue.
 */
typedef struct recorder_model {
	bool		(*part_pulls)(uint32_t pad, uint64_t ns);
	uint64_t	carry_every_ns;
	uint64_t	carry_ns;
	uint64_t	pause_from;
	uint64_t	pause_to;
	uint64_t	handler_ns;	/* the handler's delay behind its interrupt */
	/* Called as a turn begins, before anything of it, and as the doorbell rings. */
	void		(*begins)(void);
	void		(*rings)(void);
	bool		stays_pending;	/* an end's interrupt, for the next turn */

	uint64_t	now;		/* of the turn, in nanoseconds */
	uint64_t	before;		/* the turns before it, since the reset */
	uint32_t	loads;		/* how often the block was set up */
	uint32_t	interrupts;	/* handlers run since the reset */
	uint32_t	fullest;	/* the most entries that the listener's queue held */
	recorder_pad_t	pads[RECORDER_MODEL_PADS];
} recorder_model_t;

extern recorder_model_t	recorder_model;

/* The chip as after a reset, with a channel that is quick and parts that do nothing. */
void	recorder_model_reset(void);

/* Time goes on by so much, handlers and all. */
void	recorder_model_pass(uint64_t ns);

/* Whether the listener has met a full queue, of which the driver is not told yet. */
bool	recorder_model_stood_still(void);

/* Whether nothing of a turn is at work, waits, or can interrupt. */
bool	recorder_model_settled(void);

/*
 * Whether the pad is at rest: let go with its pull-up on, or driven low, as stated.  The
 * block would drive neither high.
 */
bool	recorder_model_rests(uint32_t pad, bool driven);

#endif /* !SMLM_RP2_RECORDER_BLOCK_H */
