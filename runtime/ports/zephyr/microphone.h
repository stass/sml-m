/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The microphone of a board (microphone.c) and its entry in the board's table, whose name
 * on every board is MICROPHONE.  The board's board.h states its pads, its loudness of one
 * step and how long it settles.
 */

#ifndef SMLM_ZEPHYR_MICROPHONE_H
#define	SMLM_ZEPHYR_MICROPHONE_H

#include "board.h"
#include "samples_input.h"

extern const smlm_samples_source_t	smlm_zephyr_microphone_source;
extern smlm_ready_t			smlm_zephyr_microphone_ready;

/* The unit of a microphone that the chip's converter hears: its pad, and every input. */
#define	SMLM_ZEPHYR_MICROPHONE_UNIT					\
	{ .pins = (const uint16_t[]){					\
	    SMLM_ZEPHYR_ANALOG_PAD_OF(SMLM_ZEPHYR_MICROPHONE_INPUT),	\
	    SMLM_ZEPHYR_FIRST_ANALOG + 0, SMLM_ZEPHYR_FIRST_ANALOG + 1,	\
	    SMLM_ZEPHYR_FIRST_ANALOG + 2, SMLM_ZEPHYR_FIRST_ANALOG + 3,	\
	    SMLM_ZEPHYR_FIRST_ANALOG + 4, SMLM_ZEPHYR_FIRST_ANALOG + 5,	\
	    SMLM_ZEPHYR_FIRST_ANALOG + 6, SMLM_ZEPHYR_FIRST_ANALOG + 7 },	\
	    .pin_count = 1 + SMLM_ZEPHYR_ANALOG_INPUTS }
#define	SMLM_ZEPHYR_MICROPHONE_ENTRY(in)				\
	SMLM_SAMPLES_INPUT_ENTRY((in), "MICROPHONE",			\
	    &smlm_zephyr_microphone_source, &smlm_zephyr_microphone_ready),

#endif /* !SMLM_ZEPHYR_MICROPHONE_H */
