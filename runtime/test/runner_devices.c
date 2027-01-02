/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The devices of the runners: see runner_devices.h. */

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "devices.h"
#include "load.h"
#include "messages_device.h"
#include "runner_air.h"
#include "runner_bluetooth.h"
#include "runner_color_screen.h"
#include "runner_devices.h"
#include "runner_light.h"
#include "runner_microphone.h"
#include "runner_pulse.h"
#include "runner_radio.h"
#include "runner_sensor.h"
#include "runner_sound.h"
#include "runner_store.h"
#include "runner_streams.h"
#include "smlm_kind_ColorLed_strip.h"
#include "smlm_kind_I2c_device.h"
#include "smlm_kind_Light_row.h"
#include "smlm_kind_Pin_output.h"
#include "smlm_kind_Pulse_line.h"
#include "smlm_kind_Pwm_output.h"
#include "smlm_kind_Samples_input.h"
#include "smlm_kind_Samples_output.h"
#include "smlm_kind_Spi_device.h"
#include "smlm_kind_Store_number.h"
#include "smlm_kind_Stream_reader.h"
#include "smlm_kind_Stream_writer.h"
#include "smlm_kinds.h"

#define	ANALOG_INPUT_ID	{ 0x22, 0x76, 0x6d, 0x49, 0x60, 0x80, 0x26, 0xa1 }
#define	I2C_DEVICE_ID	{ 0x55, 0xfd, 0xb3, 0x2c, 0x05, 0x43, 0x3f, 0xc1 }
#define	LIGHT_ROW_ID	{ 0x02, 0xda, 0x3f, 0xa5, 0x05, 0xb1, 0x4a, 0x13 }
#define	PIN_INPUT_ID	{ 0x94, 0xe3, 0x7c, 0xae, 0x53, 0x34, 0x67, 0xdb }
#define	PIN_OUTPUT_ID	{ 0x0e, 0xff, 0x75, 0x3d, 0xb2, 0x15, 0xf5, 0x22 }
#define	PWM_OUTPUT_ID	{ 0x4c, 0x63, 0xee, 0x04, 0x09, 0x62, 0xaf, 0xcc }
#define	PROBE_ID	{ 0x71, 0xcb, 0x84, 0x6b, 0x72, 0xfb, 0x54, 0x9f }
#define	SPI_DEVICE_ID	{ 0x3c, 0xda, 0xe8, 0x13, 0x4c, 0x52, 0xcf, 0x55 }
#define	TEMPERATURE_SENSOR_ID						\
	{ 0x4f, 0xb0, 0x8e, 0x44, 0x23, 0xbd, 0x6c, 0x32 }
#define	TOUCH_PAD_ID	{ 0x3f, 0x75, 0xe9, 0x8d, 0x02, 0xf4, 0x85, 0x99 }
#define	TAG_ID		{ 0x81, 0xab, 0xf0, 0x07, 0x19, 0x3d, 0x9e, 0xa9 }

enum { ANALOG_INPUT, BLUETOOTH_ADVERTISEMENT, BLUETOOTH_CHARACTERISTIC,
	COLOR_LED_STRIP, I2C_DEVICE, LIGHT_ROW, PACKET_MESSAGES, PACKET_VOICE, PIN_INPUT, PIN_OUTPUT,
	PWM_OUTPUT, PROBE, PULSE_LINE, SAMPLES_INPUT, SAMPLES_OUTPUT, SPI_DEVICE, STORE_BYTES,
	STORE_NUMBER, STREAM_READER, STREAM_WRITER, TAG, TEMPERATURE_SENSOR, TOUCH_PAD, RUNNER_KINDS };

/* Each table is in the order of the operations' names. */
static const smlm_operation_t analog_operations[] = {
	{ .results = 1, .units = 1 },				/* microvolts */
	{ .results = 1, .units = 1 } };				/* read */
static const smlm_operation_t input_operations[] = {
	{ .results = 1, .units = 1 } };
static const smlm_operation_t row_operations[SMLM_KINDS_OPERATIONS_Light_row] = {
	[SMLM_KINDS_OPERATION_Light_row_level] = { .results = 2, .units = 1 },
	[SMLM_KINDS_OPERATION_Light_row_measure] = { .units = 8 },
	[SMLM_KINDS_OPERATION_Light_row_set] = { .arguments = 1, .units = 1 } };
static const smlm_operation_t pin_operations[] = {
	{ .arguments = 1, .units = 1 } };
static const smlm_operation_t pwm_operations[] = {
	{ .arguments = 2, .results = 1, .units = 2 } };
static const smlm_operation_t probe_operations[] = {
	{ .units = 0 },						/* drop */
	{ .results = 2, .form = SMLM_FORM_TAKE_PREFIX, .units = 1 }, /* part */
	{ .arguments = 2, .results = 2, .units = 2 },		/* read */
	{ .results = 2, .units = 0 },				/* ready */
	{ .arguments = 1, .results = 1, .form = SMLM_FORM_FILL,
	    .units = 1 },					/* send */
	{ .units = 0 },						/* stringEqual */
	{ .results = 1, .form = SMLM_FORM_TAKE, .units = 1 },	/* take */
	{ .arguments = 2, .results = 2, .units = 1 } };		/* wide */

static const smlm_operation_t temperature_operations[] = {
	{ .results = 1, .units = 1 } };

/* The pull, a word of three. */
enum { INPUT_PARAMETERS = 1 };
static const smlm_parameter_t input_parameters[INPUT_PARAMETERS] = {
	{ .least = 0, .greatest = 2 } };

/* A part's address, and its speed. */
enum { BUS_PARAMETERS = SMLM_KINDS_PARAMETERS_I2c_device,
	BUS_SPEED = SMLM_KINDS_DEFAULT_I2c_device_speed };
static const smlm_parameter_t bus_parameters[BUS_PARAMETERS] = {
	{ .least = 0x08, .greatest = 0x77, .identity = 1 },
	{ .least = SMLM_KINDS_LEAST_I2c_device_speed,
	    .greatest = SMLM_KINDS_GREATEST_I2c_device_speed } };

static smlm_kind_t runner_kinds[RUNNER_KINDS];

