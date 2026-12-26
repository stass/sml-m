/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of a host, which has no pins: twenty in memory, with the names of a
 * common board, for a program that is tried on a desk.  The LED is on D13.  The
 * chip's thermometer and the radio, which occupy no pin of any board, are fakes.
 */

#include "check.h"
#include "desk.h"
#include "pins.h"
#include "smlm_kinds_fake.h"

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
	RADIO
};

static const smlm_unit_t units[] = {
	OUTPUTS(SMLM_PIN_UNIT)
	[THERMOMETER] = { .pin_count = 0 },
	[RADIO] = { .check = smlm_bluetooth_check }
};

smlm_fake_t smlm_desk_temperature;
smlm_fake_t smlm_desk_characteristics[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];
smlm_ready_t smlm_desk_written[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];
smlm_fake_t smlm_desk_advertisement;

/* All that the kind has of a parameter. */
#define	WHOLE(kind, name)						\
	[SMLM_KINDS_PARAMETER_##kind##_##name] = {			\
	    SMLM_KINDS_LEAST_##kind##_##name,				\
	    SMLM_KINDS_GREATEST_##kind##_##name }

static const smlm_range_t
    characteristic_admits[SMLM_KINDS_PARAMETERS_Bluetooth_characteristic] = {
	WHOLE(Bluetooth_characteristic, bytes),
	WHOLE(Bluetooth_characteristic, description),
	WHOLE(Bluetooth_characteristic, first),
	WHOLE(Bluetooth_characteristic, identifier),
	WHOLE(Bluetooth_characteristic, notify),
	WHOLE(Bluetooth_characteristic, place),
	WHOLE(Bluetooth_characteristic, read),
	WHOLE(Bluetooth_characteristic, service),
	WHOLE(Bluetooth_characteristic, write)
};

static const smlm_range_t
    advertisement_admits[SMLM_KINDS_PARAMETERS_Bluetooth_advertisement] = {
	WHOLE(Bluetooth_advertisement, bytes),
	WHOLE(Bluetooth_advertisement, key),
	WHOLE(Bluetooth_advertisement, listed),
	WHOLE(Bluetooth_advertisement, name)
};

/* Each of these kinds has one end policy. */
static const uint8_t only_end[] = { 1 };
static_assert(SMLM_KINDS_ENDS_Temperature_sensor == 1 &&
    SMLM_KINDS_ENDS_Bluetooth_characteristic == 1 &&
    SMLM_KINDS_ENDS_Bluetooth_advertisement == 1);

/* A fake of its own for each place.  The seed: one for them all. */
#ifdef SMLM_DESK_SEED_ONE_STATE
enum { FAKE_BYTES = 0 };
#else
enum { FAKE_BYTES = sizeof(smlm_fake_t) };
#endif

/* An entry of the kind of a mangled name, over the fakes at of. */
#define	FAKE(mangled, printed, in, of)					\
	.kind = &smlm_kinds_table[SMLM_KINDS_KIND_##mangled],		\
	    .calls = smlm_kinds_fake_##mangled, .reset = smlm_fake_reset, \
	    .configure = smlm_fake_configure, .state = (of),		\
	    .place_bytes = FAKE_BYTES, .name = (printed),	\
	    .ends = only_end, .end_count = 1, .unit = (in)

static const smlm_device_t devices[] = {
	OUTPUTS(SMLM_PIN_ENTRY)
	{ FAKE(Temperature_sensor, "TEMPERATURE", THERMOMETER,
	    &smlm_desk_temperature), .places = 1 },
	{ FAKE(Bluetooth_characteristic, "BLUETOOTH", RADIO,
	    smlm_desk_characteristics),
	    .scopes = smlm_kinds_fakescopes_Bluetooth_characteristic,
	    .admits = characteristic_admits, .ready = smlm_desk_written,
	    .places = SMLM_BLUETOOTH_CHARACTERISTIC_PLACES },
	{ FAKE(Bluetooth_advertisement, "BLUETOOTH", RADIO,
	    &smlm_desk_advertisement),
	    .scopes = smlm_kinds_fakescopes_Bluetooth_advertisement,
	    .admits = advertisement_admits,
	    .places = SMLM_BLUETOOTH_ADVERTISEMENT_PLACES }
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units), .pin_count = 20
};
