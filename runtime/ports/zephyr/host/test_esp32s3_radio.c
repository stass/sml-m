/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The address of a board with an ESP32-S3: made from the chip's own, marked as one that a
 * board drew, and given to a host that keeps the one it has.
 */

#include <errno.h>
#include <string.h>

#include "fake_bluetooth.h"
#include "fake_esp_mac.h"
#include "smlm_zephyr.h"
#include "unit.h"

/* An address of no maker's: its first byte says that it is given out locally. */
static const uint8_t chip[] = { 0x02, 0x11, 0x22, 0x33, 0x44, 0x55 };
static int reading;		/* what the chip's reader answers */
static int refusal;		/* the host's, or 0 */
static uint32_t held;		/* the addresses that the host has */
static bt_addr_le_t own;	/* the last of them */

int
esp_read_mac(uint8_t *address, int whose)
{
	if (whose != ESP_MAC_BT)
		return (-1);
	memcpy(address, chip, sizeof(chip));
	return (reading);
}

/* As Zephyr's host: an address that it has is refused. */
int
bt_id_create(bt_addr_le_t *address, uint8_t *key)
{
	if (refusal != 0 || key != NULL)
		return (refusal);
	if (held > 0 && memcmp(&own, address, sizeof(own)) == 0)
		return (-EALREADY);
	own = *address;
	return ((int)held++);
}

static void
begin(void)
{
	reading = ESP_OK;
	refusal = 0;
	held = 0;
	own = (bt_addr_le_t){ 0 };
}

static void
test_address(smlm_unit_t *unit)
{
	static const uint8_t marked[] = { 0x55, 0x44, 0x33, 0x22, 0x11, 0xc2 };

	begin();
	SMLM_CHECK(unit, smlm_zephyr_bluetooth_identity() && held == 1);
	SMLM_CHECK(unit, own.type == BT_ADDR_LE_RANDOM &&
	    memcmp(own.a.val, marked, sizeof(marked)) == 0);
}

/* The host keeps the address where the controller did not start, and the next start has it. */
static void
test_controller_failed(smlm_unit_t *unit)
{
	begin();
	SMLM_CHECK(unit, smlm_zephyr_bluetooth_identity());
	SMLM_CHECK(unit, smlm_zephyr_bluetooth_identity() && held == 1);
}

static void
test_refused(smlm_unit_t *unit)
{
	begin();
	reading = -1;
	SMLM_CHECK(unit, !smlm_zephyr_bluetooth_identity() && held == 0);
	begin();
	refusal = -ENOMEM;
	SMLM_CHECK(unit, !smlm_zephyr_bluetooth_identity() && held == 0);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_address),
	SMLM_UNIT_CASE(test_controller_failed),
	SMLM_UNIT_CASE(test_refused),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv));
}
