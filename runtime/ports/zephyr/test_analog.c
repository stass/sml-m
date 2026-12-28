/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The analog input of the board's table, on the board (port_test.h), with nothing
 * wired to it: the pad gives its own converter the two rails, by its output and by
 * its pulls (test_pads.h), and the converter reaches the board's supply inside the
 * chip (test_converter.h).  What a voltage of a source of its own reads takes a
 * wire.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "analog.h"
#include "board.h"
#include "input.h"
#include "pins.h"
#include "port_test.h"
#include "pwm.h"
#include "smlm_zephyr.h"
#include "test_converter.h"
#include "test_costs.h"
#include "test_pad.h"
#include "test_pads.h"
#include "test_source.h"
#include "test_to_end.h"

enum {
	/* The input's pad, and the converter's input beside it. */
	KNOB = SMLM_ZEPHYR_ANALOG_PAD_OF(0),
	BESIDE = 1 * 32 + 11,
	FULL_MV = SMLM_ZEPHYR_ANALOG_FULL_MV,
	/* What a rail may be off by: a hundredth of the scale. */
	MARGIN = 655,
	MARGIN_MICROVOLTS = FULL_MV * 10,
	/*
	 * The supply as delivered, 1.8 V, which the converter sees at the half of a
	 * scale from the same reference.
	 */
	SUPPLY_LEAST_MV = 1764,
	SUPPLY_MOST_MV = 1854,
	/* What a pull of some 13 kilohms leaves of a rail, against the converter. */
	PULLED_LOW_MOST = 100000,
	PULLED_HIGH_LEAST = 1600000,
	SETTLED_US = 200,
	STEPS_A_US = SMLM_ZEPHYR_PWM_STEPS_A_US,
	CYCLES_A_STEP = SMLM_ZEPHYR_CYCLES_A_STEP,
	/*
	 * What a read is paid with: four units of fuel, each worth what this read
	 * makes of it.
	 */
	PAID_CYCLES = 4 * 1950,
	/* A call while a conversion outlasts the one before. */
	AT_ONCE_US = 10,
};

alignas(8) static const uint8_t knob_image[] = {
#embed "pdk_knob.img"
};

static const char *current;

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

static void
settle(void)
{
	const uint64_t from = smlm_port_test_now();

	while ((smlm_port_test_now() - from) * 1000 / smlm_port_test_ms <=
	    SETTLED_US)
		;
}

/* Out of line, so that one function makes the call through the table. */
[[gnu::noinline]] static uint32_t
convert(uint32_t operation)
{
	return ((uint32_t)smlm_analog_calls[operation](
	    SMLM_NUMBER_STATE(0), 0, 0, 0));
}

static uint32_t
read(void)
{
	return (convert(SMLM_KINDS_OPERATION_Analog_input_read));
}

static uint32_t
microvolts(void)
{
	return (convert(SMLM_KINDS_OPERATION_Analog_input_microvolts));
}

static void
claim(void)
{
	smlm_analog_configure(SMLM_NUMBER_STATE(0), NULL, NULL, NULL, NULL,
	    SMLM_KINDS_END_Analog_input_release);
}

/* The pad's own output holds it, and the one beside it at the other rail. */
static void
hold(bool high)
{
	smlm_zephyr_pads_hold(KNOB, high);
	smlm_zephyr_pads_hold(BESIDE, !high);
	settle();
}

static void
wire(void)
{
	smlm_zephyr_pads_wire(KNOB, true);
	smlm_zephyr_pads_wire(BESIDE, true);
}

static void
unwire(void)
{
	smlm_zephyr_pads_unwire(KNOB);
	smlm_zephyr_pads_unwire(BESIDE);
}

/* What the supply reads as: the full scale from there on. */
static uint32_t
supply_microvolts(void)
{
	const uint32_t supply = smlm_zephyr_supply_mv();

	return ((supply < FULL_MV ? supply : FULL_MV) * 1000);
}

static bool
near_rail(bool high)
{
	const uint32_t part = read(), volts = microvolts();
	const uint32_t rail = high ? supply_microvolts() : 0;

	if (high ? part < UINT16_MAX - MARGIN || part > UINT16_MAX :
	    part > MARGIN)
		return (fail(high ? "the supply read as" : "ground read as",
		    part));
	if (volts + MARGIN_MICROVOLTS < rail || volts > rail + MARGIN_MICROVOLTS)
		return (fail(high ? "the supply, microvolts" :
		    "ground, microvolts", volts));
	return (true);
}

static bool
test_rails(void)
{
	const uint32_t supply = smlm_zephyr_supply_mv();

	smlm_port_test_value(current, "the board's supply, millivolts", supply);
	if (supply < SUPPLY_LEAST_MV || supply > SUPPLY_MOST_MV)
		return (fail("not the supply that the board is delivered with",
		    supply));
	claim();
	wire();
	for (uint32_t i = 0; i < 100; i++) {
		hold(i % 2 != 0);
		if (!near_rail(i % 2 != 0))
			return (false);
	}
	hold(false);
	smlm_port_test_value(current, "ground, part", read());
	smlm_port_test_value(current, "ground, microvolts", microvolts());
	hold(true);
	smlm_port_test_value(current, "the supply, part", read());
	smlm_port_test_value(current, "the supply, microvolts", microvolts());
	unwire();
	return (true);
}

