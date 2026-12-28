/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the test of timed pulses (test_pulse_board.c) needs of the chip and of the radio
 * beside it (firmware/pulse), under the runtime's compiler and Zephyr's both.  A pad is
 * its port's number times 32 and its place in the port.
 */

#ifndef SMLM_ZEPHYR_TEST_PULSE_PAD_H
#define	SMLM_ZEPHYR_TEST_PULSE_PAD_H

#include <stdbool.h>
#include <stdint.h>

#define	SMLM_TEST_NO_PAD	UINT32_MAX

/* The clock of every time here, 16 MHz. */
enum { SMLM_TEST_STEPS = 16 };

/* Takes the chip's blocks and waits for the crystal, once. */
void	smlm_test_pulse_ready(void);

/* The time of that clock. */
uint32_t	smlm_test_steps(void);

/* The test's cases that nobody may interrupt. */
uint32_t	smlm_test_mask(void);
void		smlm_test_unmask(uint32_t before);

/*
 * A pad that is pulled low or let go and never driven high, with its pull-up and its
 * input on, let go at first; and one that is driven, low at first, whose pull-down holds
 * it where a watch keeps the program from driving it.
 */
void	smlm_test_open_pad(uint32_t pad);
void	smlm_test_driven_pad(uint32_t pad);
void	smlm_test_pull(uint32_t pad, bool low);
bool	smlm_test_pad_high(uint32_t pad);

/* The watch of a pad: how many changes a GPIOTE channel saw, which a timer counts. */
void		smlm_test_watch_begin(uint32_t pad);
uint32_t	smlm_test_watch_changes(void);
void		smlm_test_watch_end(void);

/*
 * The recorder that takes no interrupt: an SPI controller, whose data in writes a sample
 * of a pad for each clock.  Its data out can play the same bytes, before what is read is
 * written over them, on that pad or another; a pad may be left out.  The clock is 16 MHz
 * by the divisor.
 */
typedef struct smlm_test_sampler {
	uint32_t	*samples;
	uint32_t	bytes;
	uint32_t	divisor;
	uint32_t	out;
	uint32_t	in;
	uint32_t	clock;
} smlm_test_sampler_t;

void	smlm_test_sampler_on(const smlm_test_sampler_t *sampler);
void	smlm_test_sampler_start(void);

/* The same, and returns 16 microseconds later, when samples are being taken. */
void	smlm_test_sampler_lead(void);
bool	smlm_test_sampler_done(void);
void	smlm_test_sampler_off(void);

/*
 * As many turns of a sampler as asked, each begun by the chip at the end of the one
 * before.  Answers the steps from the first one's end to the last one's, or 0 where a turn
 * did not end.
 */
uint32_t	smlm_test_sampler_chain(const smlm_test_sampler_t *sampler, uint32_t turns);

/*
 * A wave that a PWM unit plays on a pad: stretches of whole microseconds, low and high by
 * turns, of 3 microseconds at least for the two of a pair.  It ends high.
 */
typedef struct smlm_test_pair {
	uint16_t	low;
	uint16_t	high;
} smlm_test_pair_t;

enum { SMLM_TEST_MOST_PAIRS = 64 };

void	smlm_test_wave_on(uint32_t pad, const smlm_test_pair_t *pairs, uint32_t count);

/*
 * One pulse of the same unit, low or high, in whole steps of 2 microseconds and no
 * shorter than asked.
 */
void	smlm_test_pulse_on(uint32_t pad, uint32_t pulse, bool high);

void	smlm_test_wave_start(void);
void	smlm_test_wave_off(void);

/*
 * The recorder that takes an interrupt for each change, over the watch: a timer takes the
 * time of a change, and its handler keeps it before the next.  above has the handler
 * before all others, the radio's among them; else it is behind them, as a driver's of
 * Zephyr.  What was seen by the watch and not by the handler is lost.
 */
typedef struct smlm_test_captures {
	uint32_t	interrupts;
	uint32_t	longest;	/* steps from an entry to its end */
} smlm_test_captures_t;

void			smlm_test_captures_begin(uint32_t pad, uint32_t *at, uint32_t room,
			    bool above);
smlm_test_captures_t	smlm_test_captures_end(void);

/*
 * The radio, which advertises for as long as nobody is connected and takes one
 * connection.  sent counts in hardware how often it went to send.
 */
typedef struct smlm_test_radio {
	uint32_t	interval;	/* microseconds; 0 with no connection */
	uint32_t	ends;		/* the connections that have ended */
} smlm_test_radio_t;

bool			smlm_test_radio_on(void);
smlm_test_radio_t	smlm_test_radio_now(void);
uint32_t		smlm_test_radio_sent(void);

#endif /* !SMLM_ZEPHYR_TEST_PULSE_PAD_H */
