/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The instructions of a programmable I/O block's state machines, of which the port's
 * programs need these, each a word of the chip's encoding.
 *
 * The datasheet gives the encoding and what each does (3.4).  A place is a word's in
 * the block's memory, which holds PLACES of them.
 */

#ifndef SMLM_RP2_STATE_MACHINE_H
#define	SMLM_RP2_STATE_MACHINE_H

enum { PLACES = 32 };

/* Where bits come from or go to; SHIFT_IN is the register that is shifted into. */
enum { PINS = 0, X = 1, Y = 2, DIRECTIONS = 4, SHIFT_IN = 6, SHIFT_OUT = 7 };

#define	JUMP(place)		(place)
#define	JUMP_X_NONE(place)	(1u << 5 | (place))
#define	JUMP_X_DOWN(place)	(2u << 5 | (place))
#define	JUMP_Y_DOWN(place)	(4u << 5 | (place))
#define	JUMP_HIGH(place)	(6u << 5 | (place))
/* Until the flag is raised, and lowers it. */
#define	AWAIT_FLAG(flag)	(1u << 13 | 1u << 7 | 2u << 5 | (flag))
#define	IN(from, bits)		(2u << 13 | (from) << 5 | (bits))
#define	OUT(to, bits)		(3u << 13 | (to) << 5 | (bits) % 32u)
#define	PULL			(4u << 13 | 1u << 7 | 1u << 5)
#define	MOVE(to, from)		(5u << 13 | (to) << 5 | (from))
#define	RAISE(flag)		(6u << 13 | (flag))
#define	RAISE_OWN		(6u << 13 | 1u << 4)
#define	SET(to, value)		(7u << 13 | (to) << 5 | (value))

/* The cycles that an instruction takes, itself among them. */
#define	TAKING(cycles)		(((cycles) - 1u) << 8)

/* The level of the one side pin of a machine that has one, which leaves 16 cycles. */
#define	SIDE(level)		((level) << 12)

#endif /* !SMLM_RP2_STATE_MACHINE_H */
