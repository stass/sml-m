/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The kinds of a pad beside the output pin, over BOARD, the table of a board of
 * the RP2040 or the RP2350: what each driver asks of its port, which this file
 * scripts, and which two entries an app may have at once.  Of the board:
 *
 *  - FIRST and SECOND are two pads of one counter, and OTHER a pad of another;
 *  - INPUTS and STRIPS count the entries of input pins and those of a strip on
 *    the user's pad;
 *  - LED_PIN is the pin of the entry LED if a level lights it, and BUTTON_PIN a
 *    button's, 30 for none; BESIDE_LED is a pad of that LED's counter, or "";
 *  - OWN names its own color LED, or is "";
 *  - SENSORS is 1 if it lists the chip's temperature, and 0 if not;
 *  - BUS_DATA and BUS_CLOCK are the pads that its entry I2C has.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The tables that BOARD may name, for the header below that loads from it. */
#include "board.h"
#include "which_pico.h"

#include "assembly.h"
#include "container_samples.h"
#include "defs.h"
#include "generator.h"
#include "load_two.h"
#include "place_load.h"
#include "refusal_text.h"
#include "unit.h"

#define	COUNT(a)	(sizeof(a) / sizeof((a)[0]))
#define	BUS		BUS_DATA "/" BUS_CLOCK

/* ---- the port ---- */

typedef enum { NOTHING, RELEASED, LEVEL, WAVE, CLAIMED, CONVERTED,
	CONVERTER_ON } asked_t;

/* The last thing asked, how often anything was, and what is answered. */
static struct {
	asked_t		what;
	uint32_t	pad, first, second, times;
	uint32_t	count;
	bool		makes, fails;
} port;

static void
ask(asked_t what, uint32_t pad, uint32_t first, uint32_t second)
{
	port.what = what;
	port.pad = pad;
	port.first = first;
	port.second = second;
	port.times++;
}

void
smlm_pin_release(uint32_t pin SMLM_UNUSED)
{
}

void
smlm_pin_drive(uint32_t pin SMLM_UNUSED, bool high SMLM_UNUSED)
{
}

void
smlm_pwm_release(void *output)
{
	ask(RELEASED, ((const smlm_rp2_output_t *)output)->place.pad, 0, 0);
}

void
smlm_pwm_level(void *output, bool high)
{
	ask(LEVEL, ((const smlm_rp2_output_t *)output)->place.pad, high, 0);
}

bool
smlm_pwm_wave(void *output, uint32_t period, uint32_t high)
{
	ask(WAVE, ((const smlm_rp2_output_t *)output)->place.pad, period, high);
	return (port.makes);
}

void
smlm_input_claim(uint32_t pin SMLM_UNUSED, uint32_t pull SMLM_UNUSED)
{
}

bool
smlm_input_level(uint32_t pin SMLM_UNUSED)
{
	return (false);
}

void
smlm_input_ask(uint32_t pin SMLM_UNUSED, bool high SMLM_UNUSED)
{
}

void
smlm_input_forget(uint32_t pin SMLM_UNUSED)
{
}

const uint32_t smlm_analog_greatest = 4095;

void
smlm_analog_claim(uint32_t input)
{
	ask(CLAIMED, input, 0, 0);
}

uint32_t
smlm_analog_count(uint32_t input, smlm_analog_scale_t scale)
{
	(void)scale;
	ask(CONVERTED, input, 0, 0);
	return (port.count);
}

void
smlm_rp2_converter_on(void)
{
	ask(CONVERTER_ON, 0, 0, 0);
}

bool
smlm_rp2_converted(uint32_t input, uint32_t *count)
{
	ask(CONVERTED, input, 0, 0);
	if (!port.fails)
		*count = port.count;
	return (!port.fails);
}

/* ---- the table ---- */

/* The entry of a kind and a printed name; the count of entries for none. */
static uint32_t
entry_of(uint32_t kind, const char *name)
{
	uint32_t i = 0;

	while (i < BOARD.device_count &&
	    (BOARD.devices[i].kind != &smlm_kinds_table[kind] ||
	    strcmp(BOARD.devices[i].name, name) != 0))
		i++;
	return (i);
}

