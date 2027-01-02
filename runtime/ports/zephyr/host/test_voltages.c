/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The micro:bit's contacts that measure a voltage, from the board's table through the
 * driver and the glue, over a model of the chip's converter with a voltage at each of its
 * inputs: what the two calls of an input answer, at which supply, and what a converter that
 * stands still does to them.  The model has what the specification says of it: the
 * settings are for a converter that is off, a sample is for one that has started, and the
 * result of a conversion is the voltage times the gain over the reference.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "analog.h"
#include "board.h"
#include "fake_converter.h"
#include "load_two.h"
#include "pins.h"
#include "smlm_zephyr.h"

enum {
	CHIP_INPUTS = 8,
	/* The looks that a step takes, and those after which a wait has no end. */
	STEP = 30,
	TOO_LONG = 100000,
	/* A count is a sixteenth of these of a part, and 879 microvolts of volts. */
	COUNT_OF_PART = 17,
	COUNT_OF_VOLTS = 880,
};

/* The pad of each of the chip's inputs, by the chip's own list. */
static const uint32_t chip_pads[CHIP_INPUTS] = { 2, 3, 4, 5, 28, 29, 30, 31 };

NRF_SAADC_Type fake_converter;
static int32_t pad_mv[SMLM_ZEPHYR_PADS];	/* less than nothing: what the chip has off */
static int32_t supply_mv = 3300;
static int stuck = -1;				/* the step that never comes */
static uint32_t looks;
static bool released[SMLM_ZEPHYR_PADS];

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	exit(1);
}

/* -------------------------------------------------------------------- the converter */

static void
must_be_off(const NRF_SAADC_Type *converter)
{
	CHECK(converter == &fake_converter && !converter->enabled);
}

void
nrf_saadc_enable(NRF_SAADC_Type *converter)
{
	must_be_off(converter);
	converter->enabled = true;
	converter->was_stopped = false;
}

/* It is turned off behind a stop, whether that was answered or not. */
void
nrf_saadc_disable(NRF_SAADC_Type *converter)
{
	CHECK(converter->enabled && converter->was_stopped);
	converter->enabled = converter->started = false;
	memset(converter->left, 0, sizeof(converter->left));
}

void
nrf_saadc_resolution_set(NRF_SAADC_Type *converter, int resolution)
{
	must_be_off(converter);
	converter->has_resolution = resolution == NRF_SAADC_RESOLUTION_12BIT;
}

void
nrf_saadc_oversample_set(NRF_SAADC_Type *converter, int oversample)
{
	must_be_off(converter);
	converter->has_oversample = oversample == NRF_SAADC_OVERSAMPLE_DISABLED;
}

void
nrf_saadc_continuous_mode_disable(NRF_SAADC_Type *converter)
{
	must_be_off(converter);
	converter->is_single = true;
}

void
nrf_saadc_channel_init(NRF_SAADC_Type *converter, uint8_t channel,
    const nrf_saadc_channel_config_t *config)
{
	must_be_off(converter);
	CHECK(channel == 0 && config->resistor_p == NRF_SAADC_RESISTOR_DISABLED &&
	    config->resistor_n == NRF_SAADC_RESISTOR_DISABLED &&
	    config->acq_time == NRF_SAADC_ACQTIME_10US &&
	    config->mode == NRF_SAADC_MODE_SINGLE_ENDED &&
	    config->burst == NRF_SAADC_BURST_DISABLED);
	converter->channel = *config;
}

void
nrf_saadc_channel_input_set(NRF_SAADC_Type *converter, uint8_t channel,
    nrf_saadc_input_t input, nrf_saadc_input_t negative)
{
	must_be_off(converter);
	CHECK(channel == 0 && negative == NRF_SAADC_INPUT_DISABLED &&
	    input - NRF_SAADC_INPUT_AIN0 < CHIP_INPUTS);
	converter->input = input - NRF_SAADC_INPUT_AIN0;
}

void
nrf_saadc_buffer_init(NRF_SAADC_Type *converter, nrf_saadc_value_t *room, uint32_t count)
{
	must_be_off(converter);
	CHECK(count == 1);
	converter->room = room;
}

void
nrf_saadc_event_clear(NRF_SAADC_Type *converter, nrf_saadc_event_t event)
{
	converter->events[event] = false;
}

