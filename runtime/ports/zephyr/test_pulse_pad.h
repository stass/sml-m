/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the test of timed pulses (test_pulse_board.c) needs of the chip beside the recorder
 * that it tests: a timer that takes the changes of a pad, a second PWM unit that is the
 * part on the line, and the radio.  Pads are counted as smlm_zephyr.h counts them.
 */

#ifndef SMLM_ZEPHYR_TEST_PULSE_PAD_H
#define	SMLM_ZEPHYR_TEST_PULSE_PAD_H

#include <stdbool.h>
#include <stdint.h>

/* The steps of the timer in a microsecond. */
enum { SMLM_TEST_STEPS = 16 };

/* Has the crystal run, and the timer.  Once, before all below. */
void	smlm_test_pulse_ready(void);

/*
 * Takes the times of a pad's changes from now on, with an interrupt above every other.
 * The end answers how many there were and has at name the first SMLM_TEST_MOST_CHANGES,
 * which stand until the next beginning.
 */
enum { SMLM_TEST_MOST_CHANGES = 96 };
void		smlm_test_watch_begin(uint32_t pad);
uint32_t	smlm_test_watch_end(const uint32_t **at);

/*
 * Has a pad rest low by a pull-down, and a wave or a pulse on it drive it both ways, until
 * it is configured anew.  Low by the program's own drive is not enough: a block that
 * listens to a pad takes that from it.
 */
void	smlm_test_rest_low(uint32_t pad);

/* The pad's level now. */
bool	smlm_test_pad_high(uint32_t pad);

/* One period of a wave: a low time and then a high time, in microseconds. */
typedef struct smlm_test_pair {
	uint16_t	low;
	uint16_t	high;
} smlm_test_pair_t;

/*
 * Has the pad play count periods once, from the trigger's next rise on, with nothing of
 * the processor in between.  The rise's time is there behind the wave.
 */
enum { SMLM_TEST_MOST_PAIRS = 48 };
void		smlm_test_wave_on(uint32_t pad, uint32_t trigger,
		    const smlm_test_pair_t *pairs, uint32_t count);
uint32_t	smlm_test_wave_began(void);
void		smlm_test_wave_off(void);

/* The radio, if the firmware has one, as it advertises or has a connection. */
typedef struct smlm_test_radio {
	uint32_t	interval;	/* microseconds; 0 with no connection */
	uint32_t	ends;		/* the connections that have ended */
} smlm_test_radio_t;

bool			smlm_test_radio_on(void);
smlm_test_radio_t	smlm_test_radio_now(void);
uint32_t		smlm_test_radio_sent(void);

#endif /* !SMLM_ZEPHYR_TEST_PULSE_PAD_H */
