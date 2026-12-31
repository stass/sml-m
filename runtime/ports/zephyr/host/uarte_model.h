/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A model of Nordic's serial controller with its two timers, by the chip's manual, for
 * the test of the port's line.  Its time goes by the bytes of the wire.
 *
 * A byte that arrives is counted at once and written a byte's time later, or in front of
 * the next.  A damaged one is told and never written, and counted or not as the test
 * says, since the manual does not.  Behind a stop the receiver still takes bytes for the
 * time of four, holds up to four of them, and counts all but the first of these only
 * as it is emptied.  Of a transfer that is stopped the byte on the wire still leaves.
 */

#ifndef SMLM_UARTE_MODEL_H
#define	SMLM_UARTE_MODEL_H

#include <stdbool.h>
#include <stdint.h>

/*
 * The emptying of a receiver that has stopped takes the time of a byte from here on, in
 * which a thread runs, and no longer none.
 */
void	uarte_model_empties_late(void);

/* The controller off, no pad its own, and nothing on its way. */
void	uarte_model_reset(bool counts_damaged);

/* A byte arrives, or a damaged one; and nothing does for the time of some bytes. */
void	uarte_model_arrive(uint8_t byte);
void	uarte_model_damage(void);

/* A byte arrives in the moment in which a silence is told. */
void	uarte_model_arrive_as_silent(uint8_t byte);

/* A word of a stop that nobody asked for, which some of these chips say. */
void	uarte_model_say_stopped(void);
void	uarte_model_pass(uint32_t bytes);

/* The next byte of the transfer leaves: false where none is out. */
bool	uarte_model_leave(uint8_t *byte);

/* The handler is kept out, as another interrupt does, or let in. */
void	uarte_model_mask(bool masked);

/*
 * What the wire does while the handler works, once: as the interrupts are masked or let
 * in by it for the turn-th time, from 1.
 */
void	uarte_model_amid(void (*happens)(void), uint32_t turn);

/* What the controller is at; one that was told to stop receives no more. */
bool	uarte_model_on(void);
bool	uarte_model_receives(void);
uint32_t	uarte_model_baud(void);
uint32_t	uarte_model_interrupts(void);

/* The pads: that of each half, or 42; and whether a pad drives the wire, or is pulled. */
uint32_t	uarte_model_pad(bool receives);
bool	uarte_model_drives(uint32_t pad);
bool	uarte_model_pulled_up(uint32_t pad);

#endif /* !SMLM_UARTE_MODEL_H */