/* A part's clock and its select, whose pad is of this table's output pins. */
static const smlm_parameter_t spi_parameters[SMLM_KINDS_PARAMETERS_Spi_device] = {
	[SMLM_KINDS_PARAMETER_Spi_device_mode] = {
	    .least = SMLM_KINDS_LEAST_Spi_device_mode,
	    .greatest = SMLM_KINDS_GREATEST_Spi_device_mode },
	[SMLM_KINDS_PARAMETER_Spi_device_rate] = {
	    .least = SMLM_KINDS_LEAST_Spi_device_rate,
	    .greatest = SMLM_KINDS_GREATEST_Spi_device_rate },
	[SMLM_KINDS_PARAMETER_Spi_device_select] = {
	    .least = SMLM_KINDS_LEAST_Spi_device_select,
	    .greatest = SMLM_KINDS_GREATEST_Spi_device_select, .identity = 1,
	    .sort = SMLM_SORT_PAD, .pad = &runner_kinds[PIN_OUTPUT],
	    .pad_end = SMLM_KINDS_END_Pin_output_high },
};

/* A line's two pads: the release's own, with their kinds from this table. */
static smlm_parameter_t pulse_parameters[SMLM_KINDS_PARAMETERS_Pulse_line];

/*
 * Those of Bluetooth, of a strip, of messages, of voices, of a line of pulses, of a microphone,
 * of a loudspeaker, of a kept value and of a stream are the release's own rows, copied when
 * devices are made.
 */
static smlm_kind_t runner_kinds[RUNNER_KINDS] = {
	[ANALOG_INPUT] = { .operations = analog_operations,
	    .operation_count = 2, .end_count = 1,
	    .identification = ANALOG_INPUT_ID },
	[I2C_DEVICE] = { .operations = runner_bus_operations,
	    .operation_count = 2, .parameters = bus_parameters,
	    .parameter_count = BUS_PARAMETERS, .end_count = 1,
	    .identification = I2C_DEVICE_ID },
	[PIN_INPUT] = { .operations = input_operations, .operation_count = 1,
	    .parameters = input_parameters,
	    .parameter_count = INPUT_PARAMETERS, .end_count = 1,
	    .identification = PIN_INPUT_ID },
	[LIGHT_ROW] = { .operations = row_operations,
	    .operation_count = SMLM_KINDS_OPERATIONS_Light_row, .end_count = 1,
	    .identification = LIGHT_ROW_ID },
	[PIN_OUTPUT] = { .operations = pin_operations, .operation_count = 1,
	    .end_count = 4, .identification = PIN_OUTPUT_ID },
	[PWM_OUTPUT] = { .operations = pwm_operations, .operation_count = 1,
	    .end_count = 4, .identification = PWM_OUTPUT_ID },
	[PROBE] = { .operations = probe_operations, .operation_count = 8,
	    .end_count = 1, .identification = PROBE_ID },
	[SPI_DEVICE] = { .operations = runner_bus_operations,
	    .operation_count = 2, .parameters = spi_parameters,
	    .parameter_count = SMLM_KINDS_PARAMETERS_Spi_device, .end_count = 1,
	    .identification = SPI_DEVICE_ID },
	[TAG] = { .operations = runner_tag_operations, .operation_count = 1,
	    .end_count = 1, .identification = TAG_ID },
	[TEMPERATURE_SENSOR] = { .operations = temperature_operations,
	    .operation_count = 1, .end_count = 1,
	    .identification = TEMPERATURE_SENSOR_ID },
	[TOUCH_PAD] = { .operations = input_operations, .operation_count = 1,
	    .end_count = 1, .identification = TOUCH_PAD_ID } };

static uint64_t
words(uint32_t first, uint32_t second)
{
	return ((uint64_t)second << 32 | first);
}

static const smlm_process_slot_t *named_slots;

void
runner_name_slots(const smlm_process_slot_t *slots)
{
	named_slots = slots;
}

uint32_t
runner_generation(uint32_t slot)
{
	return (named_slots == NULL ? 0 : named_slots[slot].generation);
}

static void
print_call(void *state, uint32_t operation)
{
	const runner_device_state_t *device = state;

	printf("%" PRIu32 " %" PRIu32 " called %" PRIu32 " %" PRIu32,
	    device->slot, runner_generation(device->slot), device->place, operation);
}

/*
 * A strip.  A frame that was shown is on the wire until a call asks for the
 * strip's frame, which is refused: the wire then has it whole, and the strip
 * signals.  A panel is never busy, as a board's is not for a program that waits
 * between two frames.
 */
enum { STRIP_PIXELS = 4 };

static uint64_t
strip_length(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	const runner_device_state_t *device = state;

	(void)a;
	(void)b;
	(void)c;
	print_call(state, 0);
	printf(" = %" PRIu32 "\n", device->pixels);
	return (device->pixels);
}

static bool
strip_refuses(runner_device_state_t *device)
{
	if (!device->out)
		return (false);
	device->out = false;
	smlm_device_ready(device->ready);
	return (true);
}

static uint64_t
strip_set(void *state, uint32_t index, uint32_t color, uint32_t c)
{
	runner_device_state_t *device = state;
	const uint32_t status = strip_refuses(device) ? 1 :
	    index < device->pixels ? 0 : 2;

	(void)c;
	print_call(state, 1);
	printf(" %" PRId32 " %" PRIu32 " = %" PRIu32 "\n", (int32_t)index,
	    color, status);
	return (status);
}

static uint64_t
strip_show(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	runner_device_state_t *device = state;
	const uint32_t status = strip_refuses(device) ? 1 : 0;

	(void)a;
	(void)b;
	(void)c;
	if (status == 0)
		device->out = !device->is_panel;
	print_call(state, 2);
	printf(" = %" PRIu32 "\n", status);
	return (status);
}

static uint64_t
pin_set(void *state, uint32_t on, uint32_t b, uint32_t c)
{
	const runner_device_state_t *device = state;

	(void)b;
	(void)c;
	print_call(state, 0);
	printf(" %" PRIu32 " =\n", on);
	if (device->tells_screen)
		runner_color_screen_line(on != 0);
	return (0);
}

/* The hands on the inputs, as runner_hands() is told them. */
static const char	*hands = "";