static const smlm_unit_t *
unit_of(uint32_t entry)
{
	return (&BOARD.units[BOARD.devices[entry].unit]);
}

/*
 * An output pin at the board's edge is an input too, on a unit of its own, which
 * signals and takes every pull.  The KB2040's button is an input alone, pulled up.
 */
static void
test_input_entries(smlm_unit_t *unit)
{
	const int64_t up = SMLM_KINDS_WORD_Pin_input_pull_up;
	uint32_t inputs = 0;

	for (uint32_t i = 0; i < BOARD.device_count; i++) {
		const smlm_device_t *input = &BOARD.devices[i];
		uint32_t output, pin;

		if (input->kind != &smlm_kinds_table[SMLM_KINDS_KIND_Pin_input])
			continue;
		inputs++;
		pin = unit_of(i)->pins[0];
		SMLM_CHECK_EQ(unit, unit_of(i)->pin_count, 1);
		SMLM_CHECK(unit, input->state == &smlm_input_ready[pin]);
		SMLM_CHECK(unit, input->ready == &smlm_input_ready[pin]);
		SMLM_CHECK_EQ(unit, input->admits[0].greatest, up);
		output = entry_of(SMLM_KINDS_KIND_Pin_output, input->name);
		if (pin == BUTTON_PIN) {
			SMLM_CHECK_EQ(unit, output, BOARD.device_count);
			SMLM_CHECK_EQ(unit, input->admits[0].least, up);
			continue;
		}
		SMLM_CHECK_EQ(unit, unit_of(output)->pins[0], pin);
		SMLM_CHECK(unit, unit_of(output) != unit_of(i));
		SMLM_CHECK_EQ(unit, input->admits[0].least, 0);
	}
	SMLM_CHECK_EQ(unit, inputs, INPUTS);
}

/*
 * A strip on each pad of the edge, whose unit has its pad and the one generator,
 * with the frame's length and every order of a pixel's bytes; and the board's own
 * color LED, one pixel of its part's order, stated or left out, on a generator of
 * its own.
 */
static void
test_strip_entries(smlm_unit_t *unit)
{
	const uint32_t own = entry_of(SMLM_KINDS_KIND_ColorLed_strip, OWN);
	uint32_t strips = 0;

	for (uint32_t i = 0; i < BOARD.device_count; i++) {
		const smlm_device_t *strip = &BOARD.devices[i];
		const smlm_color_led_strip_t *state;
		const smlm_rp2_generator_t *generator;
		const smlm_range_t *orders, *pixels;
		uint32_t output;

		if (strip->kind != &smlm_kinds_table[
		    SMLM_KINDS_KIND_ColorLed_strip])
			continue;
		state = strip->state;
		generator = state->generator->port;
		orders = &strip->admits[
		    SMLM_KINDS_PARAMETER_ColorLed_strip_order];
		pixels = &strip->admits[
		    SMLM_KINDS_PARAMETER_ColorLed_strip_pixels];
		SMLM_CHECK_EQ(unit, unit_of(i)->pin_count, 2);
		SMLM_CHECK_EQ(unit, state->pin, unit_of(i)->pins[0]);
		SMLM_CHECK_EQ(unit, SMLM_RP2_FIRST_GENERATOR +
		    generator->machine, unit_of(i)->pins[1]);
		SMLM_CHECK_EQ(unit, pixels->least, 1);
		if (own != BOARD.device_count &&
		    unit_of(i)->pins[0] == unit_of(own)->pins[0]) {
			SMLM_CHECK_EQ(unit, unit_of(i)->pins[1],
			    SMLM_RP2_FIRST_GENERATOR);
			SMLM_CHECK_EQ(unit, pixels->greatest, 1);
			SMLM_CHECK_EQ(unit, orders->least,
			    SMLM_KINDS_WORD_ColorLed_strip_order_default);
			SMLM_CHECK_EQ(unit, orders->greatest,
			    SMLM_KINDS_WORD_ColorLed_strip_order_grb);
			continue;
		}
		strips++;
		output = entry_of(SMLM_KINDS_KIND_Pin_output, strip->name);
		SMLM_CHECK_EQ(unit, unit_of(output)->pins[0],
		    unit_of(i)->pins[0]);
		SMLM_CHECK_EQ(unit, unit_of(i)->pins[1],
		    SMLM_RP2_FIRST_GENERATOR + 1);
		SMLM_CHECK_EQ(unit, pixels->greatest, 512);
		SMLM_CHECK_EQ(unit, orders->least, 0);
		SMLM_CHECK_EQ(unit, orders->greatest, strip->kind->parameters[
		    SMLM_KINDS_PARAMETER_ColorLed_strip_order].greatest);
	}
	SMLM_CHECK_EQ(unit, strips, STRIPS);
	SMLM_CHECK(unit, (own == BOARD.device_count) == (OWN[0] == 0));
}

