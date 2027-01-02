/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The BBC micro:bit V2 under Zephyr: its pads, each a plain pin, but for the time in which
 * a unit makes a wave on it.
 */

#ifndef SMLM_ZEPHYR_MICROBIT_BOARD_H
#define	SMLM_ZEPHYR_MICROBIT_BOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "pwm_counter.h"

/* A pad is its port's number times 32 and its place in the port. */
enum { SMLM_ZEPHYR_PADS = 1 * 32 + 10 };

/*
 * Behind the pads are the counters of waves, of which that of output n is the pin
 * SMLM_ZEPHYR_FIRST_COUNTER + n, and behind those the halves of the serial line.
 */
enum {
	SMLM_ZEPHYR_FIRST_COUNTER = SMLM_ZEPHYR_PADS,
	SMLM_ZEPHYR_PWM_OUTPUTS = 3,
	SMLM_ZEPHYR_FIRST_HALF = SMLM_ZEPHYR_FIRST_COUNTER + SMLM_ZEPHYR_PWM_OUTPUTS
};

/*
 * The speaker: its pad and its unit of waves, a place in the devicetree's list of them, where
 * it has to be a plain number.  A transistor behind the pad switches the loudspeaker, through
 * a capacitor.  It rests where the pad is low, nothing has to wake before a sound, and no
 * level harms it: what the capacitor lets through in the mean is some milliamperes.
 */
#define	SMLM_ZEPHYR_SPEAKER_UNIT	2
enum {
	SMLM_ZEPHYR_SPEAKER_PAD = 0 * 32 + 0,
	SMLM_ZEPHYR_SPEAKER_SILENT_RUNS = 0,
	SMLM_ZEPHYR_SPEAKER_SOFTER = 0,
	SMLM_ZEPHYR_SPEAKER_REST = INT16_MIN
};

/*
 * Behind the two halves are the converter's inputs, of which a contact that measures a
 * voltage has its own.  The microphone has them all, since a converter that runs by itself
 * measures nothing else.
 */
enum {
	SMLM_ZEPHYR_FIRST_ANALOG = SMLM_ZEPHYR_FIRST_HALF + 2,
	SMLM_ZEPHYR_ANALOG_INPUTS = 8,
	SMLM_ZEPHYR_PINS = SMLM_ZEPHYR_FIRST_ANALOG + SMLM_ZEPHYR_ANALOG_INPUTS
};

/*
 * The counter of a pad that makes waves: P0's, P1's, or the one that P2 and the speaker
 * share.  Any other pad has a number that no counter has.
 */
#define	SMLM_ZEPHYR_PWM_OUTPUT_OF(pad)	\
	((pad) == 0 * 32 + 2 ? 0u : (pad) == 0 * 32 + 3 ? 1u :	\
	(pad) == 0 * 32 + 4 || (pad) == SMLM_ZEPHYR_SPEAKER_PAD ?	\
	SMLM_ZEPHYR_SPEAKER_UNIT : SMLM_ZEPHYR_PWM_OUTPUTS)

/*
 * The bus of the board's own sensors, and that of the edge connector, and what an exchange
 * on either sends or brings back at most.
 */
enum { SMLM_ZEPHYR_I2C_BUSES = 2, SMLM_ZEPHYR_I2C_ROOM = 32 };

/* The sensors' bus: its data pad, its clock pad, and the accelerometer's address. */
enum {
	SMLM_ZEPHYR_INTERNAL_DATA = 0 * 32 + 16,
	SMLM_ZEPHYR_INTERNAL_CLOCK = 0 * 32 + 8,
	SMLM_ZEPHYR_ACCELEROMETER = 0x19
};

/* The SPI bus's pads: its clock, its data out and its data in. */
enum {
	SMLM_ZEPHYR_SPI_CLOCK = 0 * 32 + 17,
	SMLM_ZEPHYR_SPI_OUT = 0 * 32 + 13,
	SMLM_ZEPHYR_SPI_IN = 0 * 32 + 1,
};

/* The slowest and the fastest clock of the SPI bus, in hertz, both of which are made. */
enum { SMLM_ZEPHYR_SPI_SLOWEST = 125000, SMLM_ZEPHYR_SPI_FASTEST = 8000000 };

/*
 * Timed pulses: the pad that the recorder's controller toggles, which nothing on the board
 * is wired to and no radio's receiver minds, and which pads it reaches.
 */
#define	SMLM_ZEPHYR_PULSE_CLOCK	(0 * 32 + 27)

static inline bool
smlm_zephyr_pulse_reaches(uint32_t pad)
{
	(void)pad;
	return (true);
}

/*
 * What a call gives the chip's temperature sensor.  A measurement takes 36
 * microseconds as the datasheet has it, which states no most.
 */
enum { SMLM_ZEPHYR_TEMPERATURE_WAIT_US = 45 };

/*
 * The converter: what its greatest count has, the voltage of that count on the scale of
 * volts, and the pad of an input, of which the chip has the first four behind one another
 * and the last four.
 */
enum { SMLM_ZEPHYR_ANALOG_BITS = 12, SMLM_ZEPHYR_ANALOG_FULL_MV = 3600 };
#define	SMLM_ZEPHYR_ANALOG_PAD_OF(input)	\
	((input) < 4 ? 0 * 32 + 2 + (input) : 0 * 32 + 24 + (input))

/*
 * The microphone: the input of the converter that it is on, and the pad that feeds it and
 * the divider it stands in, and lights the red LED beside it.
 *
 * Its loudness of one step follows from the converter's scale and its maker's figure.  The
 * greatest of its 14 bits is a sixteenth of the supply, so at 3.3 V a step is 12.6 microvolts,
 * or -98 decibels of a volt.  At 94 decibels of sound the microphone gives -38.  On a battery
 * of 2.4 V every figure is 3 too high.
 *
 * How many runs the microphone and its capacitor take to settle is a guess, and a large one.
 *
 * The factor is the greatest by which a recording is louder than the converter's counts
 * (voice.h): a voice of 65 decibels has some 36 of them by that, and some 140 in its loudest
 * moments, which come to the full strength of a recording with less than it.
 *
 * The hiss is the converter's own, in its counts, at the most.  One board had 14 of them in a
 * quiet room with half as many conversions to a level.
 */
enum {
	SMLM_ZEPHYR_MICROPHONE_INPUT = 3,
	SMLM_ZEPHYR_MICROPHONE_SUPPLY = 0 * 32 + 20,
	SMLM_ZEPHYR_MICROPHONE_BITS = 14,
	SMLM_ZEPHYR_MICROPHONE_LEAST = -98 + 94 + 38,
	SMLM_ZEPHYR_MICROPHONE_SETTLING = 4,
	SMLM_ZEPHYR_MICROPHONE_FACTOR = 384,
	SMLM_ZEPHYR_MICROPHONE_HISS = 16
};

/* What the thread that measures takes of the memory of a program that has it. */
enum { SMLM_ZEPHYR_TEMPERATURE_PLACE = 1024 };

/* No pad is a PWM channel's for good, and none lights an LED by itself. */
static inline bool
smlm_zephyr_has_channel(uint32_t pad)
{
	(void)pad;
	return (false);
}

static inline bool
smlm_zephyr_lit_low(uint32_t pad)
{
	(void)pad;
	return (false);
}

#endif /* !SMLM_ZEPHYR_MICROBIT_BOARD_H */
