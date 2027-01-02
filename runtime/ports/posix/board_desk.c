/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of a host, which has no pins: twenty in memory, with the names of a
 * common board, for a program that is tried on a desk.  The LED is on D13.  The
 * chip's thermometer and a strip of color LEDs, which is on no pin, are fakes;
 * what the radio of a board keeps is kept as there, with no radio behind it; and so is
 * what a board keeps without power, with no memory behind it (desk.h).
 */

#include "bluetooth_devices.h"
#include "bluetooth_port.h"
#include "check.h"
#include "desk.h"
#include "pins.h"
#include "smlm_kinds_fake.h"
#include "store_check.h"

#define	OUTPUTS(ROW)	\
	ROW(D0, "D0", 0)	\
	ROW(D1, "D1", 1)	\
	ROW(D2, "D2", 2)	\
	ROW(D3, "D3", 3)	\
	ROW(D4, "D4", 4)	\
	ROW(D5, "D5", 5)	\
	ROW(D6, "D6", 6)	\
	ROW(D7, "D7", 7)	\
	ROW(D8, "D8", 8)	\
	ROW(D9, "D9", 9)	\
	ROW(D10, "D10", 10)	\
	ROW(D11, "D11", 11)	\
	ROW(D12, "D12", 12)	\
	ROW(D13, "D13", 13)	\
	ROW(A0, "A0", 14)	\
	ROW(A1, "A1", 15)	\
	ROW(A2, "A2", 16)	\
	ROW(A3, "A3", 17)	\
	ROW(A4, "A4", 18)	\
	ROW(A5, "A5", 19)	\
	ROW(LED, "LED", 13)

enum {
	OUTPUTS(SMLM_PIN_NUMBER)
	THERMOMETER,
	STRIP,
	RADIO,
	KEPT
};

static const smlm_unit_t units[] = {
	OUTPUTS(SMLM_PIN_UNIT)
	[THERMOMETER] = { .pin_count = 0 },
	[STRIP] = { .pin_count = 0 },
	[RADIO] = { .check = smlm_bluetooth_check },
	[KEPT] = { .check = smlm_store_check }
};

smlm_fake_t smlm_desk_temperature;
smlm_fake_t smlm_desk_strip;
smlm_characteristic_t *smlm_desk_characteristics[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];
smlm_ready_t smlm_desk_written[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];
smlm_advertisement_t smlm_desk_advertisement;
smlm_store_devices_t smlm_desk_store;
static smlm_store_devices_t *desk_store = &smlm_desk_store;

/* The program, the phone and the radio that a test plays share one thread. */
void
smlm_bluetooth_lock(void)
{
}

void
smlm_bluetooth_unlock(void)
{
}

void
smlm_bluetooth_wake(void)
{
}

void
smlm_bluetooth_ring(void)
{
}

static void
configure_characteristic(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	uint32_t place = (uint32_t)(ready - smlm_desk_written);

	(void)state;
	(void)end;
	smlm_desk_characteristics[place] = storage;
#ifdef SMLM_DESK_SEED_FIRST_PLACE
	/* Seeded fault: every characteristic is kept in the first one's place. */
	storage = smlm_desk_characteristics[0];
#endif
	smlm_characteristic_configure(storage, ready, parameters, strings);
}

static void
configure_advertisement(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	(void)ready;
	(void)storage;
	(void)strings;
	(void)end;
	smlm_advertisement_begin(state, (uint32_t)
	    parameters[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_bytes]);
}

static const uint8_t sensor_ends[] = {
	SMLM_KINDS_END_Temperature_sensor_release
};

static const smlm_range_t strip_admits[] = {
	[SMLM_KINDS_PARAMETER_ColorLed_strip_order] = {
		.least = SMLM_KINDS_LEAST_ColorLed_strip_order,
		.greatest = SMLM_KINDS_GREATEST_ColorLed_strip_order },
	[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = {
		.least = SMLM_KINDS_LEAST_ColorLed_strip_pixels,
		.greatest = SMLM_KINDS_GREATEST_ColorLed_strip_pixels }
};
static const uint8_t strip_ends[] = {
	SMLM_KINDS_END_ColorLed_strip_off, SMLM_KINDS_END_ColorLed_strip_hold
};

static const smlm_device_t devices[] = {
	OUTPUTS(SMLM_PIN_ENTRY)
	{
		.kind = &smlm_kinds_table[SMLM_KINDS_KIND_Temperature_sensor],
		.calls = smlm_kinds_fake_Temperature_sensor,
		.reset = smlm_fake_reset, .configure = smlm_fake_configure,
		.state = &smlm_desk_temperature, .name = "TEMPERATURE",
		.ends = sensor_ends, .end_count = 1, .unit = THERMOMETER,
		.places = 1
	},
	{
		.kind = &smlm_kinds_table[SMLM_KINDS_KIND_ColorLed_strip],
		.calls = smlm_kinds_fake_ColorLed_strip,
		.reset = smlm_fake_reset, .configure = smlm_fake_configure,
		.state = &smlm_desk_strip, .name = "NEOPIXEL",
		.admits = strip_admits, .ends = strip_ends,
		.end_count = SMLM_KINDS_ENDS_ColorLed_strip, .unit = STRIP,
		.places = 1,
		.storage = { .fixed = sizeof(smlm_fake_t),
		    .each = sizeof(uint32_t),
		    .counted = SMLM_KINDS_PARAMETER_ColorLed_strip_pixels }
	},
	{
		.kind = &smlm_kinds_table[
		    SMLM_KINDS_KIND_Bluetooth_characteristic],
		.calls = smlm_characteristic_calls,
		.scopes = smlm_characteristic_scopes,
		.reset = smlm_characteristic_reset,
		.configure = configure_characteristic,
		.ready = smlm_desk_written, .name = "BLUETOOTH",
		.admits = smlm_characteristic_admits,
		.ends = smlm_characteristic_ends, .end_count = 1,
		.unit = RADIO, .places = SMLM_BLUETOOTH_CHARACTERISTIC_PLACES,
		.storage = { .fixed = sizeof(smlm_characteristic_t) }
	},
	{
		.kind = &smlm_kinds_table[
		    SMLM_KINDS_KIND_Bluetooth_advertisement],
		.calls = smlm_advertisement_calls,
		.scopes = smlm_advertisement_scopes,
		.reset = smlm_advertisement_reset,
		.configure = configure_advertisement,
		.state = &smlm_desk_advertisement, .name = "BLUETOOTH",
		.admits = smlm_advertisement_admits,
		.ends = smlm_advertisement_ends, .end_count = 1,
		.unit = RADIO, .places = SMLM_BLUETOOTH_ADVERTISEMENT_PLACES
	},
	SMLM_STORE_BYTES_ENTRY(&desk_store, KEPT),
	SMLM_STORE_NUMBER_ENTRY(&desk_store, KEPT)
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units), .pin_count = 20
};