/* A claim takes the pad from what drove or pulled it; its pulls move it, weakly. */
static bool
test_pulls(void)
{
	uint32_t up, down;

	smlm_zephyr_pin_drive(KNOB, true);
	claim();
	if (smlm_zephyr_pads_driven(KNOB))
		return (fail("a claimed pad is driven", KNOB));
	smlm_zephyr_pin_claim(KNOB, true, false);
	settle();
	up = microvolts();
	smlm_zephyr_pin_claim(KNOB, false, true);
	settle();
	down = microvolts();
	claim();
	smlm_port_test_value(current, "pulled up, microvolts", up);
	smlm_port_test_value(current, "pulled down, microvolts", down);
	return ((up >= PULLED_HIGH_LEAST && down <= PULLED_LOW_MOST) ||
	    fail("the pulls", up));
}

/* The pad's plain pins, behind a use as an analog input, and it behind them. */
static bool
test_uses_in_turn(void)
{
	smlm_device_t output = { 0 };

	for (uint32_t i = 0; i < smlm_board.device_count; i++)
		if (smlm_board.devices[i].kind ==
		    &smlm_kinds_table[SMLM_KINDS_KIND_Pin_output] &&
		    smlm_board.units[smlm_board.devices[i].unit].pins[0] == KNOB)
			output = smlm_board.devices[i];
	if (output.kind == NULL)
		return (fail("no output on the pad", KNOB));
	claim();
	(void)read();
	smlm_analog_reset(SMLM_NUMBER_STATE(0),
	    SMLM_KINDS_END_Analog_input_release);
	smlm_pin_configure(output.state, NULL, NULL, NULL, NULL,
	    SMLM_KINDS_END_Pin_output_release);
	for (uint32_t i = 0; i < 4; i++) {
		smlm_pin_drive(KNOB, i % 2 != 0);
		settle();
		if (smlm_zephyr_pads_high(KNOB) != (i % 2 != 0))
			return (fail("the output's level", i));
	}
	smlm_pin_reset(output.state, SMLM_KINDS_END_Pin_output_release);
	claim();
	smlm_zephyr_pads_wire(KNOB, true);
	settle();
	if (!near_rail(true))
		return (false);
	smlm_zephyr_pads_unwire(KNOB);
	return (true);
}

/* One read's time in the timer's steps. */
static uint32_t
steps_of(uint32_t *answer)
{
	const uint32_t from = smlm_zephyr_pad_steps();

	*answer = read();
	return (smlm_zephyr_pad_steps() - from);
}

/* A converter that does not get to its end holds no call for longer. */
static bool
test_stopped(void)
{
	uint32_t answer, first, most = 0;

	claim();
	wire();
	hold(true);
	smlm_zephyr_converter_ends(false);
	first = steps_of(&answer);
	if (answer != 0)
		return (fail("a conversion without an end", answer));
	for (uint32_t i = 0; i < 100; i++) {
		const uint32_t steps = steps_of(&answer);

		if (answer != 0)
			return (fail("one behind it", answer));
		if (steps > most)
			most = steps;
	}
	smlm_zephyr_converter_ends(true);
	settle();
	smlm_port_test_value(current, "the first call, cycles",
	    first * CYCLES_A_STEP);
	smlm_port_test_value(current, "the longest behind it, cycles",
	    most * CYCLES_A_STEP);
	if (!near_rail(true))
		return (false);
	unwire();
#ifndef SMLM_ZEPHYR_RADIO
	if (first * CYCLES_A_STEP > PAID_CYCLES)
		return (fail("held for longer, cycles", first * CYCLES_A_STEP));
	if (most > AT_ONCE_US * STEPS_A_US)
		return (fail("not at once, steps", most));
#endif
	return (true);
}

static bool
read_supply(void)
{
	const uint32_t part = read();

	return (part >= UINT16_MAX - MARGIN || fail("one of many reads", part));
}

static bool
test_costs(void)
{
	bool held;

	claim();
	wire();
	hold(true);
	held = smlm_zephyr_test_costs(current, PAID_CYCLES, read_supply);
	unwire();
	return (held);
}

static bool turned_up;

static void
turn_knob(void)
{
	wire();
	hold(turned_up);
}

/* A program dims LED1 by the knob, and leaves it as the voltage says. */
static bool
test_program(void)
{
	const smlm_image_t image = { .bytes = knob_image,
	    .size = sizeof(knob_image) };

	for (uint32_t i = 0; i < 4; i++) {
		turned_up = i % 2 != 0;
		if (!smlm_zephyr_run_to_end(current, &image, turn_knob))
			return (false);
		unwire();
		settle();
		for (uint32_t k = 0; k < 100; k++, settle())
			if (smlm_zephyr_pad_high() != turned_up)
				return (fail("LED1 behind the knob", i));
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
	return (test("rails", test_rails) && test("pulls", test_pulls) &&
	    test("uses_in_turn", test_uses_in_turn) &&
	    test("stopped", test_stopped) && test("costs", test_costs) &&
	    test("program", test_program));
}
