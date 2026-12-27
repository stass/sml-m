/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The wires of two I2C buses and the controllers at them, as a test plays them, behind
 * the functions of fake_twim.h.  A controller does what its registers and tasks say and
 * nothing by itself; its handler runs when one of the functions here returns, or when
 * the lock under which its interrupt came is let go.
 */

#ifndef SMLM_TWIM_MODEL_H
#define	SMLM_TWIM_MODEL_H

#include "fake_twim.h"

/* A part that holds a line of a bus, the data line for so many clocks. */
typedef struct wires {
	bool		clock_held;
	uint32_t	data_held;
	uint32_t	clocks;		/* that the driver gave */
	uint32_t	begins;		/* of transfers */
} wires_t;

extern wires_t	wires[FAKE_BUSES];

/* The first moment again: every register as the chip starts, and nothing held. */
void		twim_model_reset(void);
uint64_t	twim_model_now(void);

/* A transfer is on the wire, or one that was asked to stop. */
bool		twim_model_running(uint32_t bus);

/*
 * The end of the transfer: every byte through, or a stop behind the first arrived of
 * the reply, and before it an error, or none.
 */
void		twim_model_whole(uint32_t bus, const uint8_t *reply);
void		twim_model_break(uint32_t bus, uint32_t error, const uint8_t *reply,
		    uint32_t arrived);

/*
 * The clock goes on to a time, its interrupt as soon as the kernel can have it, or in
 * one leap, at whose end the interrupt comes late.  The time that a handler of an alarm
 * reads is the kernel's: that of the alarm, which can be long past.
 */
void		twim_model_pass(uint64_t until);
void		twim_model_leap(uint64_t until);

#endif /* !SMLM_TWIM_MODEL_H */
