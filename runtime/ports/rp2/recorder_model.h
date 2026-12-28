/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A model of the recorder's part of the RP2040 for tests on a host: the functions of
 * recorder_block.h, in whose place it stands, over two state machines that execute the
 * words of the driver's program cycle by cycle, their queues, a DMA channel, an
 * interrupt, and pads that the block pulls or drives and a test's part plays.
 *
 * The model follows the RP2040's datasheet: stalls and flags (3.2), the instructions
 * (3.4), side-set, the entry that is pushed at a count of bits and the instructions
 * that a machine is handed (3.5).  An instruction or a use that the driver has no need
 * of ends the test.
 */

#ifndef SMLM_RP2_RECORDER_BLOCK_H
#define	SMLM_RP2_RECORDER_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

enum { RECORDER_LISTENER = 0, RECORDER_PLAYER = 1 };
enum { RECORDER_END_FLAG = 0 };

void	recorder_block_rest(uint32_t pad, bool driven);
void	recorder_block_prepare(const uint16_t program[], uint32_t words,
	    uint32_t cycles);
void	recorder_block_listener(uint32_t pad, uint32_t wrap_from, uint32_t wrap_to);
void	recorder_block_player(uint32_t pad, bool directions);
void	recorder_block_give(uint32_t pad);
void	recorder_block_hand(uint32_t machine, uint32_t word);
void	recorder_block_execute(uint32_t machine, uint32_t instruction);
void	recorder_block_carry(uint16_t *room, uint32_t count);
bool	recorder_block_carries(void);
void	recorder_block_run(void);
bool	recorder_block_ended(void);
void	recorder_block_stop(void);
bool	recorder_block_stood_still(void);

enum { RECORDER_MODEL_PADS = 30 };

/* What a pad has done since the turn began, in nanoseconds of that turn. */
typedef struct recorder_pad {
	uint32_t	pulses;		/* how often the block moved it from its rest */
	uint64_t	from;		/* the last of these */
	uint64_t	to;
	bool		shorted;	/* driven high though a part may pull it low */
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
	bool		stays_pending;	/* an end's interrupt, for the next turn */

	uint64_t	now;		/* of the turn, in nanoseconds */
	uint32_t	interrupts;	/* handlers run since the reset */
	uint32_t	fullest;	/* the most entries that the listener's queue held */
	recorder_pad_t	pads[RECORDER_MODEL_PADS];
} recorder_model_t;

extern recorder_model_t	recorder_model;

/* The chip as after a reset, with a channel that is quick and parts that do nothing. */
void	recorder_model_reset(void);

/* Time goes on by so much, handlers and all. */
void	recorder_model_pass(uint64_t ns);

/* Whether nothing of a turn is at work, waits, or can interrupt. */
bool	recorder_model_settled(void);

/*
 * Whether the pad is at rest: let go with its pull-up on, or driven low, as stated.
 */
bool	recorder_model_rests(uint32_t pad, bool driven);

/* The recorder's handler, which a test has, as a firmware does. */
void	smlm_rp2_recorder_irq(void);

#endif /* !SMLM_RP2_RECORDER_BLOCK_H */
