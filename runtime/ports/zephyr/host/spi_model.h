/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The controller of an SPI bus and its wire (spi_wire.h) as a test plays them, behind the
 * functions of the controller's maker that the port's glue calls.  A transfer goes on by a
 * byte at a time, and the handler runs, when the test says so and never by itself.  A use
 * of the controller that its maker's document forbids ends the test.
 *
 * The time, the lock and the handler are spi_model.c's for every chip; each controller's
 * registers are a model of its own, spim_model.c of Nordic's and esp32s3_spi_model.c.
 */

#ifndef SMLM_SPI_MODEL_H
#define	SMLM_SPI_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "spi_wire.h"

/* A chip behind its reset, with parts at the wire whose selects are these pads. */
void		spi_model_reset(smlm_spi_wire_t *wire, const uint32_t selects[]);

/* The handler runs if something asks for it; false where nothing does. */
bool		spi_model_interrupt(void);

/* The time goes on, in nanoseconds. */
void		spi_model_pass(uint64_t ns);

/*
 * From here on each look at the clock lets the wire, the handler or else the time go on.
 * Looped, the bus's data in has what its data out has, and not what a part answers.
 */
void		spi_model_runs(bool looped);

/* What the test may look at. */
typedef struct spi_told {
	bool		busy;		/* the handler is asked for, or the controller on */
	uint32_t	interrupts;	/* that the handler took */
	const uint8_t	*sent_from;
	const uint8_t	*received_into;
	bool		claimed;	/* the three pads are as the controller needs them */
	uint32_t	latency;	/* who has asked for constant latency */
} spi_told_t;
spi_told_t	spi_model_told(void);

/* ---- what each controller's model has for the test ---- */

/* The fastest clock that it makes and that is not above rate, in hertz. */
uint32_t	spi_model_clock(uint32_t rate);

/* The next byte of the transfer on the wire goes; false where none does. */
bool		spi_model_byte(void);

/*
 * The transfer ends short, or its end that is told already is of one: before its next byte
 * or, on a controller whose clock goes on to the count, with bytes of it lost.  False where
 * there is no transfer.
 */
bool		spi_model_cut(void);

/* ---- between spi_model.c and a controller's model ---- */

typedef struct spi_model {
	smlm_spi_wire_t	*wire;
	const uint32_t	*selects;
	uint64_t	 now;		/* in nanoseconds */
	uint64_t	 free;		/* the end of the last clock */
	void		(*isr)(void);
	bool		 allowed;	/* the interrupt, by the kernel */
	bool		 pended;	/* asked for by the kernel */
	bool		 masked, inside;
	bool		 runs, looped;
	/*
	 * Null, or the test's own pads: a level is driven on a pad that is no select of the
	 * wire's.  False for a pad that is the controller's.
	 */
	bool		(*other_pad)(uint32_t pin, bool high);
	spi_told_t	 told;
} spi_model_t;
extern spi_model_t	spi_model;

/* Ends the test unless the condition holds. */
void		spi_model_require(bool condition, const char *what);

void		spi_controller_reset(void);
bool		spi_controller_asks(void);	/* for the handler */
bool		spi_controller_is_on(void);
void		spi_controller_waited(uint32_t us);	/* the handler held the processor */
void		spi_controller_pad(uint32_t pin, bool high);	/* driven, and no select */

/* Called as the driver rings the doorbell, unless it is null. */
extern void	(*spi_model_rung)(void);

#endif /* !SMLM_SPI_MODEL_H */
