/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A model of the hardware of the RP2040's I2C bus for tests on a host: the functions
 * of i2c_block.h, in whose place it stands, over a controller with its two queues
 * and its interrupt, an alarm, a clock and a part whose doings a test plays; and over
 * the pads, of which the controller reaches each that selects it.
 */

#ifndef SMLM_RP2_I2C_BLOCK_H
#define	SMLM_RP2_I2C_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "chip.h"
#include "pins.h"
#include "rp2.h"

#define	I2C_BLOCK_DEPTH		16u

bool		i2c_block_high(uint32_t data, uint32_t lines);
void		i2c_block_begin(uint32_t data, uint32_t address, uint32_t hz);
void		i2c_block_end(uint32_t data);
void		i2c_block_attend(uint32_t data);
void		i2c_block_pend(uint32_t data);
bool		i2c_block_room(uint32_t data);
void		i2c_block_send(uint32_t data, uint8_t byte, bool last);
void		i2c_block_ask(uint32_t data, bool restart, bool last);
bool		i2c_block_empty(uint32_t data);
uint32_t	i2c_block_arrived(uint32_t data);
uint8_t		i2c_block_take(uint32_t data);
bool		i2c_block_gave_up(uint32_t data);
bool		i2c_block_unacknowledged(uint32_t data);
bool		i2c_block_stopped(uint32_t data);
void		i2c_block_listen(uint32_t data, bool goes_on, bool more);
void		i2c_block_abort(uint32_t data);
void		i2c_block_clock(uint32_t data, bool low);
void		i2c_block_claim(uint32_t data);
bool		i2c_block_given(uint32_t pad);
void		i2c_block_alarm(uint64_t at);
uint32_t	save_and_disable_interrupts(void);
void		restore_interrupts(uint32_t before);

/* A command as it stands in the controller's queue. */
typedef struct {
	bool	read;
	bool	restart;
	bool	last;
	uint8_t	byte;
} i2c_command_t;

/* What a transfer that the controller gives up ended with. */
typedef enum { I2C_MODEL_UNACKNOWLEDGED, I2C_MODEL_LOST } i2c_loss_t;

/*
 * What a test reads and plays.  A line that a part holds low is low whatever else
 * happens; a held data line is let go of after the count of clocks stated.  The
 * model ends the program where the driver does what the hardware cannot.
 */
typedef struct {
	/* The time of a test and its alarm, which begin behind I2C_MODEL_HELD_US. */
	uint64_t	now;
	uint32_t	data;		/* the pair that was claimed */
	bool		clock_held;
	bool		data_held;
	uint32_t	data_clocks;	/* until the part lets go of data */

	bool		running;	/* out of reset, at a transfer */
	bool		aborting;	/* asked for a stop */
	uint32_t	address;
	uint32_t	hz;		/* of the last transfer that began */
	uint32_t	begins;		/* transfers since the start */
	uint32_t	interrupts;	/* runs of the controller's handler */
	uint32_t	clocks;		/* by the driver's own hand */
	uint64_t	alarm;
} i2c_model_t;

extern i2c_model_t	i2c_model;

/* Who has each pad, which outlasts i2c_model_reset. */
typedef enum : uint8_t {
	I2C_MODEL_NOBODY,
	I2C_MODEL_AN_I2C,	/* the controller that the chip has for the pad */
	I2C_MODEL_ANOTHER	/* a device of another kind */
} i2c_model_user_t;
extern i2c_model_user_t	i2c_model_users[SMLM_CHIP_PADS];

/*
 * Whether what the controller sends now appears on the pad.  The controller hears
 * every such pad too, the OR of them: a pair beside its own, where nothing answers, is
 * high, and hides each 0 that a part sends.
 */
bool	i2c_model_reaches(uint32_t pad);

/* The machine as after a reset: nothing held, nothing asked, the clock at 1. */
void	i2c_model_reset(void);

/* The next command of the queue goes on the wire; false for an empty queue. */
bool	i2c_model_command(i2c_command_t *command);

/* A byte of the reply arrives, and a stop on the wire. */
void	i2c_model_reply(uint8_t byte);
void	i2c_model_stop(void);

/*
 * The last byte and the stop arrive while a handler runs, just behind its finding
 * that the replies are all taken.
 */
void	i2c_model_end_late(uint8_t byte);

/* The controller gives the transfer up, and drops what waits in its queues. */
void	i2c_model_lose(i2c_loss_t loss);

/*
 * For how long the flash was erased and written before a test, with no handler running:
 * the chip's clock and the sum of the spans are both that far on, so that every bound that
 * leaves the sum out on one side alone is off by it.
 */
#define	I2C_MODEL_HELD_US	((uint64_t)100000000)

/* Time comes to at in one leap, or alarm by alarm. */
void	i2c_model_leap(uint64_t at);
void	i2c_model_pass(uint64_t at);

/* Whether neither the controller nor the alarm can interrupt any more. */
bool	i2c_model_quiet(void);

/* Called as the driver rings the doorbell, unless it is null. */
extern void	(*i2c_model_rung)(void);

#endif /* !SMLM_RP2_I2C_BLOCK_H */