/* The board's LED that a level lights is LED, or no entry of a pin has the name. */
static void
test_led(smlm_unit_t *unit)
{
	const uint32_t led = entry_of(SMLM_KINDS_KIND_Pin_output, "LED");

	SMLM_CHECK_EQ(unit, led < BOARD.device_count ?
	    unit_of(led)->pins[0] : 30u, LED_PIN);
}

/* The slice of each GPIO, as the datasheet's table has them. */
static const uint8_t slice_of[30] = { 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6 };

/* Each output pin is a PWM output too, whose unit has its pad and its slice. */
static void
test_pwm_entries(smlm_unit_t *unit)
{
	uint32_t outputs = 0;

	for (uint32_t i = 0; i < BOARD.device_count; i++) {
		const smlm_device_t *pin = &BOARD.devices[i];
		uint32_t entry, pad;

		if (pin->kind != &smlm_kinds_table[SMLM_KINDS_KIND_Pin_output])
			continue;
		outputs++;
		entry = entry_of(SMLM_KINDS_KIND_Pwm_output, pin->name);
		SMLM_CHECK(unit, entry < BOARD.device_count);
		pad = unit_of(i)->pins[0];
		SMLM_CHECK_EQ(unit, unit_of(entry)->pin_count, 2);
		SMLM_CHECK_EQ(unit, unit_of(entry)->pins[0], pad);
		SMLM_CHECK_EQ(unit, unit_of(entry)->pins[1],
		    SMLM_RP2_FIRST_SLICE + slice_of[pad]);
		SMLM_CHECK_EQ(unit, smlm_number_of(BOARD.devices[entry].state),
		    pad);
		SMLM_CHECK_EQ(unit, BOARD.devices[entry].storage.fixed,
		    sizeof(smlm_rp2_output_t));
	}
	SMLM_CHECK(unit, outputs > 0);
}

/* ---- the driver of PWM outputs ---- */

/* The place of the output that a case has, as a load reserves it. */
static smlm_rp2_output_t place;

static void
configure(const smlm_device_t *output, uint32_t end)
{
	place = (smlm_rp2_output_t){ 0 };
	output->configure(output->state, NULL, &place, NULL, NULL, end);
}

static uint32_t
set(const smlm_device_t *output, int32_t period, int32_t high)
{
	return ((uint32_t)output->calls[SMLM_KINDS_OPERATION_Pwm_output_set](
	    &place, (uint32_t)period, (uint32_t)high, 0));
}

/* A high time outside its period reaches no port, whatever the two are. */
static void
test_pwm_set(smlm_unit_t *unit)
{
	static const int32_t values[] = { INT32_MIN, INT32_MIN + 1, -20000000,
	    -1, 0, 1, 999, 1000, 20000000, INT32_MAX - 1, INT32_MAX };
	const smlm_device_t *output = &BOARD.devices[
	    entry_of(SMLM_KINDS_KIND_Pwm_output, FIRST)];
	const uint32_t pad = unit_of(entry_of(SMLM_KINDS_KIND_Pwm_output,
	    FIRST))->pins[0];

	configure(output, SMLM_KINDS_END_Pwm_output_release);
	for (size_t i = 0; i < COUNT(values); i++)
		for (size_t j = 0; j < COUNT(values) * 2; j++) {
			const int32_t period = values[i],
			    high = values[j / 2];
			const bool inside = high >= 0 && high <= period;
			const uint32_t before = port.times;

			port.makes = j % 2 == 0;
			SMLM_CHECK_EQ(unit, set(output, period, high),
			    inside && port.makes ? 0 :
			    SMLM_KINDS_ERROR_Pwm_output_set_Range);
			SMLM_CHECK_EQ(unit, port.times - before, inside ? 1 : 0);
			SMLM_CHECK(unit, !inside || (port.what == WAVE &&
			    port.pad == pad && port.first == (uint32_t)period &&
			    port.second == (uint32_t)high));
		}
}

