/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's temperature through the board's table, on the board (port_test.h).  How
 * true a reading is takes a thermometer beside the chip: here it is recorded, and
 * held to what a board on a desk can have.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "board.h"
#include "port_test.h"
#include "pwm.h"
#include "smlm_zephyr.h"
#include "temperature.h"
#include "test_costs.h"
#include "test_pad.h"
#include "test_thermometer.h"
#include "test_to_end.h"

enum {
	/*
	 * A room of 10 to 40 degrees, the sensor's error of 5 to either side, and what
	 * the chip's own work warms it.
	 */
	COLDEST = 5000,
	WARMEST = 60000,
	/* A sensor's step, and what readings of one state may differ by. */
	STEP = 250,
	SPREAD = 1500,
	READINGS = 2000,
	STEPS_A_US = SMLM_ZEPHYR_PWM_STEPS_A_US,
	CYCLES_A_STEP = SMLM_ZEPHYR_CYCLES_A_STEP,
	/*
	 * A read is paid with four units of fuel, and is what makes a unit worth so much
	 * in this firmware.  The same code takes up to a tenth more or less by where the
	 * link puts it in flash, since the kernel's functions then share lines of the code
	 * cache: 13,600 to 14,960 cycles with none of it cached.
	 */
	PAID_CYCLES = 4 * 3900,
	/* What the driver's thread has to leave of its stack. */
	STACK_LEFT = 128,
	/* What the wait has above the longest measurement. */
	SPARE_US = 3,
	/* A call while a measurement outlasts the one before. */
	AT_ONCE_US = 10,
	SPOILED = 0xA5,
};

alignas(8) static const uint8_t warm_image[] = {
#embed "pdk_warm.img"
};

static const char *current;

/* The sensor's place, which an engine would reserve, for the cases without one. */
alignas(8) static uint8_t place[SMLM_ZEPHYR_TEMPERATURE_PLACE];

/* Nothing here turns the device on. */
void
smlm_port_test_device_irq(void)
{
	(void)smlm_port_test_device_fired();
}

static bool
fail(const char *what, uint32_t value)
{
	return (smlm_port_test_fail(current, what, value));
}

/* Out of line, so that one function makes the call through the table. */
[[gnu::noinline]] static int32_t
read_sensor(void)
{
	return ((int32_t)(uint32_t)smlm_temperature_calls[
	    SMLM_KINDS_OPERATION_Temperature_sensor_read](place, 0, 0, 0));
}

static bool
plausible(int32_t temperature)
{
	return (temperature >= COLDEST && temperature <= WARMEST &&
	    temperature % STEP == 0);
}

static bool
read_plausible(void)
{
	const int32_t temperature = read_sensor();

	return (plausible(temperature) ||
	    fail("a reading", (uint32_t)temperature));
}

/* What the sensor itself takes, which the call's wait has to cover. */
static bool
test_sensor(void)
{
	uint32_t least = UINT32_MAX, most = 0;

	for (uint32_t i = 0; i < READINGS; i++) {
		const uint32_t steps = smlm_zephyr_thermometer_steps();

		if (steps > most)
			most = steps;
		if (steps < least)
			least = steps;
	}
	smlm_port_test_value(current, "a measurement at the least, cycles",
	    least * CYCLES_A_STEP);
	smlm_port_test_value(current, "at the longest, cycles",
	    most * CYCLES_A_STEP);
	return (most <= (SMLM_ZEPHYR_TEMPERATURE_WAIT_US - SPARE_US) * STEPS_A_US ||
	    fail("near the call's wait, steps", most));
}

static bool
test_readings(void)
{
	int32_t least = INT32_MAX, most = INT32_MIN, sum = 0;

	for (uint32_t i = 0; i < READINGS; i++) {
		const int32_t temperature = read_sensor();

		if (!plausible(temperature))
			return (fail("one of many readings", (uint32_t)temperature));
		if (temperature < least)
			least = temperature;
		if (temperature > most)
			most = temperature;
		sum += temperature / STEP;
	}
	smlm_port_test_value(current, "the coldest, thousandths", (uint32_t)least);
	smlm_port_test_value(current, "in the mean, thousandths",
	    (uint32_t)(sum * (STEP / 10) / READINGS * 10));
	smlm_port_test_value(current, "the warmest, thousandths", (uint32_t)most);
	return (most - least <= SPREAD || fail("the spread",
	    (uint32_t)(most - least)));
}