bool
runner_hands(const char *text)
{
	const char *at = text;
	bool counts = false;

	hands = text;
	for (;; at++) {
		const size_t digits = strspn(at, "0123456789");

		at += digits;
		if (digits == 0)
			return (false);
		if (*at == '\0')
			return (counts);
		if (*at != (counts ? ',' : ':') && !(counts && *at == '/'))
			return (false);
		counts = *at != '/';
	}
}

/* What the hand on this device does, by its place in its process, or NULL. */
static const char *
hand_on(const runner_device_state_t *device)
{
	const char *hand;
	char *counts;

	for (hand = hands; hand != NULL; hand = strchr(counts, '/')) {
		hand += *hand == '/';
		if (strtoul(hand, &counts, 10) == device->place &&
		    *counts == ':')
			return (counts + 1);
	}
	return (NULL);
}

/*
 * The counts of the hand on a button that joins its pin to ground, pulled up.  Where
 * no hand is stated for it, it is pressed behind the first read, let go behind the
 * second, and so on for five changes.
 */
static const char *
counts_of(const runner_device_state_t *device)
{
	const char *counts = hand_on(device);

	return (counts != NULL ? counts : "1,1,1,1,1");
}

/* Whether the button is held at a look, the first being number 0. */
static bool
is_held(const char *counts, uint32_t look)
{
	unsigned long before = 0;
	bool held = false;
	char *end;

	for (;; held = !held, counts = end + 1) {
		before += strtoul(counts, &end, 10);
		if (look < before)
			return (held);
		if (*end != ',')
			return (!held);
	}
}

static uint64_t
input_read(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	runner_device_state_t *device = state;
	const char *counts = counts_of(device);
	const bool held = is_held(counts, device->serial++);

	(void)a;
	(void)b;
	(void)c;
	print_call(state, 0);
	printf(" = %d\n", !held);
	if (is_held(counts, device->serial) != held)
		smlm_device_ready(device->ready);
	return (!held);
}

/* A finger on a pad, as a hand on a button. */
static uint64_t
touch_down(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	runner_device_state_t *device = state;
	const char *counts = counts_of(device);
	const bool held = is_held(counts, device->serial++);

	(void)a;
	(void)b;
	(void)c;
	print_call(state, 0);
	printf(" = %d\n", held);
	if (is_held(counts, device->serial) != held)
		smlm_device_ready(device->ready);
	return (held);
}

/*
 * A hand's reading of this number, the first being 0, or its last.  One past the
 * supply reads as the supply.
 */
static uint32_t
reading_of(const char *readings, uint32_t number)
{
	char *end;
	unsigned long reading = strtoul(readings, &end, 10);

	for (; number > 0 && *end == ','; number--)
		reading = strtoul(end + 1, &end, 10);
	return (reading < UINT16_MAX ? (uint32_t)reading : UINT16_MAX);
}

static uint64_t
row_set(void *state, uint32_t high, uint32_t b, uint32_t c)
{
	runner_device_state_t *device = state;

	(void)b;
	(void)c;
	device->out = false;
	print_call(state, SMLM_KINDS_OPERATION_Light_row_set);
	printf(" %" PRIu32 " =\n", high);
	return (0);
}

static uint64_t
row_measure(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	runner_device_state_t *device = state;

	(void)a;
	(void)b;
	(void)c;
	device->out = true;
	print_call(state, SMLM_KINDS_OPERATION_Light_row_measure);
	printf(" =\n");
	return (0);
}

/*
 * The light on a row, which is over at once.  A hand is the room's: what it does is the
 * level of each measurement.  Where none is stated, bright and dark take turns, two
 * measurements each.
 */
static uint64_t
row_level(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	runner_device_state_t *device = state;
	const char *readings = hand_on(device);
	uint32_t level = 0, status = SMLM_KINDS_ERROR_Light_row_level_Empty;

	(void)a;
	(void)b;
	(void)c;
	if (device->out) {
		level = readings != NULL ? reading_of(readings, device->serial) :
		    device->serial / 2 % 2 == 0 ? 200 : 5;
		level = level < 255 ? level : 255;
		device->serial++;
		device->out = false;
		status = 0;
	}
	print_call(state, SMLM_KINDS_OPERATION_Light_row_level);
	printf(" = %" PRIu32 " %" PRIu32 "\n", status, level);
	return (words(status, level));
}

/*
 * A potentiometer on a supply of 3.3 V, which stands where its hand has it at each
 * conversion.  Where no hand is stated for it, it goes from one end of its way to the
 * other in six steps and back to the start, each place being held for two conversions.
 */
static uint64_t
analog_answer(void *state, uint32_t operation, uint32_t full)
{
	runner_device_state_t *device = state;
	const uint32_t number = device->serial++;
	const char *readings = hand_on(device);
	uint32_t answer;

	if (readings != NULL)
		answer = (uint32_t)((uint64_t)full *
		    reading_of(readings, number) / UINT16_MAX);
	else
		answer = (uint32_t)((uint64_t)full * (number / 2 % 7) / 6);
	print_call(state, operation);
	printf(" = %" PRIu32 "\n", answer);
	return (answer);
}

static uint64_t
analog_microvolts(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	(void)a;
	(void)b;
	(void)c;
	return (analog_answer(state, 0, 3300000));
}

static uint64_t
analog_read(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	(void)a;
	(void)b;
	(void)c;
	return (analog_answer(state, 1, UINT16_MAX));
}

/* Whether an output makes a wave, as a port's arithmetic says or as here. */
#ifdef SMLM_RUNNER_WAVES
#include SMLM_RUNNER_WAVES
#else
/* As a counter of 8 ns to a count that makes periods up to a second. */
static bool
runner_wave_made(uint32_t period, uint32_t high)
{
	(void)high;
	return (period >= 1000 && period <= 1000000000);
}
#endif

static uint64_t
pwm_set(void *state, uint32_t first, uint32_t second, uint32_t c)
{
	const int32_t period = (int32_t)first, high = (int32_t)second;
	const uint32_t status = high >= 0 && high <= period &&
	    runner_wave_made(first, second) ? 0 : 1;

	(void)c;
	print_call(state, 0);
	printf(" %" PRId32 " %" PRId32 " = %" PRIu32 "\n", period, high, status);
	return (status);
}