/* A configuration releases the pad; an end does what its policy says. */
static void
test_pwm_ends(smlm_unit_t *unit)
{
	static const struct { uint32_t end; asked_t what; uint32_t level; } ends[] = {
		{ SMLM_KINDS_END_Pwm_output_release, RELEASED, 0 },
		{ SMLM_KINDS_END_Pwm_output_low, LEVEL, 0 },
		{ SMLM_KINDS_END_Pwm_output_high, LEVEL, 1 },
		{ SMLM_KINDS_END_Pwm_output_hold, NOTHING, 0 } };
	const smlm_device_t *output = &BOARD.devices[
	    entry_of(SMLM_KINDS_KIND_Pwm_output, OTHER)];

	for (size_t i = 0; i < COUNT(ends); i++) {
		configure(output, ends[i].end);
		SMLM_CHECK_EQ(unit, port.what, RELEASED);
		port.what = NOTHING;
		output->reset(&place, ends[i].end);
		SMLM_CHECK_EQ(unit, port.what, ends[i].what);
		SMLM_CHECK(unit, port.what != LEVEL ||
		    port.first == ends[i].level);
	}
}

/* ---- the driver of analog inputs ---- */

static uint32_t
convert(const smlm_device_t *input, uint32_t operation)
{
	return ((uint32_t)input->calls[operation](input->state, 0, 0, 0));
}

static uint64_t
distance(uint64_t a, uint64_t b)
{
	return (a > b ? a - b : b - a);
}

/*
 * Each count of a converter of 12 bits, on both scales, is the nearest number to
 * its part of the whole, by one conversion of the entry's own input: A2 is GPIO 28.
 */
static void
test_analog_scales(smlm_unit_t *unit)
{
	const uint32_t entry = entry_of(SMLM_KINDS_KIND_Analog_input, "A2");
	const smlm_device_t *input;

	SMLM_CHECK(unit, entry < BOARD.device_count);
	input = &BOARD.devices[entry];
	SMLM_CHECK_EQ(unit, unit_of(entry)->pins[0], 28);
	input->configure(input->state, NULL, NULL, NULL, NULL,
	    SMLM_KINDS_END_Analog_input_release);
	SMLM_CHECK(unit, port.what == CLAIMED && port.pad == 2);
	for (port.count = 0; port.count <= 4095; port.count++) {
		const uint32_t before = port.times;
		const uint64_t part = convert(input,
		    SMLM_KINDS_OPERATION_Analog_input_read);
		const uint64_t volts = convert(input,
		    SMLM_KINDS_OPERATION_Analog_input_microvolts);

		SMLM_CHECK_EQ(unit, port.times - before, 2);
		SMLM_CHECK(unit, port.what == CONVERTED && port.pad == 2);
		SMLM_CHECK(unit, 2 * distance(part * 4095,
		    port.count * UINT64_C(65535)) <= 4095);
		SMLM_CHECK(unit, 2 * distance(volts * 4095,
		    port.count * UINT64_C(3300000)) <= 4095);
	}
}

/* The arithmetic of both scales at the widest converter and the greatest whole. */
static void
test_analog_scaled_widest(smlm_unit_t *unit)
{
	SMLM_CHECK_EQ(unit, smlm_analog_scaled(65535, 65535, INT32_MAX),
	    INT32_MAX);
	SMLM_CHECK_EQ(unit, smlm_analog_scaled(65534, 65535, INT32_MAX),
	    2147450879);
	SMLM_CHECK_EQ(unit, smlm_analog_scaled(65535, 65535, 65535), 65535);
	/* The most that the division leaves over. */
	SMLM_CHECK_EQ(unit, smlm_analog_scaled(65535, 65535, 2147450879),
	    2147450879);
	SMLM_CHECK_EQ(unit, smlm_analog_scaled(1, 1, INT32_MAX), INT32_MAX);
}

