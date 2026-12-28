/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio driver's advertising, from its entry in a board's table to a fake of
 * Zephyr's Bluetooth host: what is on the air for every board of the specification,
 * and for one without a name of its own; the updates that a program and its reset
 * make, with one of them under way in the fake; those that the fake refuses, at each
 * step of Zephyr's; and the driver's thread, which goes on with the engine's held.
 */

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "radio_script.h"
#include "smlm_advertisement_vectors.h"

/* ---- the board ---- */

static const smlm_device_t entry = SMLM_BLUETOOTH_ADVERTISEMENT_ENTRY(0);

static const smlm_advertisement_vector_t *
vector(const char *name)
{
	for (uint32_t i = 0; i < COUNT(smlm_advertisement_vector); i++)
		if (strcmp(smlm_advertisement_vector[i].name, name) == 0)
			return (&smlm_advertisement_vector[i]);
	abort();
}

/* Configures a characteristic of a service, one that a phone reads. */
static void
serve(const uint8_t *service, uint32_t number)
{
	const int64_t parameters[SMLM_KINDS_PARAMETERS_Bluetooth_characteristic] = {
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_bytes] = 1,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_identifier] =
		    SMLM_BLUETOOTH_IDENTIFIER_BYTES,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_read] = 1,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_service] =
		    SMLM_BLUETOOTH_IDENTIFIER_BYTES,
	};
	uint8_t strings[2 * SMLM_BLUETOOTH_IDENTIFIER_BYTES] = { 0xC0,
	    (uint8_t)number };

	memcpy(&strings[SMLM_BLUETOOTH_IDENTIFIER_BYTES], service,
	    SMLM_BLUETOOTH_IDENTIFIER_BYTES);
	bind_characteristic(parameters, strings);
}

/* The devices of a board, all of them configured, and the radio started. */
static void
start(const smlm_advertisement_vector_t *board)
{
	bind_advertisement(&board->lines);
	for (uint32_t i = 0; i < board->lines.service_count; i++)
		serve(board->lines.services[i], i);
	smlm_bluetooth_start();
}

static void
reset(void)
{
	entry.reset(entry.state, 1);
}

/* The packets of a board with data that no vector has. */
static smlm_advertisement_packets_t
packets_with(const smlm_advertisement_vector_t *board, const uint8_t *bytes,
    uint32_t count)
{
	smlm_advertisement_data_t data = { .count = count, .present = true };
	smlm_advertisement_packets_t packets;

	if (count > 0)
		memcpy(data.bytes, bytes, count);
	smlm_advertisement_lay(&board->lines, &data, &packets);
	return (packets);
}

static const uint8_t older[] = { 0xA1, 0xA2 };
static const uint8_t newer[] = { 0xB1 };

static void
advertise_newer(void)
{
	advertise(newer, sizeof(newer));
}

/* ---- the cases ---- */

/* The ticks of a pause, the last of them being the first at which it is over. */
static const int64_t pause_ticks = (int64_t)SMLM_BLUETOOTH_UPDATE_PAUSE_MS *
    CONFIG_SYS_CLOCK_TICKS_PER_SEC / 1000;

/* One board of the specification, with no data, the most and its program's. */
static void
test_board(uint32_t which)
{
	static const uint8_t zeros[SMLM_BLUETOOTH_DATA_BYTES];
	const smlm_advertisement_vector_t *board =
	    &smlm_advertisement_vector[which];
	const bool connectable = board->lines.service_count > 0;

	start(board);
	CHECK(smlm_bluetooth_started() && !smlm_bluetooth_outstanding());
	CHECK(smlm_bluetooth_advertises() && !smlm_bluetooth_connected());
	CHECK(smlm_bluetooth_address_number() == 0x3F2A);
	CHECK(on_air(&board->empty));
	CHECK(zephyr.starts == 1 && zephyr.updates == 0);
	/* What a phone that has connected reads as the name. */
	CHECK(strlen(zephyr.name) == board->empty.scan_answer.count - 2 &&
	    memcmp(zephyr.name, &board->empty.scan_answer.bytes[2],
	    strlen(zephyr.name)) == 0);
	CHECK(((zephyr.param.options & BT_LE_ADV_OPT_CONN) != 0) == connectable);
	CHECK(connectable ||
	    (zephyr.param.options & BT_LE_ADV_OPT_SCANNABLE) != 0);
	check((zephyr.param.options & BT_LE_ADV_OPT_USE_IDENTITY) != 0,
	    "an address of its own at each start", __LINE__);
	CHECK(zephyr.param.interval_min == SMLM_BLUETOOTH_INTERVAL_LEAST &&
	    zephyr.param.interval_max == SMLM_BLUETOOTH_INTERVAL_MOST);
	if (board->lines.key_bytes > 0) {
		advertise(zeros, board->lines.data_bytes);
		CHECK(on_air(&board->full));
		reset();
		CHECK(on_air(&board->empty));
	}
	if (board->data.present) {
		advertise(board->data.bytes, board->data.count);
		CHECK(on_air(&board->now));
	}
	CHECK(zephyr.starts == 1 && driver.sleeps && driver.wakes_at == -1);
}

