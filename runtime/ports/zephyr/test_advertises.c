/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio driver on the board, as far as the board itself can tell: Zephyr's
 * Bluetooth host starts, and it and its controller take each update of what the
 * board advertises; the port is made quiet while it advertises, with an update
 * outstanding; a second engine has the radio with a table of its own, as large as one
 * can be; and the radio ends and starts again 400 times, each end at another
 * moment of the controller's first event.  Whether a receiver has any of it takes
 * another board.
 *
 * The seeds: SMLM_ZEPHYR_SEED_QUIET_AT_ONCE calls the port quiet with the radio on, and
 * SMLM_ZEPHYR_SEED_CLOSES_AT_ONCE, a fault of the glue, closes the controller while
 * the timer of an event can still run, which stops the board.
 */

#include "bluetooth.h"
#include "bluetooth_port.h"
#include "board.h"
#include "check.h"
#include "pins.h"
#include "port_test.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_port.h"
#include "test_source.h"
#include "test_threads.h"

#define	LIMIT_SECONDS	5
#define	LOOKS_PER_SECOND	10000
#define	LENGTH(list)	((uint32_t)(sizeof(list) / sizeof((list)[0])))

/* The two entries of the radio in the board's table. */
static smlm_device_t advertisement;
static smlm_device_t characteristic;

/* The storage of their places, which this program gives in the place of a load. */
static smlm_bluetooth_advertisement_t advertised;
static smlm_bluetooth_characteristic_t
    values[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];

/* Whether the table has them, on a unit with the radio's check and with this storage. */
static bool
find_entries(void)
{
	bool checked = true;

	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *device = &smlm_board.devices[i];

		if (device->kind ==
		    &smlm_kinds_table[SMLM_KINDS_KIND_Bluetooth_advertisement])
			advertisement = *device;
		else if (device->kind ==
		    &smlm_kinds_table[SMLM_KINDS_KIND_Bluetooth_characteristic])
			characteristic = *device;
		else
			continue;
		checked = checked && smlm_board.units[device->unit].check ==
		    smlm_bluetooth_check;
	}
	return ((checked && advertisement.kind != NULL &&
	    characteristic.kind != NULL &&
	    advertisement.storage.fixed == sizeof(advertised) &&
	    characteristic.storage.fixed == sizeof(values[0])) ||
	    smlm_port_test_fail("entries", "missing or unchecked", 0));
}

#define	DIGEST_THREAD	"BT LW WQ"

/*
 * Those that last as long as the firmware: the host's three among them, of which one
 * makes the table's digest.  That of the temperature is a program's that names it.
 */
#define	LASTING							\
	{ "idle", 15 },						\
	{ SMLM_ZEPHYR_THREAD, 14 },				\
	{ SMLM_ZEPHYR_TEST_THREAD, SMLM_ZEPHYR_TEST_PRIORITY },	\
	{ "BT RX WQ", -8 },					\
	{ DIGEST_THREAD, 10 },					\
	{ "bt_tx_processor", -1 },				\
	{ "sysworkq", -1 }

static const smlm_zephyr_listed_thread_t without_radio[] = { LASTING };

/* The controller's two and the driver's live with the radio. */
static const smlm_zephyr_listed_thread_t with_radio[] = {
	LASTING,
	{ "BT CTLR RX pri", -10 },
	{ "BT CTLR RX", -8 },
	{ SMLM_ZEPHYR_BLUETOOTH_THREAD, 13 },
};

/* Data under the identifier of Bluetooth's battery service, and the board's name. */
static const uint8_t key[SMLM_BLUETOOTH_IDENTIFIER_BYTES] = {
	0x00, 0x00, 0x18, 0x0F, 0x00, 0x00, 0x10, 0x00,
	0x80, 0x00, 0x00, 0x80, 0x5F, 0x9B, 0x34, 0xFB,
};
static const uint8_t level[] = { 42 };

static void
bind_advertisement(void)
{
	static const int64_t parameters[
	    SMLM_KINDS_PARAMETERS_Bluetooth_advertisement] = {
		[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_bytes] =
		    sizeof(level),
		[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_key] = sizeof(key),
	};

	advertisement.configure(advertisement.state, NULL, &advertised,
	    parameters, key, advertisement.ends[0]);
}

/* Every place, each a characteristic of a service of its own with every row. */
static void
bind_full_table(void)
{
	static const int64_t parameters[
	    SMLM_KINDS_PARAMETERS_Bluetooth_characteristic] = {
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_bytes] =
		    SMLM_BLUETOOTH_VALUE_BYTES,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_identifier] =
		    SMLM_BLUETOOTH_IDENTIFIER_BYTES,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_notify] = 1,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_read] = 1,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_service] =
		    SMLM_BLUETOOTH_IDENTIFIER_BYTES,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_write] = 1,
	};
	uint8_t strings[2 * SMLM_BLUETOOTH_IDENTIFIER_BYTES] = { 0xC0,
	    [SMLM_BLUETOOTH_IDENTIFIER_BYTES] = 0x50 };

	for (uint32_t i = 0; i < characteristic.places; i++) {
		strings[1] = strings[SMLM_BLUETOOTH_IDENTIFIER_BYTES + 1] =
		    (uint8_t)i;
		characteristic.configure(characteristic.state,
		    &characteristic.ready[i], &values[i], parameters, strings,
		    characteristic.ends[0]);
	}
}