void
nrf_saadc_task_trigger(NRF_SAADC_Type *converter, nrf_saadc_task_t task)
{
	CHECK(converter->enabled && !converter->events[task]);
	if (task == NRF_SAADC_TASK_START)
		CHECK(converter->has_resolution && converter->has_oversample &&
		    converter->is_single && converter->room != NULL);
	if (task == NRF_SAADC_TASK_SAMPLE)
		CHECK(converter->started);
	if (task == NRF_SAADC_TASK_STOP)
		converter->was_stopped = true;
	converter->left[task] = STEP;
}

/* What one conversion of the prepared channel leaves, by the specification's formula. */
static nrf_saadc_value_t
converted(const NRF_SAADC_Type *converter)
{
	const double reference_mv = converter->channel.reference ==
	    NRF_SAADC_REFERENCE_INTERNAL ? 600 : supply_mv / 4.0;
	const double count = pad_mv[chip_pads[converter->input]] * 4096 /
	    ((int)converter->channel.gain * reference_mv);

	return ((nrf_saadc_value_t)(count > 4095 ? 4095 : count));
}

bool
nrf_saadc_event_check(NRF_SAADC_Type *converter, nrf_saadc_event_t event)
{
	if (++looks > TOO_LONG) {
		fprintf(stderr, "a wait for good\n");
		exit(1);
	}
	if ((int)event != stuck && converter->left[event] != 0 &&
	    --converter->left[event] == 0) {
		converter->events[event] = true;
		if (event == NRF_SAADC_EVENT_STARTED)
			converter->started = true;
		if (event == NRF_SAADC_EVENT_END)
			*converter->room = converted(converter);
	}
	return (converter->events[event]);
}

/* ------------------------------------------------------------------------- the pins */

void
smlm_zephyr_pin_release(uint32_t pin)
{
	released[pin] = true;
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	(void)high;
	released[pin] = false;
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	(void)up;
	(void)down;
	released[pin] = false;
}

bool
smlm_zephyr_pin_high(uint32_t pin)
{
	(void)pin;
	return (false);
}

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
}

void
smlm_zephyr_pin_forget(uint32_t pin)
{
	(void)pin;
}

void
smlm_zephyr_doorbell_ring(void)
{
}

/* The clock of the table's other drivers, which none of these cases asks anything of. */
const uint32_t smlm_zephyr_tick_hz = 32768;

uint64_t
smlm_zephyr_now(void)
{
	return (0);
}

/* ------------------------------------------------------------------------ the cases */

static const struct {
	const char	*name;
	uint32_t	 pad;
} contacts[] = { { "P0", 2 }, { "P1", 3 }, { "P2", 4 }, { "P3", 31 }, { "P4", 28 },
    { "P10", 30 } };
enum { CONTACTS = sizeof(contacts) / sizeof(contacts[0]) };

static const smlm_device_t *
contact(const char *name)
{
	const smlm_device_t *device = smlm_board.devices;

	while (device->kind != &smlm_kinds_table[SMLM_KINDS_KIND_Analog_input] ||
	    strcmp(device->name, name) != 0)
		CHECK(++device < smlm_board.devices + smlm_board.device_count);
	device->configure(device->state, NULL, NULL, NULL, NULL,
	    SMLM_KINDS_END_Analog_input_release);
	return (device);
}

/* One call of an input, behind which the converter is off and its looks were few. */
static uint32_t
asked(const smlm_device_t *in, uint32_t operation)
{
	uint64_t answer;

	looks = 0;
	answer = in->calls[operation](in->state, 0, 0, 0);
	CHECK(!fake_converter.enabled && looks <= 1100);
	return ((uint32_t)answer);
}

static uint32_t
part(const smlm_device_t *in)
{
	return (asked(in, SMLM_KINDS_OPERATION_Analog_input_read));
}

static uint32_t
microvolts(const smlm_device_t *in)
{
	return (asked(in, SMLM_KINDS_OPERATION_Analog_input_microvolts));
}

static bool
is_near(uint32_t answer, uint32_t right, uint32_t by)
{
	return (answer + by >= right && answer <= right + by);
}