/*
 * The chip's temperature at every count, within a thousandth of a degree and a half of what
 * its voltage gives: 0.706 V at 27 degrees, and 1.721 mV less for each above.  A conversion
 * that failed is no temperature, and a count of 0 is one.
 */
static void
test_temperature(smlm_unit_t *unit)
{
	const uint32_t entry = entry_of(SMLM_KINDS_KIND_Temperature_sensor,
	    "TEMPERATURE");
	const smlm_device_t *sensor;

	SMLM_CHECK_EQ(unit, entry < BOARD.device_count, SENSORS);
	if (SENSORS == 0)
		return;
	sensor = &BOARD.devices[entry];
	SMLM_CHECK_EQ(unit, unit_of(entry)->pin_count, 0);
	sensor->configure(sensor->state, NULL, NULL, NULL, NULL,
	    SMLM_KINDS_END_Temperature_sensor_release);
	SMLM_CHECK(unit, port.what == CONVERTER_ON);
	for (port.count = 0; port.count <= 4095; port.count++) {
		const uint32_t before = port.times;
		const int32_t degrees = (int32_t)convert(sensor,
		    SMLM_KINDS_OPERATION_Temperature_sensor_read);
		const int64_t nanovolts = INT64_C(706000000) -
		    INT64_C(1721) * (degrees - 27000);

		SMLM_CHECK_EQ(unit, port.times - before, 1);
		SMLM_CHECK(unit, port.what == CONVERTED && port.pad == 4);
		/* Half a microvolt, and half a thousandth of a degree twice, in nanovolts. */
		SMLM_CHECK(unit, llabs(nanovolts * 4095 -
		    port.count * INT64_C(3300000000)) <= (500 + 1721) * 4095);
	}
	port.count = 0;
	SMLM_CHECK_EQ(unit, (int32_t)convert(sensor,
	    SMLM_KINDS_OPERATION_Temperature_sensor_read), 437227);
	port.count = 4095;
	SMLM_CHECK_EQ(unit, (int32_t)convert(sensor,
	    SMLM_KINDS_OPERATION_Temperature_sensor_read), -1480263);
	port.fails = true;
	SMLM_CHECK_EQ(unit, (int32_t)convert(sensor,
	    SMLM_KINDS_OPERATION_Temperature_sensor_read), INT32_MIN);
	port.fails = false;
}

/* ---- two entries at once ---- */

/* The second pad of a counter is refused with the name of the first. */
static void
test_two_at_once(smlm_unit_t *unit)
{
	const uint32_t pwm = SMLM_KINDS_KIND_Pwm_output;
	const uint32_t pin = SMLM_KINDS_KIND_Pin_output;
	const uint32_t analog = SMLM_KINDS_KIND_Analog_input;
	const uint32_t input = SMLM_KINDS_KIND_Pin_input;
	const uint32_t strip = SMLM_KINDS_KIND_ColorLed_strip;
	char line[256];

	SMLM_CHECK_EQ(unit, smlm_load_two(unit, pwm, FIRST, pwm, SECOND, line,
	    sizeof(line)), SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, strcmp(line, "lamp: blue = \"" SECOND "\": " SECOND
	    " shares a part of the chip with " FIRST ", which this app itself "
	    "uses (red)") == 0);
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, pwm, FIRST, pin, FIRST, line,
	    sizeof(line)), SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, strcmp(line, "lamp: blue = \"" FIRST "\": " FIRST
	    " is in use by this app itself (red)") == 0);
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, pwm, FIRST, pwm, OTHER, line,
	    sizeof(line)), SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, pwm, FIRST, pin, SECOND, line,
	    sizeof(line)), SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, input, FIRST, pin, FIRST, line,
	    sizeof(line)), SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, strcmp(line, "lamp: blue = \"" FIRST "\": " FIRST
	    " is in use by this app itself (red)") == 0);
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, input, FIRST, input, SECOND, line,
	    sizeof(line)), SMLM_OK);
	/* A pad is an input or an output; two inputs share no more than a call. */
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, analog, "A0", pin, "A0", line,
	    sizeof(line)), SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, strcmp(line, "lamp: blue = \"A0\": A0 is in use by this "
	    "app itself (red)") == 0);
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, analog, "A0", analog, "A1", line,
	    sizeof(line)), SMLM_OK);
	/* One strip on a pad at a time, beside the board's own color LED. */
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, strip, FIRST, strip, SECOND, line,
	    sizeof(line)), SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, strcmp(line, "lamp: blue = \"" SECOND "\": " SECOND
	    " shares a part of the chip with " FIRST ", which this app itself "
	    "uses (red)") == 0);
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, strip, FIRST, pin, SECOND, line,
	    sizeof(line)), SMLM_OK);
	if (OWN[0] != 0)
		SMLM_CHECK_EQ(unit, smlm_load_two(unit, strip, FIRST, strip,
		    OWN, line, sizeof(line)), SMLM_OK);
}

