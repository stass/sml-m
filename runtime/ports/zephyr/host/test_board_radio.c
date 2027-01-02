/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio in a board's table: one entry for each of its kinds, by the two names that a
 * build writes, with the places of the specification, on a unit without a pad.  The
 * characteristics and the advertisement are on one that has the radio's check, and
 * messages on one that has none.
 */

#include <string.h>

#include "check.h"
#include "pins.h"
#include "radio_script.h"

static void
test_entries(uint32_t unused)
{
	uint32_t places[SMLM_KINDS_COUNT] = { 0 };

	(void)unused;
	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *device = &smlm_board.devices[i];
		const smlm_unit_t *unit = &smlm_board.units[device->unit];

		if (strcmp(device->name, "RADIO") == 0) {
			CHECK(unit->check == NULL);
		} else if (strcmp(device->name, "BLUETOOTH") == 0) {
			CHECK(unit->check == smlm_bluetooth_check);
		} else {
			CHECK((unit->check == NULL) ==
			    (strcmp(device->name, "SPI") != 0));
			continue;
		}
		CHECK(unit->pin_count == 0 && unit->firmware == 0);
		check(device->storage.fixed > 0 && device->state == NULL,
		    "a device that is not all in its place", __LINE__);
		places[device->kind - smlm_kinds_table] += device->places;
	}
	CHECK(places[SMLM_KINDS_KIND_Bluetooth_characteristic] ==
	    SMLM_BLUETOOTH_CHARACTERISTIC_PLACES);
	CHECK(places[SMLM_KINDS_KIND_Bluetooth_advertisement] ==
	    SMLM_BLUETOOTH_ADVERTISEMENT_PLACES);
	CHECK(places[SMLM_KINDS_KIND_Packet_messages] == 1);
	places[SMLM_KINDS_KIND_Packet_messages] = 0;
	CHECK(places[SMLM_KINDS_KIND_Packet_voice] == 1);
	places[SMLM_KINDS_KIND_Packet_voice] = 0;
	places[SMLM_KINDS_KIND_Bluetooth_characteristic] = 0;
	places[SMLM_KINDS_KIND_Bluetooth_advertisement] = 0;
	for (uint32_t i = 0; i < SMLM_KINDS_COUNT; i++)
		CHECK(places[i] == 0);
}

static const case_t cases[] = {
	{ "test_entries", test_entries, 1 },
};

int
main(int argc, char *argv[])
{
	return (run_cases(cases, COUNT(cases), argc, argv));
}
