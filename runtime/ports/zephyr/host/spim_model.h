/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The controller of an SPI bus and its wire (spi_wire.h) as a test plays them, behind the
 * functions of fake_spim.h.  A transfer goes on by a byte at a time, and the handler runs,
 * when the test says so and never by itself.  A use of the controller that its maker's
 * document forbids ends the test.
 */

#ifndef SMLM_SPIM_MODEL_H
#define	SMLM_SPIM_MODEL_H

#include "fake_spim.h"
#include "spi_wire.h"

/* A chip behind its reset, with parts at the wire whose selects are these pads. */
void		spim_model_reset(smlm_spi_wire_t *wire, const uint32_t selects[]);

/* The next byte of the transfer on the wire goes; false where none does. */
bool		spim_model_byte(void);

/*
 * The transfer ends before its next byte, or its end is told with a byte less, as no
 * document says that it can.  False where there is no transfer.
 */
bool		spim_model_cut(void);

/* The handler runs if something asks for it; false where nothing does. */
bool		spim_model_interrupt(void);

/* The time goes on, in nanoseconds. */
void		spim_model_pass(uint64_t ns);

/*
 * From here on each look at the clock lets the wire, the handler or else the time go on.
 * Looped, the bus's data in has what its data out has, and not what a part answers.
 */
void		spim_model_runs(bool looped);

/* What the test may look at. */
typedef struct spim_told {
	bool		busy;		/* the handler is asked for, or the controller on */
	uint32_t	interrupts;	/* that the handler took */
	const uint8_t	*sent_from;
	const uint8_t	*received_into;
	bool		claimed;	/* the three pads are as the controller needs them */
	uint32_t	latency;	/* who has asked for constant latency */
} spim_told_t;
spim_told_t	spim_model_told(void);

#endif /* !SMLM_SPIM_MODEL_H */