/* The LED's brightness and a wave on a pad of its counter, and the two as pins. */
static void
test_led_beside_a_pad(smlm_unit_t *unit)
{
	const uint32_t pwm = SMLM_KINDS_KIND_Pwm_output;
	char line[256];

	if (BESIDE_LED[0] == 0)
		return;
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, pwm, BESIDE_LED, pwm, "LED", line,
	    sizeof(line)), SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, strcmp(line, "lamp: blue = \"LED\": LED shares a part of "
	    "the chip with " BESIDE_LED ", which this app itself uses (red)") == 0);
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, pwm, "LED", pwm, BESIDE_LED, line,
	    sizeof(line)), SMLM_ERR_CATALOG);
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, pwm, "LED",
	    SMLM_KINDS_KIND_Pin_output, BESIDE_LED, line, sizeof(line)), SMLM_OK);
}

/* A strip as long as a pad's may be, and one of a pixel more. */
static void
test_longest_strip(smlm_unit_t *unit)
{
	const uint32_t strip = SMLM_KINDS_KIND_ColorLed_strip;
	int64_t values[SMLM_KINDS_PARAMETERS_ColorLed_strip] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] =
		    SMLM_KINDS_WORD_ColorLed_strip_order_grb,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = 512 };
	smlm_sample_need_t need = { .field = "strip", .asked = FIRST,
	    .values = values };
	char line[256], wanted[256];

	SMLM_CHECK_EQ(unit, smlm_load_needs(unit, &need, &strip, 1, line,
	    sizeof(line)), SMLM_OK);
	values[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels]++;
	SMLM_CHECK_EQ(unit, smlm_load_needs(unit, &need, &strip, 1, line,
	    sizeof(line)), SMLM_ERR_CATALOG);
	(void)snprintf(wanted, sizeof(wanted), "lamp: strip = \"" FIRST "\": the "
	    "value of parameter %d is not one that " FIRST " admits",
	    SMLM_KINDS_PARAMETER_ColorLed_strip_pixels + 1);
	SMLM_CHECK(unit, strcmp(line, wanted) == 0);
}

/* An entry of the I2C bus beside one of another kind, whichever comes first. */
static void
check_beside_bus(smlm_unit_t *unit, const char *pads, uint32_t kind,
    const char *name, smlm_err wanted)
{
	const uint32_t i2c = SMLM_KINDS_KIND_I2c_device;
	char line[256];

	SMLM_CHECK_EQ(unit, smlm_load_two(unit, i2c, pads, kind, name, line,
	    sizeof(line)), wanted);
	SMLM_CHECK_EQ(unit, strstr(line, " shares a pin with ") != NULL,
	    wanted != SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, kind, name, i2c, pads, line,
	    sizeof(line)), wanted);
	SMLM_CHECK_EQ(unit, strstr(line, " shares a pin with ") != NULL,
	    wanted != SMLM_OK);
}

/*
 * The I2C bus is on one pair of pads at a time, under one name.  It has each of the
 * two, the clock as well as the data line, against every other use of the pad, and
 * no pad beside them.
 */