/* Each contact measures its own pad, which nothing digital has any more. */
static void
test_table(void)
{
	uint32_t count = 0;

	for (uint32_t i = 0; i < smlm_board.device_count; i++)
		count += smlm_board.devices[i].kind ==
		    &smlm_kinds_table[SMLM_KINDS_KIND_Analog_input];
	CHECK(count == CONTACTS);
	for (uint32_t i = 0; i < CONTACTS; i++)
		pad_mv[contacts[i].pad] = 300 * (int32_t)(i + 1);
	for (uint32_t i = 0; i < CONTACTS; i++) {
		const smlm_device_t *in = contact(contacts[i].name);

		CHECK(released[contacts[i].pad]);
		CHECK(is_near(microvolts(in), 300000 * (i + 1), COUNT_OF_VOLTS));
		CHECK(is_near(part(in), 65535 * (i + 1) / 11, COUNT_OF_PART));
	}
}

/* A knob between the supply and ground is a part of whatever the supply is. */
static void
test_part(void)
{
	static const int32_t supplies[] = { 3300, 3000, 1800 };
	const smlm_device_t *in = contact("P0");

	for (uint32_t i = 0; i < 3; i++) {
		supply_mv = supplies[i];
		pad_mv[2] = supply_mv;
		CHECK(part(in) == 65535);
		pad_mv[2] = supply_mv / 2;
		CHECK(is_near(part(in), 32768, COUNT_OF_PART));
		pad_mv[2] = 0;
		CHECK(part(in) == 0);
	}
	supply_mv = 3300;
}

/* A voltage is the same whatever the supply is. */
static void
test_volts(void)
{
	static const int32_t supplies[] = { 3300, 3000, 1800 };
	const smlm_device_t *in = contact("P1");

	pad_mv[3] = 1500;
	for (uint32_t i = 0; i < 3; i++) {
		supply_mv = supplies[i];
		CHECK(is_near(microvolts(in), 1500000, COUNT_OF_VOLTS));
	}
	supply_mv = 3300;
	pad_mv[3] = 3300;
	CHECK(is_near(microvolts(in), 3300000, COUNT_OF_VOLTS));
	pad_mv[3] = 0;
	CHECK(microvolts(in) == 0);
}

/* What is a little below ground is nothing, and not a great number. */
static void
test_below_ground(void)
{
	const smlm_device_t *in = contact("P2");

	pad_mv[4] = -5;
	CHECK(part(in) == 0 && microvolts(in) == 0);
}

/*
 * A converter that stands still at any step holds no read for good, nor the next one, also
 * where its result comes behind the read.
 */
static void
test_stuck(void)
{
	const smlm_device_t *in = contact("P4");

	pad_mv[28] = 1000;
	for (stuck = NRF_SAADC_EVENT_STARTED; stuck <= NRF_SAADC_EVENT_END; stuck++) {
		CHECK(part(in) == 0 && microvolts(in) == 0);
		*fake_converter.room = -7;
		CHECK(part(in) == 0);
	}
	stuck = NRF_SAADC_EVENT_STOPPED;
	CHECK(is_near(microvolts(in), 1000000, COUNT_OF_VOLTS));
	stuck = -1;
	CHECK(is_near(microvolts(in), 1000000, COUNT_OF_VOLTS));
}

/* A pad has one holder, and two contacts are measured in one program. */
static void
test_holders(void)
{
	smlm_unit_t unit = { 0 };
	char line[256];
	const uint32_t analog = SMLM_KINDS_KIND_Analog_input;

	CHECK(smlm_load_two(&unit, analog, "P0", analog, "P10", line, sizeof(line)) ==
	    SMLM_OK);
	CHECK(smlm_load_two(&unit, analog, "P4", SMLM_KINDS_KIND_Pin_output, "COL1", line,
	    sizeof(line)) == SMLM_ERR_CATALOG);
	CHECK(smlm_load_two(&unit, analog, "P0", SMLM_KINDS_KIND_Pwm_output, "P0", line,
	    sizeof(line)) == SMLM_ERR_CATALOG);
	CHECK(smlm_load_two(&unit, analog, "P0", SMLM_KINDS_KIND_Pwm_output, "P1", line,
	    sizeof(line)) == SMLM_OK);
}

int
main(void)
{
	test_table();
	test_part();
	test_volts();
	test_below_ground();
	test_stuck();
	test_holders();
	return (0);
}
