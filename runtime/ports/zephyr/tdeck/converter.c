/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The registers of the microphones' converter, an ES7210, written by the two lines of the bus
 * inside the board, at the pace at which the keyboard's side of it runs.
 *
 * A program uses the same two lines for the keyboard, by the chip's controller.  So they are
 * moved here only while no program runs, and each writing leaves them as the controller finds
 * them between two exchanges.  A converter that does not answer is left as it is, and sends
 * zeros or nothing.
 */

#include "board.h"
#include "smlm_zephyr.h"

enum {
	RESET = 0x00, CLOCKS_OFF = 0x01, MAIN_CLOCK = 0x02,
	OVERSAMPLING = 0x07, START_TIME = 0x09, POWER_TIME = 0x0a, FORM = 0x11, PLACES = 0x12,
	FILTER_34_SLOW = 0x20, FILTER_34_FAST = 0x21, FILTER_12_SLOW = 0x22,
	FILTER_12_FAST = 0x23, ANALOG = 0x40, SUPPLY_12 = 0x41, SUPPLY_34 = 0x42, GAIN = 0x43,
	BIAS = 0x47, OFF_12 = 0x4b, OFF_34 = 0x4c
};

/* Two inputs have a supply, a reference and a clock in common, and the other two are off. */
enum { IS_OF_34 = SMLM_ZEPHYR_MICROPHONE_PLACE % 2 };
enum { ALL_ON = 0, ALL_OFF = 0xff, NO_CLOCK_34 = 0x14, NO_CLOCK_12 = 0x0a,
	NO_CLOCK_MADE = 0x20 };
/* The inputs in the order of their places. */
static const uint8_t input_at[] = { 0, 2, 1, 3 };

typedef struct written {
	uint8_t	address, value;
} written_t;

/* A line keeps its level for 2.5 microseconds at the least, and the clock for two of these. */
static void
wait(void)
{
	const uint64_t until = smlm_zephyr_now() + smlm_zephyr_tick_hz / 400000 + 2;

	while (smlm_zephyr_now() < until)
		continue;
}

static void
set(uint32_t line, bool high)
{
	if (high)
		smlm_zephyr_pin_claim(line, false, false);
	else
		smlm_zephyr_pin_drive(line, false);
	wait();
}

static void
set_data(bool high)
{
	set(SMLM_TDECK_INTERNAL_DATA, high);
}

static void
set_clock(bool high)
{
	set(SMLM_TDECK_INTERNAL_CLOCK, high);
}

/* One bit, which the data's line has while the clock's is high. */
static void
send_bit(bool high)
{
	set_data(high);
	set_clock(true);
	wait();
	set_clock(false);
}

/* Eight bits, and whether the part pulls the ninth down. */
static bool
send_byte(uint8_t byte)
{
	bool is_taken;

	for (uint32_t bit = 8; bit-- > 0;)
		send_bit((byte >> bit & 1) != 0);
	set_data(true);
	set_clock(true);
	is_taken = !smlm_zephyr_pin_high(SMLM_TDECK_INTERNAL_DATA);
	wait();
	set_clock(false);
	return (is_taken);
}

/* A part that still sends a byte of an exchange that a reset cut off comes to its end. */
static void
free_lines(void)
{
	enum { BITS_OF_A_BYTE = 9 };

	set_data(true);
	set_clock(true);
	for (uint32_t i = 0; i < BITS_OF_A_BYTE &&
	    !smlm_zephyr_pin_high(SMLM_TDECK_INTERNAL_DATA); i++) {
		set_clock(false);
		wait();
		set_clock(true);
		wait();
	}
}

static bool
write_register(written_t to)
{
	bool is_taken;

	set_data(false);
	wait();
	set_clock(false);
	is_taken = send_byte(SMLM_TDECK_CONVERTER << 1) && send_byte(to.address) &&
	    send_byte(to.value);
	set_data(false);
	set_clock(true);
	wait();
	set_data(true);
	wait();
	return (is_taken);
}

static bool
write_all(const written_t registers[], uint32_t count)
{
	for (uint32_t i = 0; i < count; i++)
		if (!write_register(registers[i]))
			return (false);
	return (true);
}

/* Every register as a supply that comes up leaves it, by which all that is analog is off. */
static const written_t reset[] = { { RESET, 0xff }, { RESET, 0x32 } };

void
smlm_tdeck_converter_off(void)
{
	free_lines();
	(void)write_all(reset, sizeof(reset) / sizeof(reset[0]));
}

/*
 * The converter takes its clocks from outside, 256 of them for a sample, which it doubles.  Its
 * own filter takes the level at which an input rests from every sample.
 */
void
smlm_zephyr_microphone_wake(void)
{
	static const written_t form[] = {
		{ CLOCKS_OFF, NO_CLOCK_MADE | (IS_OF_34 ? NO_CLOCK_12 : NO_CLOCK_34) },
		{ START_TIME, 0x30 }, { POWER_TIME, 0x30 },
		{ FILTER_12_FAST, 0x2a }, { FILTER_12_SLOW, 0x0a },
		{ FILTER_34_FAST, 0x2a }, { FILTER_34_SLOW, 0x0a },
		{ FORM, 0x60 },		/* 16 bits by I2S */
		{ PLACES, 0x02 },	/* all four on the first of its two outputs */
		{ ANALOG, 0x43 },	/* on, for a supply of 3.3 V */
		{ SUPPLY_12, 0x70 }, { SUPPLY_34, 0x70 },	/* 2.87 V for the microphones */
		{ OVERSAMPLING, 0x20 }, { MAIN_CLOCK, 0xc1 },
	};
	const uint8_t input = input_at[SMLM_ZEPHYR_MICROPHONE_PLACE];
	const written_t one[] = {
		{ (uint8_t)(GAIN + input), 0x10 | 10 },		/* heard, by 30 decibels */
		{ (uint8_t)(BIAS + input), 0x08 },
		{ OFF_12, IS_OF_34 ? ALL_OFF : ALL_ON },
		{ OFF_34, IS_OF_34 ? ALL_ON : ALL_OFF },
		{ RESET, 0x71 }, { RESET, 0x41 },		/* and it starts */
	};

	free_lines();
	(void)(write_all(reset, sizeof(reset) / sizeof(reset[0])) &&
	    write_all(form, sizeof(form) / sizeof(form[0])) &&
	    write_all(one, sizeof(one) / sizeof(one[0])));
	smlm_zephyr_i2c_claim(0, SMLM_TDECK_INTERNAL_DATA, SMLM_TDECK_INTERNAL_CLOCK);
}
