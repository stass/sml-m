/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio driver on the board, as far as the board itself can tell: Zephyr's
 * Bluetooth host starts, and it and its controller take each update of what the
 * board advertises.  Whether a receiver has it takes another board.
 */

#include "bluetooth.h"
#include "port_test.h"
#include "smlm_zephyr.h"

#define	LIMIT_SECONDS	5

static const smlm_device_t entry = SMLM_BLUETOOTH_ADVERTISEMENT_ENTRY(0);

/* Data under the identifier of Bluetooth's battery service, and the board's name. */
static const uint8_t key[SMLM_BLUETOOTH_IDENTIFIER_BYTES] = {
	0x00, 0x00, 0x18, 0x0F, 0x00, 0x00, 0x10, 0x00,
	0x80, 0x00, 0x00, 0x80, 0x5F, 0x9B, 0x34, 0xFB,
};
static const uint8_t level[] = { 42 };

static const int64_t parameters[SMLM_KINDS_PARAMETERS_Bluetooth_advertisement] = {
	[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_bytes] = sizeof(level),
	[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_key] = sizeof(key),
};

/* The engine's thread waits, and the driver's runs, until nothing is outstanding. */
static bool
is_taken(const char *what)
{
	const uint64_t end = smlm_zephyr_now() +
	    (uint64_t)LIMIT_SECONDS * smlm_zephyr_tick_hz;

	while (!smlm_bluetooth_started() || smlm_bluetooth_outstanding()) {
		if (smlm_zephyr_now() >= end)
			return (smlm_port_test_fail("advertises", what,
			    smlm_bluetooth_started()));
		smlm_zephyr_doorbell_clear();
		smlm_zephyr_idle_until(smlm_zephyr_now() +
		    smlm_zephyr_tick_hz / 100);
	}
	return (true);
}

static bool
advertise(void)
{
	const smlm_scope_t *scope = &entry.scopes[
	    SMLM_KINDS_OPERATION_Bluetooth_advertisement_advertise];
	smlm_lent_t lent;

	if (scope->open(entry.state, 0, 0, 0, &lent) != 0)
		return (smlm_port_test_fail("advertises", "no room", 0));
	lent.room[0] = level[0];
	scope->close(entry.state, sizeof(level));
	return (true);
}

/* Nothing here turns the device on. */
void
smlm_port_test_device_irq(void)
{
	(void)smlm_port_test_device_fired();
}

bool
smlm_port_test_run(void)
{
	bool passed;

	entry.configure(entry.state, parameters, key, entry.ends[0]);
	smlm_bluetooth_start();
	passed = is_taken("the start") && advertise() && is_taken("data");
	if (passed) {
		entry.reset(entry.state);
		passed = is_taken("a reset");
	}
	return (smlm_port_test_report("advertises", passed));
}
