/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The bench: bench.h. */

#include "bench.h"
#include "page.h"
#include "place.h"
#include "smlm_kind_ColorLed_strip.h"
#include "smlm_kind_I2c_device.h"
#include "smlm_kind_Pulse_line.h"
#include "smlm_kinds.h"

/* The kind's number in the engine's table. */
static uint32_t
number_of(smlm_page_kind_t kind)
{
	switch (kind) {
	case SMLM_PAGE_KIND_ANALOG_INPUT:
		return (SMLM_KINDS_KIND_Analog_input);
	case SMLM_PAGE_KIND_BLUETOOTH_ADVERTISEMENT:
		return (SMLM_KINDS_KIND_Bluetooth_advertisement);
	case SMLM_PAGE_KIND_BLUETOOTH_CHARACTERISTIC:
		return (SMLM_KINDS_KIND_Bluetooth_characteristic);
	case SMLM_PAGE_KIND_COLOR_LED_STRIP:
		return (SMLM_KINDS_KIND_ColorLed_strip);
	case SMLM_PAGE_KIND_I2C_DEVICE:
		return (SMLM_KINDS_KIND_I2c_device);
	case SMLM_PAGE_KIND_LIGHT_ROW:
		return (SMLM_KINDS_KIND_Light_row);
	case SMLM_PAGE_KIND_PACKET_MESSAGES:
		return (SMLM_KINDS_KIND_Packet_messages);
	case SMLM_PAGE_KIND_PACKET_VOICE:
		return (SMLM_KINDS_KIND_Packet_voice);
	case SMLM_PAGE_KIND_PIN_INPUT:
		return (SMLM_KINDS_KIND_Pin_input);
	case SMLM_PAGE_KIND_PIN_OUTPUT:
		return (SMLM_KINDS_KIND_Pin_output);
	case SMLM_PAGE_KIND_PULSE_LINE:
		return (SMLM_KINDS_KIND_Pulse_line);
	case SMLM_PAGE_KIND_PWM_OUTPUT:
		return (SMLM_KINDS_KIND_Pwm_output);
	case SMLM_PAGE_KIND_SAMPLES_INPUT:
		return (SMLM_KINDS_KIND_Samples_input);
	case SMLM_PAGE_KIND_SAMPLES_OUTPUT:
		return (SMLM_KINDS_KIND_Samples_output);
	case SMLM_PAGE_KIND_SPI_DEVICE:
		return (SMLM_KINDS_KIND_Spi_device);
	case SMLM_PAGE_KIND_STORE_BYTES:
		return (SMLM_KINDS_KIND_Store_bytes);
	case SMLM_PAGE_KIND_STORE_NUMBER:
		return (SMLM_KINDS_KIND_Store_number);
	case SMLM_PAGE_KIND_STREAM_READER:
		return (SMLM_KINDS_KIND_Stream_reader);
	case SMLM_PAGE_KIND_STREAM_WRITER:
		return (SMLM_KINDS_KIND_Stream_writer);
	case SMLM_PAGE_KIND_TEMPERATURE_SENSOR:
		return (SMLM_KINDS_KIND_Temperature_sensor);
	case SMLM_PAGE_KIND_TOUCH_PAD:
		return (SMLM_KINDS_KIND_Touch_pad);
	}
	return (SMLM_KINDS_COUNT);
}
static_assert(SMLM_KINDS_COUNT == SMLM_PAGE_KIND_COUNT, "a name for each kind");

/* The kind by the name that the parts are told by; the names count from 1. */
static smlm_page_kind_t
kind_of(const smlm_device_health_t *held)
{
	const uint32_t number = (uint32_t)(held->entry->kind - smlm_kinds_table);
	smlm_page_kind_t kind = 1;

	while (kind < SMLM_PAGE_KIND_COUNT && number_of(kind) != number)
		kind++;
	return (kind);
}

/*
 * The LEDs that the next device of the bench tells of, whose part this is.  The rows and the
 * columns of LEDs are one part, of which the first of them tells.
 */