/* A board that states no advertisement, and one that states it without a name. */
static void
test_default_name(uint32_t states)
{
	static const uint8_t name[] = "SMLMicro-3F2A";
	const smlm_advertisement_packet_t *answer = &zephyr.air.scan_answer;
	smlm_advertisement_lines_t lines = vector("porch")->lines;

	lines.name_bytes = 0;
	if (states != 0)
		bind_advertisement(&lines);
	else
		serve(vector("battery")->lines.services[0], 0);
	smlm_bluetooth_start();
	CHECK(zephyr.advertises);
	CHECK(answer->count == 2 + sizeof(name) - 1);
	CHECK(memcmp(&answer->bytes[2], name, sizeof(name) - 1) == 0);
	CHECK(strcmp(zephyr.name, (const char *)name) == 0);
}

static void
test_nothing_bound(uint32_t unused)
{
	(void)unused;
	smlm_bluetooth_start();
	CHECK(!driver.started && !smlm_bluetooth_started());
	CHECK(!smlm_bluetooth_outstanding());
}

/*
 * The program's side is storage beside a radio that does not start, or whose name
 * is refused.
 */
static void
test_radio_does_not_start(uint32_t which)
{
	zephyr.enable_error = which == 0 ? -EIO : 0;
	zephyr.refuses_name = which != 0;
	start(vector("porch"));
	CHECK(driver.sleeps && !smlm_bluetooth_started());
	advertise(older, sizeof(older));
	reset();
	advertise_newer();
	CHECK(zephyr.starts == 0 && smlm_bluetooth_outstanding());
}

/* Lines that no check admitted: a packet that does not fit reaches nobody. */
static void
test_does_not_fit(uint32_t unused)
{
	static const uint8_t zeros[SMLM_BLUETOOTH_LIST_BYTES];
	const smlm_advertisement_lines_t lines = {
		.name = zeros,
		.listed = zeros,
		.key = zeros,
		.name_bytes = SMLM_BLUETOOTH_NAME_BYTES,
		.listed_bytes = SMLM_BLUETOOTH_LIST_BYTES,
		.key_bytes = SMLM_BLUETOOTH_IDENTIFIER_BYTES,
		.data_bytes = SMLM_BLUETOOTH_DATA_BYTES,
	};

	(void)unused;
	bind_advertisement(&lines);
	smlm_bluetooth_start();
	advertise(zeros, SMLM_BLUETOOTH_DATA_BYTES);
	pass(pause_ticks);
	CHECK(zephyr.starts == 0 && zephyr.updates == 0);
	CHECK(smlm_bluetooth_outstanding() && driver.sleeps);
}

/* Data of no bytes is sent as a field; the same data again is no update. */
static void
test_advertise(uint32_t unused)
{
	const smlm_advertisement_vector_t *board = vector("porch");
	const smlm_advertisement_packets_t none = packets_with(board, NULL, 0);

	(void)unused;
	start(board);
	advertise(NULL, 0);
	CHECK(on_air(&none) && !on_air(&board->empty));
	CHECK(zephyr.updates == 1);
	advertise(NULL, 0);
	CHECK(zephyr.updates == 1);
}

/* While Zephyr has an update under way, a burst comes to one more. */
static void
test_burst(uint32_t unused)
{
	const smlm_advertisement_vector_t *board = vector("porch");
	const smlm_advertisement_packets_t last = packets_with(board, newer,
	    sizeof(newer));

	(void)unused;
	start(board);
	zephyr.holds = 1;
	advertise(older, sizeof(older));
	CHECK(zephyr.held);
	for (uint8_t i = 0; i < 20; i++)
		advertise(&i, sizeof(i));
	advertise_newer();
	let_driver_run();
	CHECK(on_air(&last) && zephyr.updates == 2);
	/* Data that is on the air already comes and goes. */
	zephyr.holds = 1;
	reset();
	CHECK(zephyr.held);
	advertise_newer();
	reset();
	let_driver_run();
	CHECK(on_air(&board->empty) && zephyr.updates == 3);
}

