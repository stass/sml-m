/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The wires of two I2C buses, and what the kernel gives their driver, as a test plays
 * them (i2c_model.c), over a model of one chip's controllers, which has the functions of
 * the second half here (twim_model.c).  A controller does what its registers say and
 * nothing by itself; its handler runs when one of the functions here returns, or when the
 * lock under which its interrupt came is let go.
 */

#ifndef SMLM_I2C_MODEL_H
#define	SMLM_I2C_MODEL_H

#include "fake_i2c.h"
#include "i2c_cases.h"

/* The kernel's clock: the rate of Nordic's nRF52, where a test's build states no other. */
#ifndef I2C_MODEL_TICK_HZ
#define	I2C_MODEL_TICK_HZ	32768
#endif
#define	I2C_MODEL_TICKS(us)	(((us) * (uint64_t)I2C_MODEL_TICK_HZ + 999999) / 1000000)

/* A part that holds a line of a bus, the data line for so many clocks. */
typedef struct wires {
	bool		clock_held;
	uint32_t	data_held;
	uint32_t	clocks;		/* that the driver gave */
	uint64_t	moved_at;	/* when the clock line last did */
	uint32_t	begins;		/* of transfers */
} wires_t;

extern wires_t	wires[FAKE_BUSES];

/* The first moment again: every register as the chip starts, and nothing held. */
void		i2c_model_reset(void);
uint64_t	i2c_model_now(void);

/*
 * The clock goes on to a time, its interrupt as soon as the kernel can have it, or in
 * one leap, at whose end the interrupt comes late, and the halves of clocks that were
 * due meanwhile come at once: no other half may be shorter than a slow part follows.
 * The time that a handler of an alarm reads is the kernel's: that of the alarm, which
 * can be long past.
 */
void		i2c_model_pass(uint64_t until);
void		i2c_model_leap(uint64_t until);

/*
 * Unless it is null, each look of a thread at the clock takes a tick of it, behind which
 * this is called: the part, which a test plays while another's code runs.
 */
extern void	(*i2c_model_plays)(void);

/* The alarm of a bus is at most so many ticks away. */
bool		i2c_model_is_due_in(uint32_t bus, uint64_t ticks);

/* A transfer is on the wire, or one that was asked to stop, and it says this there. */
bool		i2c_model_at_work(uint32_t bus, smlm_i2c_wire_t *seen);

/* The controller has the lines of its bus. */
bool		i2c_model_is_on(uint32_t bus);

/* The clock that the last transfer had, in hertz. */
uint32_t	i2c_model_clock(uint32_t bus);

/*
 * The end of the transfer: every byte through; or a failure behind the first arrived of
 * the reply, with the stop that follows it; or a stop that nobody asked for behind those;
 * or a refusal alone, whose stop does not come.
 */
void		i2c_model_whole(uint32_t bus, const uint8_t *reply);
void		i2c_model_break(uint32_t bus, smlm_i2c_end_t how, const uint8_t *reply,
		    uint32_t arrived);
void		i2c_model_stop(uint32_t bus, const uint8_t *reply, uint32_t arrived);
void		i2c_model_refuse(uint32_t bus);

/* An interrupt of the bus's that nobody asked for. */
void		i2c_model_stray(uint32_t bus);

/* ---- between i2c_model.c and the model of the controllers ---- */

/*
 * The lines of the controllers' interrupts, by numbers of the model's own: one is served
 * once it is on, while it is pended or its controller asks.
 */
enum { FAKE_LINES = 3 };

typedef struct fake_line {
	void	(*serve)(uint32_t line);
	bool	on;
	bool	pending;
} fake_line_t;

extern fake_line_t	fake_lines[FAKE_LINES];

void		i2c_model_serve(void);
void		i2c_model_expect(bool condition, const char *what);
/* A clock line moves: its rise is a clock to a part that holds the data line. */
void		i2c_model_clock_moved(uint32_t bus, bool rises);

void		i2c_controllers_reset(void);
bool		i2c_controllers_ask(uint32_t line);

/* Called as the driver rings the doorbell, unless it is null. */
extern void	(*i2c_model_rung)(void);

#endif /* !SMLM_I2C_MODEL_H */