static uint32_t
leds_of(const smlm_page_bench_t *bench, const smlm_device_health_t *held,
    smlm_page_part_t part)
{
	if (part == SMLM_PAGE_PART_STRIP || part == SMLM_PAGE_PART_PANEL)
		return ((uint32_t)held->parameters[
		    SMLM_KINDS_PARAMETER_ColorLed_strip_pixels]);
	if (part != SMLM_PAGE_PART_MATRIX)
		return (0);
	for (uint32_t i = 0; i < bench->count; i++)
		if (bench->devices[i].part == part)
			return (0);
	return (SMLM_PAGE_MATRIX_ROWS * SMLM_PAGE_MATRIX_COLUMNS);
}

/* The address that the project file states, or 0 for a kind that has none. */
static uint8_t
address_of(const smlm_device_health_t *held)
{
	return (kind_of(held) != SMLM_PAGE_KIND_I2C_DEVICE ? 0 : (uint8_t)
	    held->parameters[SMLM_KINDS_PARAMETER_I2c_device_address]);
}

/*
 * The entry of the device's contact: its own or, of a line of timed pulses, that of the
 * contact that the project file names as the line.
 */
static const smlm_device_t *
contact_of(const smlm_device_health_t *held, const smlm_board_t *board)
{
	if (held->entry->kind != &smlm_kinds_table[SMLM_KINDS_KIND_Pulse_line])
		return (held->entry);
	return (&board->devices[
	    held->parameters[SMLM_KINDS_PARAMETER_Pulse_line_line]]);
}

/* A radio has no contact. */
static uint32_t
first_pin(const smlm_unit_t *unit)
{
	return (unit->pin_count == 0 ? SMLM_PAGE_NO_PIN : unit->pins[0]);
}

void
smlm_page_bench_lay(smlm_page_bench_t *bench, const smlm_engine_t *engine,
    smlm_app_id_t app, const smlm_board_t *board, uint32_t libraries)
{
	uint32_t of_kind[SMLM_PAGE_KIND_COUNT + 1] = { 0 };
	smlm_device_health_t held;
	const smlm_device_t *contact;
	smlm_page_held_t asked;
	smlm_page_part_t part;

	for (uint32_t i = 0; smlm_health_device(engine, app, i, &held); i++)
		of_kind[kind_of(&held)]++;
	bench->count = 0;
	for (uint32_t i = 0; i < SMLM_PAGE_BENCH_DEVICES &&
	    smlm_health_device(engine, app, i, &held); i++) {
		asked = (smlm_page_held_t){ .kind = kind_of(&held),
		    .address = address_of(&held), .entry = held.entry->name };
		part = smlm_page_part_of(&asked, of_kind[asked.kind], libraries);
		contact = contact_of(&held, board);
		bench->devices[bench->count] = (smlm_page_device_t){
			.field = held.field, .contact = contact->name,
			.pin = first_pin(&board->units[contact->unit]),
			.part = part, .address = asked.address,
			.leds = leds_of(bench, &held, part) };
		bench->count++;
	}
}

const smlm_page_device_t *
smlm_page_bench_device(const smlm_page_bench_t *bench, uint32_t device)
{
	return (device < bench->count ? &bench->devices[device] : NULL);
}

int32_t
smlm_page_takes_at_first(smlm_page_takes_t what)
{
	smlm_page_takes_info_t row = { .start = 0 };

	(void)smlm_page_takes_lookup((uint8_t)what, &row);
	return (row.start);
}

bool
smlm_page_device_takes(const smlm_page_device_t *device, uint32_t what,
    int32_t value)
{
	smlm_page_takes_info_t row;

	return (what <= UINT8_MAX && smlm_page_takes_lookup((uint8_t)what, &row) &&
	    row.part == device->part && value >= row.low && value <= row.high &&
	    ((uint32_t)value - (uint32_t)row.low) % row.step == 0);
}