/* The probe signals. */
static uint64_t
probe_drop(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	const runner_device_state_t *device = state;

	(void)a;
	(void)b;
	(void)c;
	print_call(state, 0);
	puts(" =");
	smlm_device_ready(device->ready);
	return (0);
}

static uint64_t
probe_named(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	(void)a;
	(void)b;
	(void)c;
	print_call(state, 5);
	puts(" =");
	return (0);
}

/*
 * Channel 7 has a reading and 8 is busy; another has lost some.  The words that
 * carry a narrow scalar have bits above it, which the program must not see.
 */
static uint64_t
probe_read(void *state, uint32_t channel, uint32_t fresh, uint32_t c)
{
	const uint32_t status = channel == 7 ? 0 : channel == 8 ? 1 : 2;
	const uint32_t carried = status == 0 ? 0x7f9 : 0x105;

	(void)c;
	print_call(state, 2);
	printf(" %" PRIu32 " %" PRIu32 " = %" PRIu32 " %" PRIu32 "\n", channel,
	    fresh, status, carried);
	return (words(status, carried));
}

static uint64_t
probe_ready(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	(void)a;
	(void)b;
	(void)c;
	print_call(state, 3);
	puts(" = 2 65539");
	return (words(2, 65539));
}

static uint64_t
probe_wide(void *state, uint32_t low, uint32_t high, uint32_t c)
{
	const uint64_t value = words(low, high);

	(void)c;
	print_call(state, 7);
	printf(" %" PRIu64 " = %" PRIu64 "\n", value, value + 1);
	return (value + 1);
}

/* No image that is admitted calls it. */
static uint64_t
never(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	(void)a;
	(void)b;
	(void)c;
	print_call(state, UINT32_MAX);
	puts(" = a scoped operation was called");
	return (0);
}

/* The functions of the probe's scoped operations, which lend nothing. */
static uint64_t
open_never(void *state, uint32_t a, uint32_t b, uint32_t c, smlm_lent_t *lent)
{
	(void)lent;
	(void)never(state, a, b, c);
	return (1);
}

static void
close_never(void *state, uint32_t count)
{
	(void)never(state, count, 0, 0);
}

static void
discard_never(void *state)
{
	(void)never(state, 0, 0, 0);
}

static void
reset(void *state, uint32_t end)
{
	runner_device_state_t *device = state;

	(void)end;
	device->out = false;
}

/* A pin that is driven and an output of waves have the same ends. */
static_assert((int)SMLM_KINDS_END_Pin_output_high ==
    (int)SMLM_KINDS_END_Pwm_output_high);
static_assert((int)SMLM_KINDS_END_Pin_output_hold ==
    (int)SMLM_KINDS_END_Pwm_output_hold);
static_assert((int)SMLM_KINDS_END_Pin_output_low ==
    (int)SMLM_KINDS_END_Pwm_output_low);
static_assert((int)SMLM_KINDS_END_Pin_output_release ==
    (int)SMLM_KINDS_END_Pwm_output_release);

static bool
is_output(uint32_t kind)
{
	return (kind == PIN_OUTPUT || kind == PWM_OUTPUT);
}

/* Of an output, whose end is the one that its line states. */
static void
output_reset(void *state, uint32_t end)
{
	static const char *const names[] = {
		[SMLM_KINDS_END_Pin_output_high] = "high",
		[SMLM_KINDS_END_Pin_output_hold] = "hold",
		[SMLM_KINDS_END_Pin_output_low] = "low",
		[SMLM_KINDS_END_Pin_output_release] = "release",
	};
	runner_device_state_t *device = state;

	printf("%" PRIu32 " 0 left %" PRIu32 " %s\n", device->slot,
	    device->place, names[end]);
	device->out = false;
}

static void
configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	runner_device_state_t *device = storage != NULL ? storage : state;

	(void)parameters;
	(void)strings;
	(void)end;
	/* The entry's own state says which device it is. */
	if (storage != NULL)
		*device = *(const runner_device_state_t *)state;
	device->ready = ready;
}

/*
 * What an entry here admits: the first end policy of its kind, and of an output every
 * one.
 */
static const uint8_t first_end[] = { 1 };
static const uint8_t output_ends[SMLM_KINDS_ENDS_Pin_output] = {
	SMLM_KINDS_END_Pin_output_high, SMLM_KINDS_END_Pin_output_hold,
	SMLM_KINDS_END_Pin_output_low, SMLM_KINDS_END_Pin_output_release,
};

/* The radio's lines are judged together, as a board judges them. */
enum { PLAIN_UNIT, RADIO_UNIT, SELECT_UNIT, LISTENED_UNIT, TRIGGER_UNIT,
	SCREEN_SELECT_UNIT, KEPT_UNIT, RUNNER_UNITS };
static const smlm_unit_t runner_units[RUNNER_UNITS] = {
	[RADIO_UNIT] = { .check = runner_bluetooth_check },
	[KEPT_UNIT] = { .check = runner_store_check } };

/* A chip that warms by 0.625 degrees a reading, from 1.25 below zero on. */
static uint64_t
temperature_read(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	runner_device_state_t *device = state;
	const int32_t answer = -1250 + 625 * (int32_t)device->serial++;

	(void)a;
	(void)b;
	(void)c;
	print_call(state, 0);
	printf(" = %" PRId32 "\n", answer);
	return ((uint32_t)answer);
}

/*
 * A strip here: the usual order, and a count of pixels of its own.  An entry admits as
 * many as a panel may have, for which the engine's memory then has room.
 */