/* One read's time in the timer's steps. */
static uint32_t
steps_of(int32_t *answer)
{
	const uint32_t from = smlm_zephyr_pad_steps();

	*answer = read_sensor();
	return (smlm_zephyr_pad_steps() - from);
}

/* A sensor that does not get to its end holds no call for longer. */
static bool
test_stopped(void)
{
	int32_t answer;
	uint32_t first, most = 0;

	smlm_zephyr_thermometer_ends(false);
	first = steps_of(&answer);
	if (answer != SMLM_TEMPERATURE_NONE)
		return (fail("a measurement without an end", (uint32_t)answer));
	for (uint32_t i = 0; i < 100; i++) {
		const uint32_t steps = steps_of(&answer);

		if (answer != SMLM_TEMPERATURE_NONE)
			return (fail("one behind it", (uint32_t)answer));
		if (steps > most)
			most = steps;
	}
	smlm_zephyr_thermometer_ends(true);
	smlm_port_test_value(current, "the first call, cycles",
	    first * CYCLES_A_STEP);
	smlm_port_test_value(current, "the longest behind it, cycles",
	    most * CYCLES_A_STEP);
	if (!read_plausible())
		return (false);
#ifndef SMLM_ZEPHYR_RADIO
	if (first * CYCLES_A_STEP > PAID_CYCLES)
		return (fail("held for longer, cycles", first * CYCLES_A_STEP));
	if (most > AT_ONCE_US * STEPS_A_US)
		return (fail("not at once, steps", most));
#endif
	return (true);
}

static bool
test_costs(void)
{
	uint32_t left;

	if (!smlm_zephyr_test_costs(current, PAID_CYCLES, read_plausible))
		return (false);
	left = smlm_zephyr_thermometer_stack_left();
	smlm_port_test_value(current, "the thread's stack, bytes left", left);
	return (left >= STACK_LEFT || fail("too few bytes left", left));
}

static bool ends;

static void
start_thermometer(void)
{
	smlm_zephyr_thermometer_ends(ends);
}

/*
 * The thread leaves the place at once with nothing to measure, and what is written
 * there then stays.
 */
static bool
test_given_up(void)
{
	smlm_port_test_quiesce();
	if (!smlm_port_test_quiet())
		return (fail("not quiet, with nothing to measure", 0));
	for (uint32_t i = 0; i < sizeof(place); i++)
		place[i] = SPOILED;
	for (uint32_t i = 0; i < 100; i++)
		(void)smlm_zephyr_thermometer_steps();
	for (uint32_t i = 0; i < sizeof(place); i++)
		if (place[i] != SPOILED)
			return (fail("a place that was left, byte", i));
	return (true);
}

/*
 * A program lights LED1 while its reading is above half a degree.  Behind a
 * measurement that has not ended the port is quiet once it has.
 */
static bool
test_program(void)
{
	const smlm_image_t image = { .bytes = warm_image,
	    .size = sizeof(warm_image) };

	for (uint32_t i = 0; i < 4; i++) {
		ends = i % 2 != 0;
		if (!smlm_zephyr_run_to_end(current, &image, start_thermometer))
			return (false);
		if (smlm_port_test_quiet() != ends)
			return (fail("quiet beside a measurement, or not", i));
		smlm_zephyr_thermometer_ends(true);
		if (!smlm_port_test_quiet())
			return (fail("not quiet behind a measurement", i));
		if (smlm_zephyr_pad_high() != ends)
			return (fail("LED1 behind the reading", i));
	}
	smlm_pwm_release(SMLM_NUMBER_STATE(SMLM_ZEPHYR_LED1));
	return (true);
}

static bool
test(const char *name, bool (*run)(void))
{
	current = name;
	return (smlm_port_test_report(name, run()));
}

bool
smlm_port_test_run(void)
{
	/* All zero, as an engine's: the run before this one spoiled it. */
	for (uint32_t i = 0; i < sizeof(place); i++)
		place[i] = 0;
	smlm_temperature_configure(NULL, NULL, place, NULL, NULL,
	    SMLM_KINDS_END_Temperature_sensor_release);
	return (test("sensor", test_sensor) && test("readings", test_readings) &&
	    test("stopped", test_stopped) && test("costs", test_costs) &&
	    test("given_up", test_given_up) && test("program", test_program));
}