static void
test_i2c_bus(smlm_unit_t *unit)
{
	static const uint32_t uses[] = { SMLM_KINDS_KIND_Pin_output,
	    SMLM_KINDS_KIND_Pin_input, SMLM_KINDS_KIND_Pwm_output,
	    SMLM_KINDS_KIND_ColorLed_strip };
	const uint32_t i2c = SMLM_KINDS_KIND_I2c_device;
	char line[256];

	for (uint32_t i = 0; i < COUNT(uses); i++) {
		check_beside_bus(unit, BUS, uses[i], BUS_DATA,
		    SMLM_ERR_CATALOG);
		check_beside_bus(unit, BUS, uses[i], BUS_CLOCK,
		    SMLM_ERR_CATALOG);
		check_beside_bus(unit, "A0/A1", uses[i], BUS_CLOCK, SMLM_OK);
	}
	check_beside_bus(unit, "A0/A1", SMLM_KINDS_KIND_Analog_input, "A0",
	    SMLM_ERR_CATALOG);
	check_beside_bus(unit, "A0/A1", SMLM_KINDS_KIND_Analog_input, "A1",
	    SMLM_ERR_CATALOG);
	check_beside_bus(unit, BUS, SMLM_KINDS_KIND_Analog_input, "A0",
	    SMLM_OK);

	SMLM_CHECK_EQ(unit, smlm_load_two(unit, i2c, "I2C", i2c, "I2C", line,
	    sizeof(line)), SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, i2c, "I2C", i2c, BUS, line,
	    sizeof(line)), SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, strcmp(line, "lamp: blue = \"" BUS "\": " BUS
	    " shares a pin with I2C, which this app itself uses (red)") == 0);
	SMLM_CHECK_EQ(unit, smlm_load_two(unit, i2c, "I2C", i2c, "A0/A1", line,
	    sizeof(line)), SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, strcmp(line, "lamp: blue = \"A0/A1\": A0/A1 shares a "
	    "part of the chip with I2C, which this app itself uses (red)") == 0);
}

/*
 * A line of timed pulses with a trigger, on two pads that the board's table admits, and
 * one that pulses its own pad.
 */
#define	PULSE_LINE(trigger)						\
	{ .field = "sonar", .asked = "PULSES",				\
	    .end = SMLM_KINDS_END_Pulse_line_finish,			\
	    .values = (const int64_t[]){				\
		[SMLM_KINDS_PARAMETER_Pulse_line_line] =		\
		    SMLM_SAMPLE_STRING(sizeof(FIRST) - 1),		\
		[SMLM_KINDS_PARAMETER_Pulse_line_trigger] =		\
		    SMLM_SAMPLE_STRING(sizeof(trigger) - 1) },		\
	    .value_count = SMLM_KINDS_PARAMETERS_Pulse_line,		\
	    .strings = (const uint8_t *)(FIRST trigger),		\
	    .strings_bytes = sizeof(FIRST trigger) - 1 }
static const smlm_sample_need_t pulse_lines[] = { PULSE_LINE(SECOND),
	PULSE_LINE("") };

/* The start hands each line's pads to the driver, which finds them in the table. */
static void
test_pulse_line(smlm_unit_t *unit)
{
	static const uint32_t kind = SMLM_KINDS_KIND_Pulse_line;

	for (uint32_t i = 0; i < sizeof(pulse_lines) / sizeof(pulse_lines[0]); i++) {
		smlm_place_host_t h = { .taken = 0 };

		smlm_place_open(unit, &h, &BOARD);
		smlm_place_load(unit, &h, &(smlm_place_lines_t){
		    .needs = &pulse_lines[i], .kinds = &kind }, 1);
		SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
		free(h.normal);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_input_entries),
	SMLM_UNIT_CASE(test_strip_entries),
	SMLM_UNIT_CASE(test_led),
	SMLM_UNIT_CASE(test_pwm_entries),
	SMLM_UNIT_CASE(test_pwm_set),
	SMLM_UNIT_CASE(test_pwm_ends),
	SMLM_UNIT_CASE(test_analog_scales),
	SMLM_UNIT_CASE(test_analog_scaled_widest),
	SMLM_UNIT_CASE(test_temperature),
	SMLM_UNIT_CASE(test_two_at_once),
	SMLM_UNIT_CASE(test_led_beside_a_pad),
	SMLM_UNIT_CASE(test_longest_strip),
	SMLM_UNIT_CASE(test_i2c_bus),
	SMLM_UNIT_CASE(test_pulse_line),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