/*
 * A reset, or newer data, with Zephyr before each step of an update, or of the
 * start: what it wants is on the air in the end.
 */
static void
test_change_under_way(uint32_t which)
{
	const smlm_advertisement_vector_t *board = vector("porch");
	const smlm_advertisement_packets_t with_newer = packets_with(board, newer,
	    sizeof(newer));
	const bool resets = which % 2 == 0;
	const uint32_t step = which / 2 % ENABLE + 1;
	const bool starts = which / 2 / ENABLE != 0;

	if (!starts && step > SCAN_ANSWER)
		return;
	if (starts)
		zephyr.holds = step;
	start(board);
	if (!starts)
		zephyr.holds = step;
	advertise(older, sizeof(older));
	CHECK(zephyr.held && smlm_bluetooth_outstanding());
	if (resets)
		reset();
	else
		advertise_newer();
	CHECK(zephyr.held && smlm_bluetooth_outstanding());
	let_driver_run();
	CHECK(on_air(resets ? &board->empty : &with_newer));
	CHECK(!smlm_bluetooth_outstanding());
	CHECK(zephyr.starts == 1);
	CHECK(zephyr.updates == (starts ? !resets : 2));
}

/* An update refused at a step of Zephyr's is tried again whole, after the pause. */
static void
test_refused(uint32_t which)
{
	const smlm_advertisement_vector_t *board = vector("porch");
	const smlm_advertisement_packets_t with_newer = packets_with(board, newer,
	    sizeof(newer));
	const uint32_t step = which + 1;

	ticks = 12345 * pause_ticks;
	start(board);
	zephyr.refuses = step;
	advertise(older, sizeof(older));
	CHECK(zephyr.updates == 1 && smlm_bluetooth_outstanding());
	CHECK(driver.sleeps && driver.wakes_at == ticks + pause_ticks);

	/* What the program does meanwhile does not end the pause. */
	reset();
	advertise_newer();
	zephyr.refuses = 0;
	pass(pause_ticks - 1);
	CHECK(zephyr.updates == 1 && smlm_bluetooth_outstanding());

	/* Neither packet is taken for the one that was handed over before. */
	memset(&zephyr.air, 0, sizeof(zephyr.air));
	pass(1);
	CHECK(zephyr.updates == 2 && zephyr.starts == 1);
	CHECK(on_air(&with_newer) && !smlm_bluetooth_outstanding());
	CHECK(driver.sleeps && driver.wakes_at == -1);
}

/*
 * The engine's thread is held from the start on.  The driver's goes on alone: a
 * start refused at a step of Zephyr's is made again, and no part of it waits for
 * the program.
 */
static void
test_progress(uint32_t which)
{
	const smlm_advertisement_vector_t *board = vector("lamp");

	zephyr.refuses = which + 1;
	start(board);
	for (uint32_t tries = 1; tries <= 3; tries++) {
		CHECK(smlm_bluetooth_started() && !zephyr.advertises);
		CHECK(zephyr.starts == tries && zephyr.updates == 0);
		CHECK(smlm_bluetooth_outstanding() && driver.sleeps);
		CHECK(!smlm_bluetooth_advertises());
		if (tries == 3)
			zephyr.refuses = 0;
		pass(pause_ticks);
	}
	CHECK(zephyr.starts == 4 && on_air(&board->empty));
	CHECK(!smlm_bluetooth_outstanding());
}

static const case_t cases[] = {
	{ "test_board", test_board, COUNT(smlm_advertisement_vector) },
	{ "test_default_name", test_default_name, 2 },
	{ "test_nothing_bound", test_nothing_bound, 1 },
	{ "test_radio_does_not_start", test_radio_does_not_start, 2 },
	{ "test_does_not_fit", test_does_not_fit, 1 },
	{ "test_advertise", test_advertise, 1 },
	{ "test_burst", test_burst, 1 },
	{ "test_change_under_way", test_change_under_way, 2 * 2 * ENABLE },
	{ "test_refused", test_refused, SCAN_ANSWER },
	{ "test_progress", test_progress, ENABLE },
};

int
main(int argc, char *argv[])
{
	return (run_cases(cases, COUNT(cases), argc, argv));
}