/* The engine's thread waits, and the driver's runs, until holds answers true. */
static bool
wait_until(bool (*holds)(void), const char *what)
{
	const uint64_t end = smlm_zephyr_now() +
	    (uint64_t)LIMIT_SECONDS * smlm_zephyr_tick_hz;

	while (!holds()) {
		if (smlm_zephyr_now() >= end)
			return (smlm_port_test_fail("advertises", what,
			    smlm_bluetooth_started()));
		smlm_zephyr_doorbell_clear();
		smlm_zephyr_idle_until(smlm_zephyr_now() +
		    smlm_zephyr_tick_hz / LOOKS_PER_SECOND);
	}
	return (true);
}

static bool
is_taken(void)
{
	return (smlm_bluetooth_started() && !smlm_bluetooth_outstanding() &&
	    smlm_bluetooth_advertises() && !smlm_bluetooth_connected());
}

static bool
advertise(void)
{
	const smlm_scope_t *scope = &advertisement.scopes[
	    SMLM_KINDS_OPERATION_Bluetooth_advertisement_advertise];
	smlm_lent_t lent;

	if (scope->open(&advertised, 0, 0, 0, &lent) != 0)
		return (smlm_port_test_fail("advertises", "no room", 0));
	lent.room[0] = level[0];
	scope->close(&advertised, sizeof(level));
	return (true);
}

static bool
test_advertises(void)
{
	bind_advertisement();
	smlm_bluetooth_start();
	if (!wait_until(is_taken, "the start") ||
	    !smlm_zephyr_test_threads(with_radio, LENGTH(with_radio)) ||
	    !advertise() || !wait_until(is_taken, "data"))
		return (false);
	advertisement.reset(&advertised, advertisement.ends[0]);
	return (wait_until(is_taken, "a reset"));
}

/*
 * The firmware ends the radio, with an update outstanding where updates says so.  The
 * driver's thread goes before the engine's, so only a held scheduler keeps it from the
 * update before it is to retire.
 */
static bool
make_quiet(bool updates)
{
	uint64_t begun;
	bool ready, at_once;

	smlm_bluetooth_lock();
	ready = !updates || (advertise() && smlm_bluetooth_outstanding());
	begun = smlm_zephyr_now();
	smlm_zephyr_quiesce();
	at_once = smlm_zephyr_quiet();
	smlm_bluetooth_unlock();
	if (at_once)
		return (smlm_port_test_fail("quiet", "the radio is on", 0));
	if (!ready)
		return (smlm_port_test_fail("quiet", "nothing outstanding", 0));
	if (!wait_until(smlm_zephyr_quiet, "not quiet"))
		return (false);
	smlm_port_test_value("quiet", "after us", (uint32_t)(
	    (smlm_zephyr_now() - begun) * 1000000 / smlm_zephyr_tick_hz));
	if (!smlm_zephyr_test_threads(without_radio, LENGTH(without_radio)))
		return (smlm_port_test_fail("quiet", "the radio is on", 0));
	return (true);
}

static bool
test_quiet(void)
{
	return (make_quiet(true));
}

static bool
test_second_engine(void)
{
	uint8_t digest[2][16];

	if (smlm_port_test_engine(&(const smlm_config_t){ .apps = 1 }) == NULL)
		return (false);
	bind_full_table();
	smlm_bluetooth_start();
	if (!wait_until(is_taken, "the second start"))
		return (false);
	/* The digest's thread makes it 10 ms after the table's last change. */
	smlm_zephyr_doorbell_clear();
	smlm_zephyr_idle_until(smlm_zephyr_now() + smlm_zephyr_tick_hz / 10);
	if (!smlm_zephyr_table_digest(digest[0]))
		return (smlm_port_test_fail("second_engine", "no digest", 0));
	smlm_port_test_value("stack", SMLM_ZEPHYR_BLUETOOTH_THREAD,
	    smlm_zephyr_stack_deepest_of(SMLM_ZEPHYR_BLUETOOTH_THREAD));
	smlm_port_test_value("stack", "sysworkq",
	    smlm_zephyr_stack_deepest_of("sysworkq"));
	smlm_port_test_value("stack", DIGEST_THREAD,
	    smlm_zephyr_stack_deepest_of(DIGEST_THREAD));
	if (!make_quiet(false))
		return (false);
	/* Without the table there is another digest. */
	return ((smlm_zephyr_table_digest(digest[1]) &&
	    __builtin_memcmp(digest[0], digest[1], sizeof(digest[0])) != 0) ||
	    smlm_port_test_fail("second_engine", "the table stays", 0));
}

/*
 * The controller's first event begins with the advertising and sets a timer for 1.65 ms.
 * The ends lie from the start of the advertising to well behind that timer.
 */
#define	ENDS		400
#define	END_STEP_US	37
#define	END_SPAN_US	3000

static bool
test_ends(void)
{
	if (smlm_port_test_engine(&(const smlm_config_t){ .apps = 1 }) == NULL)
		return (false);
	for (uint32_t i = 0; i < ENDS; i++) {
		uint64_t until;

		bind_advertisement();
		smlm_bluetooth_start();
		if (!wait_until(is_taken, "a start again"))
			return (false);
		until = smlm_zephyr_now() + (uint64_t)(i * END_STEP_US %
		    END_SPAN_US) * smlm_zephyr_tick_hz / 1000000;
		while (smlm_zephyr_now() < until)
			continue;
		smlm_bluetooth_quiesce();
		if (!wait_until(smlm_bluetooth_quiet, "no end"))
			return (false);
	}
	smlm_port_test_value("ends", "in all", ENDS);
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
	return (find_entries() &&
	    smlm_port_test_engine(&(const smlm_config_t){ .apps = 1 }) !=
	    NULL && smlm_port_test_report("advertises", test_advertises()) &&
	    smlm_port_test_report("quiet", test_quiet()) &&
	    smlm_port_test_report("second_engine", test_second_engine()) &&
	    smlm_port_test_report("ends", test_ends()));
}