static int64_t strip_values[RUNNER_DEVICES][SMLM_KINDS_PARAMETERS_ColorLed_strip];
static const smlm_range_t strip_admits[SMLM_KINDS_PARAMETERS_ColorLed_strip] = {
	[SMLM_KINDS_PARAMETER_ColorLed_strip_order] = {
	    SMLM_KINDS_WORD_ColorLed_strip_order_default,
	    SMLM_KINDS_WORD_ColorLed_strip_order_default },
	[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = {
	    SMLM_KINDS_LEAST_ColorLed_strip_pixels,
	    SMLM_KINDS_GREATEST_ColorLed_strip_pixels },
};

/* The storage of a strip: its state, and a frame of four bytes for a pixel. */
static const smlm_storage_t strip_storage = {
	.fixed = sizeof(runner_device_state_t), .each = sizeof(uint32_t),
	.counted = SMLM_KINDS_PARAMETER_ColorLed_strip_pixels
};

/* A button here: pulled up. */
static const int64_t input_values[INPUT_PARAMETERS] = { 2 };
static const smlm_range_t input_admits[INPUT_PARAMETERS] = { { 2, 2 } };

/* A sensor of temperature here, and the part that keeps what it is told. */
static const int64_t bus_values[BUS_PARAMETERS] = { 0x48, BUS_SPEED };
static int64_t sensor_values[RUNNER_DEVICES][BUS_PARAMETERS];
static const smlm_range_t bus_admits[BUS_PARAMETERS] = { { 0x48, 0x48 },
	{ BUS_SPEED, BUS_SPEED } };
static const smlm_range_t sensor_admits[BUS_PARAMETERS] = {
	{ RUNNER_LIGHT_ADDRESS, RUNNER_AIR_ADDRESS },
	{ BUS_SPEED, BUS_SPEED } };

/* A stream here, which is no wire. */
static_assert(SMLM_KINDS_DEFAULT_Stream_reader_baud ==
    SMLM_KINDS_DEFAULT_Stream_writer_baud);
static const int64_t stream_values[] = { SMLM_KINDS_DEFAULT_Stream_reader_baud };
static const smlm_range_t stream_admits[] = {
	{ SMLM_KINDS_DEFAULT_Stream_reader_baud,
	    SMLM_KINDS_DEFAULT_Stream_reader_baud } };

/*
 * A part on an SPI bus here, and the color screen: their selects are entries behind all
 * others.
 */
static int64_t spi_values[SMLM_KINDS_PARAMETERS_Spi_device] = {
	[SMLM_KINDS_PARAMETER_Spi_device_rate] = 1000000,
};
static int64_t screen_values[SMLM_KINDS_PARAMETERS_Spi_device] = {
	[SMLM_KINDS_PARAMETER_Spi_device_rate] = 1000000,
};
static const smlm_range_t spi_admits[SMLM_KINDS_PARAMETERS_Spi_device] = {
	[SMLM_KINDS_PARAMETER_Spi_device_mode] = { 0, 0 },
	[SMLM_KINDS_PARAMETER_Spi_device_rate] = { 1000000, 1000000 },
	[SMLM_KINDS_PARAMETER_Spi_device_select] = {
	    SMLM_KINDS_LEAST_Spi_device_select,
	    SMLM_KINDS_GREATEST_Spi_device_select },
};

/*
 * A line of pulses here: its pads are entries behind all others, whatever its line
 * of the project file names, and it has a trigger where that states one.
 */
static int64_t pulse_values[SMLM_KINDS_PARAMETERS_Pulse_line];
static const smlm_range_t pulse_admits[SMLM_KINDS_PARAMETERS_Pulse_line] = {
	[SMLM_KINDS_PARAMETER_Pulse_line_line] = {
	    SMLM_KINDS_LEAST_Pulse_line_line,
	    SMLM_KINDS_GREATEST_Pulse_line_line },
	[SMLM_KINDS_PARAMETER_Pulse_line_trigger] = {
	    SMLM_KINDS_LEAST_Pulse_line_trigger,
	    SMLM_KINDS_GREATEST_Pulse_line_trigger },
};

static const int64_t messages_values[SMLM_KINDS_PARAMETERS_Packet_messages] = {
	[SMLM_KINDS_PARAMETER_Packet_messages_group] = RUNNER_RADIO_GROUP
};
static const int64_t voice_values[SMLM_KINDS_PARAMETERS_Packet_voice] = {
	[SMLM_KINDS_PARAMETER_Packet_voice_group] = RUNNER_RADIO_GROUP
};

/* What the binding of a kind states, and what an entry of it admits. */
static const struct {
	const int64_t		*values;
	const smlm_range_t	*admits;
} runner_parameters[RUNNER_KINDS] = {
	[COLOR_LED_STRIP] = { NULL, strip_admits },
	[I2C_DEVICE] = { bus_values, bus_admits },
	[PACKET_MESSAGES] = { messages_values, smlm_messages_admits },
	[PACKET_VOICE] = { voice_values, smlm_voice_messages_admits },
	[PIN_INPUT] = { input_values, input_admits },
	[PULSE_LINE] = { pulse_values, pulse_admits },
	[SPI_DEVICE] = { spi_values, spi_admits },
	[STREAM_READER] = { stream_values, stream_admits },
	[STREAM_WRITER] = { stream_values, stream_admits },
};

static smlm_device_call_t *const analog_calls[] = { analog_microvolts,
    analog_read };
static smlm_device_call_t *const strip_calls[] = { strip_length, strip_set,
	strip_show };
static smlm_device_call_t *const input_calls[] = { input_read };
static smlm_device_call_t *const pin_calls[] = { pin_set };
static smlm_device_call_t *const row_calls[SMLM_KINDS_OPERATIONS_Light_row] = {
	[SMLM_KINDS_OPERATION_Light_row_level] = row_level,
	[SMLM_KINDS_OPERATION_Light_row_measure] = row_measure,
	[SMLM_KINDS_OPERATION_Light_row_set] = row_set };
static smlm_device_call_t *const pwm_calls[] = { pwm_set };
static smlm_device_call_t *const probe_calls[] = { probe_drop, never,
	probe_read, probe_ready, never, probe_named, never, probe_wide };
static smlm_device_call_t *const temperature_calls[] = { temperature_read };
static smlm_device_call_t *const touch_calls[] = { touch_down };
#define	NEVER_LENDS							\
	{ .open = open_never, .close = close_never, .discard = discard_never }
static const smlm_scope_t probe_scopes[] = { [1] = NEVER_LENDS,
	[4] = NEVER_LENDS, [6] = NEVER_LENDS, [7] = { .open = NULL } };
static smlm_device_call_t *const *const runner_calls[RUNNER_KINDS] = {
	[ANALOG_INPUT] = analog_calls, [COLOR_LED_STRIP] = strip_calls,
	[LIGHT_ROW] = row_calls, [PIN_INPUT] = input_calls, [PIN_OUTPUT] = pin_calls,
	[I2C_DEVICE] = runner_bus_calls, [PWM_OUTPUT] = pwm_calls,
	[PROBE] = probe_calls, [PULSE_LINE] = runner_pulse_calls,
	[SPI_DEVICE] = runner_bus_calls,
	[STREAM_READER] = runner_reader_calls,
	[STREAM_WRITER] = runner_writer_calls, [TAG] = runner_tag_calls,
	[TEMPERATURE_SENSOR] = temperature_calls, [TOUCH_PAD] = touch_calls };
static const smlm_scope_t *const runner_scopes[RUNNER_KINDS] = {
	[I2C_DEVICE] = runner_bus_scopes, [PROBE] = probe_scopes,
	[PULSE_LINE] = runner_pulse_scopes, [SPI_DEVICE] = runner_spi_scopes,
	[STREAM_READER] = runner_reader_scopes,
	[STREAM_WRITER] = runner_writer_scopes, [TAG] = runner_tag_scopes };

/* The end policy that the need's line states, for an output, also of sound, or the first. */
static uint32_t
end_of(const smlm_need_t *need, uint32_t kind)
{
	smlm_request_t request;

	return ((is_output(kind) || kind == SAMPLES_OUTPUT) &&
	    smlm_request_of(need, &request) ? request.end_policy : 1);
}

/*
 * The address of the need's line where it is one of the part that keeps what it is
 * told, or SMLM_NONE.
 */
static uint32_t
sensor_address(const smlm_need_t *need, uint32_t kind)
{
	smlm_request_t request;
	uint32_t address;

	if (kind != I2C_DEVICE || !smlm_request_of(need, &request) ||
	    request.value_count != BUS_PARAMETERS)
		return (SMLM_NONE);
	address = (uint32_t)smlm_load_le(request.values,
	    SMLM_IMAGE_REQUEST_VALUE_SIZE);
	return (runner_is_sensor(address) ? address : SMLM_NONE);
}

static bool
is_text(const uint8_t *bytes, uint32_t count, const char *text)
{
	return (count == strlen(text) && memcmp(bytes, text, count) == 0);
}

/* Whether the need's line is that of the color screen: its select is a request's one string. */
static bool
is_color_screen(const smlm_need_t *need, uint32_t kind)
{
	smlm_request_t request;

	return (kind == SPI_DEVICE && smlm_request_of(need, &request) &&
	    is_text(request.strings, request.strings_bytes, RUNNER_SCREEN_SELECT));
}

/* Whether the need's line is an output that says to that screen what a byte is. */
static bool
is_screen_line(const smlm_need_t *need, uint32_t kind)
{
	smlm_request_t request;

	return (kind == PIN_OUTPUT && smlm_request_of(need, &request) &&
	    is_text(request.asked, request.asked_bytes, RUNNER_SCREEN_LINE));
}

/* The pixels that the need's line states of a panel, or 0 of another strip. */
static uint32_t
panel_pixels(const smlm_need_t *need)
{
	smlm_request_t request;

	if (!smlm_request_of(need, &request) ||
	    !is_text(request.asked, request.asked_bytes, RUNNER_PANEL) ||
	    request.value_count != SMLM_KINDS_PARAMETERS_ColorLed_strip)
		return (0);
	return ((uint32_t)smlm_load_le(request.values +
	    SMLM_IMAGE_REQUEST_VALUE_SIZE *
	    SMLM_KINDS_PARAMETER_ColorLed_strip_pixels,
	    SMLM_IMAGE_REQUEST_VALUE_SIZE));
}

/* Makes the device and the binding at a place those of the need's strip. */
static void
bind_strip(runner_devices_t *d, uint32_t at, const smlm_need_t *need)
{
	const uint32_t of_panel = panel_pixels(need);
	runner_device_state_t *state = &d->states[at];
	int64_t *values = strip_values[at];

	state->is_panel = of_panel != 0;
	state->pixels = state->is_panel ? of_panel : STRIP_PIXELS;
	values[SMLM_KINDS_PARAMETER_ColorLed_strip_order] =
	    SMLM_KINDS_WORD_ColorLed_strip_order_default;
	values[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = state->pixels;
	d->devices[at].storage = strip_storage;
	d->bindings[at].parameters = values;
}

/* The one microphone records by the codec that the need's line names, or by the kind's own. */
static void
bind_microphone(runner_devices_t *d, uint32_t at, const smlm_need_t *need)
{
	static int64_t values[SMLM_KINDS_PARAMETERS_Samples_input];
	smlm_request_t request;

	values[SMLM_KINDS_PARAMETER_Samples_input_codec] = SMLM_KINDS_DEFAULT_Samples_input_codec;
	if (smlm_request_of(need, &request) &&
	    request.value_count == SMLM_KINDS_PARAMETERS_Samples_input)
		values[SMLM_KINDS_PARAMETER_Samples_input_codec] = (int64_t)smlm_load_le(
		    request.values + SMLM_IMAGE_REQUEST_VALUE_SIZE *
		    SMLM_KINDS_PARAMETER_Samples_input_codec, SMLM_IMAGE_REQUEST_VALUE_SIZE);
	d->bindings[at].parameters = values;
}

/* Whether the need's line of pulses states a trigger, whose name then has bytes. */
static bool
states_trigger(const smlm_need_t *need)
{
	smlm_request_t request;

	return (smlm_request_of(need, &request) &&
	    request.value_count == SMLM_KINDS_PARAMETERS_Pulse_line &&
	    (uint32_t)smlm_load_le(request.values + SMLM_IMAGE_REQUEST_VALUE_SIZE *
	    SMLM_KINDS_PARAMETER_Pulse_line_trigger,
	    SMLM_IMAGE_REQUEST_VALUE_SIZE) != 0);
}

static uint32_t
class_needs(const smlm_sections_t *sections, uint32_t index)
{
	return (smlm_class_at(sections, index).needs);
}

/* The entries of Bluetooth and STORE, behind the others, which requests may name. */
static void
add_requested(runner_devices_t *d, uint32_t at)
{
	for (uint32_t i = 0; i < RUNNER_REQUESTED_ENTRIES; i++) {
		const bool is_radio = i < RUNNER_BLUETOOTH_ENTRIES;
		const smlm_device_t *entry = is_radio ? &runner_bluetooth[i] :
		    &runner_store[i - RUNNER_BLUETOOTH_ENTRIES];

		d->devices[at + i] = *entry;
		/* An entry's kind is a row of the table that is configured. */
		d->devices[at + i].kind = smlm_kind_identified(runner_kinds,
		    RUNNER_KINDS, entry->kind->identification);
		d->devices[at + i].unit = is_radio ? RADIO_UNIT : KEPT_UNIT;
		d->entries[i] = at + i;
	}
}

/*
 * The entries of the pads, from at on: a select, one that is listened to, as an
 * output and as an input, a trigger, and the select of the color screen.
 */
enum { SELECT, LISTENED, LISTENED_AS_INPUT, TRIGGER, SCREEN_SELECT };
static_assert(SCREEN_SELECT + 1 == RUNNER_PADS);

static void
add_pads(runner_devices_t *d, uint32_t at)
{
	static runner_device_state_t states[RUNNER_PADS];
	static const uint8_t listened_ends[] = {
	    SMLM_KINDS_END_Pin_output_release };
	static const uint8_t trigger_ends[] = { SMLM_KINDS_END_Pin_output_low };
	const smlm_device_t output = { .kind = &runner_kinds[PIN_OUTPUT],
	    .calls = pin_calls, .reset = reset, .configure = configure,
	    .end_count = 1, .places = 1 };
	smlm_device_t *pads = &d->devices[at];

	for (uint32_t i = 0; i < RUNNER_PADS; i++) {
		pads[i] = output;
		pads[i].state = &states[i];
	}
	pads[SELECT].name = "SELECT";
	pads[SELECT].ends = first_end;
	pads[SELECT].unit = SELECT_UNIT;
	pads[LISTENED].name = "LISTENED";
	pads[LISTENED].ends = listened_ends;
	pads[LISTENED].unit = LISTENED_UNIT;
	pads[LISTENED_AS_INPUT].kind = &runner_kinds[PIN_INPUT];
	pads[LISTENED_AS_INPUT].calls = input_calls;
	pads[LISTENED_AS_INPUT].name = pads[LISTENED].name;
	pads[LISTENED_AS_INPUT].admits = input_admits;
	pads[LISTENED_AS_INPUT].ends = first_end;
	pads[LISTENED_AS_INPUT].unit = LISTENED_UNIT;
	pads[TRIGGER].name = "TRIGGER";
	pads[TRIGGER].ends = trigger_ends;
	pads[TRIGGER].unit = TRIGGER_UNIT;
	pads[SCREEN_SELECT].name = RUNNER_SCREEN_SELECT;
	pads[SCREEN_SELECT].ends = first_end;
	pads[SCREEN_SELECT].unit = SCREEN_SELECT_UNIT;
	spi_values[SMLM_KINDS_PARAMETER_Spi_device_select] = at + SELECT;
	screen_values[SMLM_KINDS_PARAMETER_Spi_device_select] = at + SCREEN_SELECT;
	pulse_values[SMLM_KINDS_PARAMETER_Pulse_line_line] = at + LISTENED;
	if (pulse_values[SMLM_KINDS_PARAMETER_Pulse_line_trigger] != SMLM_NONE)
		pulse_values[SMLM_KINDS_PARAMETER_Pulse_line_trigger] = at + TRIGGER;
}

/* The kind of a line of pulses, its pads being of this table's pins. */
static void
add_pulse_line(void)
{
	smlm_kind_t *kind = &runner_kinds[PULSE_LINE];

	*kind = smlm_kinds_table[SMLM_KINDS_KIND_Pulse_line];
	for (uint32_t i = 0; i < SMLM_KINDS_PARAMETERS_Pulse_line; i++) {
		pulse_parameters[i] = kind->parameters[i];
		pulse_parameters[i].pad = &runner_kinds[PIN_OUTPUT];
		if (pulse_parameters[i].input != NULL)
			pulse_parameters[i].input = &runner_kinds[PIN_INPUT];
	}
	kind->parameters = pulse_parameters;
}

bool
runner_devices_of(const smlm_sections_t *sections, runner_devices_t *d,
    smlm_config_t *cfg)
{
	smlm_sections_t judged = *sections;
	smlm_app_figures_t app;
	smlm_refusal_t refusal;
	uint32_t slot = 0, need_at = 0, at = 0, characteristics = 0, values = 0;
	bool select_held = false, pulse_held = false;
	bool screen_held = false, sound_held = false, microphone_held = false;
	bool radio_held = false, voice_held = false;

	memset(sensor_values, 0, sizeof(sensor_values));
	runner_kinds[BLUETOOTH_ADVERTISEMENT] =
	    smlm_kinds_table[SMLM_KINDS_KIND_Bluetooth_advertisement];
	runner_kinds[BLUETOOTH_CHARACTERISTIC] =
	    smlm_kinds_table[SMLM_KINDS_KIND_Bluetooth_characteristic];
	runner_kinds[COLOR_LED_STRIP] =
	    smlm_kinds_table[SMLM_KINDS_KIND_ColorLed_strip];
	runner_kinds[PACKET_MESSAGES] =
	    smlm_kinds_table[SMLM_KINDS_KIND_Packet_messages];
	runner_kinds[PACKET_VOICE] =
	    smlm_kinds_table[SMLM_KINDS_KIND_Packet_voice];
	add_pulse_line();
	runner_kinds[SAMPLES_INPUT] =
	    smlm_kinds_table[SMLM_KINDS_KIND_Samples_input];
	runner_kinds[SAMPLES_OUTPUT] =
	    smlm_kinds_table[SMLM_KINDS_KIND_Samples_output];
	runner_kinds[STORE_BYTES] =
	    smlm_kinds_table[SMLM_KINDS_KIND_Store_bytes];
	runner_kinds[STORE_NUMBER] =
	    smlm_kinds_table[SMLM_KINDS_KIND_Store_number];
	runner_kinds[STREAM_READER] =
	    smlm_kinds_table[SMLM_KINDS_KIND_Stream_reader];
	runner_kinds[STREAM_WRITER] =
	    smlm_kinds_table[SMLM_KINDS_KIND_Stream_writer];
	judged.kinds = runner_kinds;
	judged.kind_count = RUNNER_KINDS;
	if (!smlm_quotas_stated(&judged, &app, &refusal) ||
	    app.need_count > RUNNER_DEVICES)
		return (false);
	for (uint32_t c = 0; c < sections->class_count; c++) {
		for (uint32_t place = 0; place < class_needs(sections, c);
		    place++, need_at++) {
			const smlm_need_t need =
			    smlm_need_at(sections, &app, need_at);
			const smlm_kind_t *kind = smlm_kind_identified(
			    runner_kinds, RUNNER_KINDS, need.kind);
			const runner_device_state_t held = { .slot = slot,
			    .place = place };
			uint32_t of, address;
			bool is_screen;

			if (kind == NULL ||
			    need.name_bytes >= sizeof(d->fields[at]))
				return (false);
			of = (uint32_t)(kind - runner_kinds);
			/* These are bound by their requests, in this order. */
			if (of == BLUETOOTH_CHARACTERISTIC) {
				if (characteristics ==
				    SMLM_BLUETOOTH_CHARACTERISTIC_PLACES)
					return (false);
				runner_characteristics[characteristics++] = held;
				continue;
			}
			if (of == BLUETOOTH_ADVERTISEMENT) {
				runner_advertisement.device = held;
				continue;
			}
			if (of == STORE_BYTES || of == STORE_NUMBER) {
				if (!runner_store_hold(values++, &held))
					return (false);
				continue;
			}
			is_screen = is_color_screen(&need, of);
			if ((of == SPI_DEVICE && (is_screen ? screen_held : select_held)) ||
			    (of == PULSE_LINE && pulse_held) ||
			    (of == PACKET_MESSAGES && radio_held) ||
			    (of == PACKET_VOICE && voice_held) ||
			    (of == SAMPLES_INPUT && microphone_held) ||
			    (of == SAMPLES_OUTPUT && sound_held))
				return (false);
			screen_held = screen_held || is_screen;
			select_held = select_held || (of == SPI_DEVICE && !is_screen);
			pulse_held = pulse_held || of == PULSE_LINE;
			radio_held = radio_held || of == PACKET_MESSAGES;
			voice_held = voice_held || of == PACKET_VOICE;
			microphone_held = microphone_held || of == SAMPLES_INPUT;
			sound_held = sound_held || of == SAMPLES_OUTPUT;
			memset(d->fields[at], 0, sizeof(d->fields[at]));
			memcpy(d->fields[at], need.name, need.name_bytes);
			d->ready[at] = (smlm_ready_t){ 0 };
			d->states[at] = held;
			d->states[at].tells_screen = is_screen_line(&need, of);
			d->devices[at] = (smlm_device_t){ .kind = kind,
			    .calls = runner_calls[of],
			    .scopes = runner_scopes[of],
			    .reset = is_output(of) ? output_reset : reset,
			    .configure = configure,
			    .state = &d->states[at], .ready = &d->ready[at],
			    .name = d->names[at],
			    .admits = runner_parameters[of].admits,
			    .ends = is_output(of) ? output_ends : first_end,
			    .end_count = is_output(of) ?
			    SMLM_KINDS_ENDS_Pin_output : 1,
			    .places = 1 };
			(void)snprintf(d->names[at], sizeof(d->names[at]),
			    "D%" PRIu32, at);
			d->bindings[at] = (smlm_binding_t){
			    .field = d->fields[at], .owner = c,
			    .parameters = runner_parameters[of].values,
			    .parameter_count = kind->parameter_count,
			    .device = at, .end = end_of(&need, of) };
			if (of == COLOR_LED_STRIP)
				bind_strip(d, at, &need);
			if (of == PACKET_MESSAGES || of == PACKET_VOICE)
				runner_radio_of(&held, of == PACKET_VOICE,
				    &d->devices[at]);
			if (of == SAMPLES_INPUT) {
				bind_microphone(d, at, &need);
				runner_microphone_of(&held, &d->devices[at]);
			}
			if (of == SAMPLES_OUTPUT)
				runner_sound_of(&held, &d->devices[at]);
			address = sensor_address(&need, of);
			if (address != SMLM_NONE) {
				for (uint32_t i = 0; i < at; i++)
					if (sensor_values[i][0] == address)
						return (false);
				d->devices[at].scopes = runner_sensor_scopes;
				d->devices[at].admits = sensor_admits;
				d->devices[at].reset = runner_sensor_reset;
				d->devices[at].state =
				    runner_sensor_of(&d->states[at], address);
				sensor_values[at][0] = address;
				sensor_values[at][1] = BUS_SPEED;
				d->bindings[at].parameters = sensor_values[at];
			}
			if (is_screen) {
				d->devices[at].scopes = runner_color_screen_scopes;
				d->devices[at].reset = runner_color_screen_reset;
				d->devices[at].state = runner_color_screen_of(&d->states[at]);
				d->bindings[at].parameters = screen_values;
			}
			if (of == PULSE_LINE) {
				const bool has_trigger = states_trigger(&need);

				d->devices[at].reset = runner_pulse_reset;
				d->devices[at].state = runner_pulse_of(
				    &d->states[at], has_trigger);
				pulse_values[SMLM_KINDS_PARAMETER_Pulse_line_trigger] =
				    has_trigger ? 0 : SMLM_NONE;
			}
			at++;
		}
		if (smlm_class_at(sections, c).start > 0)
			slot += smlm_class_at(sections, c).slots;
	}
	d->need_count = app.need_count;
	if (app.need_count == 0)
		return (true);
	add_requested(d, at);
	add_pads(d, at + RUNNER_REQUESTED_ENTRIES);
	cfg->kinds = runner_kinds;
	cfg->kind_count = RUNNER_KINDS;
	d->board = (smlm_board_t){ .devices = d->devices, .units = runner_units,
	    .device_count = at + RUNNER_REQUESTED_ENTRIES + RUNNER_PADS,
	    .unit_count = RUNNER_UNITS };
	cfg->board = &d->board;
	d->policy = (smlm_policy_t){ .bindings = at == 0 ? NULL : d->bindings,
	    .binding_count = at, .entries = d->entries,
	    .entry_count = RUNNER_REQUESTED_ENTRIES };
	return (true);
}
