/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio driver's link, from its entry in a board's table to a fake of Zephyr's
 * Bluetooth host: the table that a phone finds of every board of the specification;
 * what each of its requests is answered and does; what it is told of the program's
 * changes; and the advertising, which ends as a phone comes and starts again once
 * its connection's storage is free.  The driver's thread is held inside of a sending
 * or of an update, or interrupted at each of its steps, while a phone, the program
 * or a reset does something.
 */

#include <string.h>

#include "board_messages.h"
#include "messages_script.h"
#include "radio_script.h"
#include "smlm_advertisement_vectors.h"
#include "smlm_bluetooth_check_vectors.h"
#include "smlm_phone_vectors.h"

enum { READS = 1, WRITES = 2, LISTENS = 4 };

/* The ticks of a pause before a refused update is tried again. */
static const int64_t pause_ticks = (int64_t)SMLM_BLUETOOTH_UPDATE_PAUSE_MS *
    CONFIG_SYS_CLOCK_TICKS_PER_SEC / 1000;

/* Configures a characteristic of the one service, with a first value of a byte. */
static void
offer(uint32_t place, uint32_t most, uint32_t rights)
{
	const int64_t parameters[SMLM_KINDS_PARAMETERS_Bluetooth_characteristic] = {
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_bytes] = most,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_first] = 1,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_identifier] =
		    SMLM_BLUETOOTH_IDENTIFIER_BYTES,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_notify] =
		    (rights & LISTENS) != 0,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_place] = place,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_read] =
		    (rights & READS) != 0,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_service] =
		    SMLM_BLUETOOTH_IDENTIFIER_BYTES,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_write] =
		    (rights & WRITES) != 0,
	};
	const uint8_t strings[1 + 2 * SMLM_BLUETOOTH_IDENTIFIER_BYTES] = { 'F',
	    0xC0, (uint8_t)place, [1 + SMLM_BLUETOOTH_IDENTIFIER_BYTES] = 0x50 };

	bind_characteristic(parameters, strings);
}

/* Two characteristics that a phone may read, write and listen to, and a phone. */
static void
meet(void)
{
	offer(0, SMLM_BLUETOOTH_VALUE_BYTES, READS | WRITES | LISTENS);
	offer(1, SMLM_BLUETOOTH_VALUE_BYTES, READS | WRITES | LISTENS);
	smlm_bluetooth_start();
	phone_comes();
}

static void
writes(uint32_t place, const char *text)
{
	program_writes(place, (const uint8_t *)text, (uint32_t)strlen(text));
}

static bool
holds(uint32_t place, const char *text)
{
	uint8_t bytes[SMLM_BLUETOOTH_VALUE_BYTES];
	const uint32_t count = program_reads(place, bytes);

	return (count == strlen(text) && memcmp(bytes, text, count) == 0);
}

static uint32_t
phone_sets(uint32_t characteristic, const char *text)
{
	return (phone_writes(row_of(characteristic, 0), (const uint8_t *)text,
	    (uint32_t)strlen(text), 0, 0));
}

static bool
phone_finds(uint32_t characteristic, const char *text)
{
	uint8_t bytes[SMLM_BLUETOOTH_VALUE_BYTES + 2];
	uint32_t count;

	return (phone_reads(row_of(characteristic, 0), 0, bytes, sizeof(bytes),
	    &count) == 0 && count == strlen(text) &&
	    memcmp(bytes, text, count) == 0);
}

/* Whether the nth that was told, from 0, is this and the last one. */
static bool
told_last(uint32_t nth, uint32_t phone, uint32_t characteristic, const char *text)
{
	return (zephyr.told_count == nth + 1 && zephyr.told[nth].phone == phone &&
	    zephyr.told[nth].characteristic == characteristic &&
	    zephyr.told[nth].count == strlen(text) &&
	    memcmp(zephyr.told[nth].bytes, text, strlen(text)) == 0);
}

/* ---- the table ---- */

static const smlm_stated_value_t *
stated(const smlm_bluetooth_board_t *board, uint32_t binding, uint32_t parameter)
{
	return (&board->bindings[binding].values[parameter]);
}

#define	STATED(name)	stated(board, stands->binding,			\
	    SMLM_KINDS_PARAMETER_Bluetooth_characteristic_##name)

/*
 * Whether an identifier is these 16 bytes, in two where Bluetooth has it so: behind
 * two zeros, and before the bytes that all of its own end with.
 */
static bool
identifies(const struct bt_uuid *uuid, const uint8_t *bytes)
{
	static const uint8_t end[12] = { 0x00, 0x00, 0x10, 0x00, 0x80, 0x00, 0x00,
	    0x80, 0x5F, 0x9B, 0x34, 0xFB };

	if (bytes[0] == 0 && bytes[1] == 0 &&
	    memcmp(&bytes[4], end, sizeof(end)) == 0)
		return (short_identifier(uuid) ==
		    (uint32_t)(bytes[2] << 8 | bytes[3]));
	CHECK(uuid->type == BT_UUID_TYPE_128);
	for (uint32_t i = 0; i < BT_UUID_SIZE_128; i++)
		if (((const struct bt_uuid_128 *)uuid)->val[i] !=
		    bytes[BT_UUID_SIZE_128 - 1 - i])
			return (false);
	return (true);
}

/* What a phone reads of a row that is no value. */
static uint32_t
reading(const struct bt_gatt_attr *row, uint8_t bytes[static 64])
{
	uint32_t count;

	CHECK(row->write == NULL ||
	    short_identifier(row->uuid) == BT_UUID_GATT_CCC_VAL);
	CHECK(phone_reads(row, 0, bytes, 64, &count) == 0);
	return (count);
}

static void
check_row(const smlm_bluetooth_board_t *board, const smlm_stated_row_t *stands,
    const struct bt_gatt_attr *row)
{
	const bool reads = STATED(read)->number != 0;
	const bool writes = STATED(write)->number != 0;
	const bool listens = STATED(notify)->number != 0;
	const uint32_t number = short_identifier(row->uuid);
	uint8_t bytes[64];
	uint32_t count;

	switch (stands->kind) {
	case SMLM_BLUETOOTH_ROW_KIND_SERVICE:
		CHECK(number == 0x2800);
		CHECK(identifies(row->user_data, STATED(service)->bytes));
		(void)reading(row, bytes);
		break;
	case SMLM_BLUETOOTH_ROW_KIND_DECLARATION:
		CHECK(number == 0x2803 && reading(row, bytes) >= 5);
		CHECK(bytes[0] == ((reads ? 0x02 : 0) | (writes ? 0x08 : 0) |
		    (listens ? 0x10 : 0)));
		CHECK(bytes[1] == (uint8_t)(row->handle + 1));
		break;
	case SMLM_BLUETOOTH_ROW_KIND_VALUE:
		CHECK(identifies(row->uuid, STATED(identifier)->bytes));
		CHECK(((row->perm & BT_GATT_PERM_READ) != 0) == reads);
		CHECK(((row->perm & BT_GATT_PERM_WRITE) != 0) == writes);
		if (!reads)
			break;
		CHECK(phone_reads(row, 0, bytes, sizeof(bytes), &count) == 0);
		CHECK(count == STATED(first)->number);
		CHECK(count == 0 || memcmp(bytes, STATED(first)->bytes, count) == 0);
		break;
	case SMLM_BLUETOOTH_ROW_KIND_SUBSCRIPTION:
		CHECK(number == 0x2902 && reading(row, bytes) == 2);
		CHECK(bytes[0] == 0 && bytes[1] == 0);
		break;
	case SMLM_BLUETOOTH_ROW_KIND_DESCRIPTION:
		CHECK(number == 0x2901);
		count = reading(row, bytes);
		CHECK(count == STATED(description)->number);
		CHECK(count == 0 ||
		    memcmp(bytes, STATED(description)->bytes, count) == 0);
		break;
	}
}

/* Configures the bindings of a board, of which the engine tells no app. */
static void
bind_all(const smlm_bluetooth_board_t *board)
{
	for (uint32_t i = 0; i < board->count; i++) {
		int64_t values[SMLM_STATED_VALUES];
		uint8_t strings[SMLM_STATED_BYTES];

		memset(strings, 0xEE, sizeof(strings));
		(void)smlm_stated_lay(&board->bindings[i], values, strings);
		if (board->bindings[i].kind ==
		    SMLM_KINDS_KIND_Bluetooth_characteristic)
			bind_characteristic(values, strings);
		else
			bind_stated_advertisement(values, strings);
	}
}

/* Every board that a check admits: its rows, in their order and with their bytes. */
static void
test_table(uint32_t which)
{
	const smlm_bluetooth_board_t *board = &smlm_bluetooth_check_vector[which];
	uint32_t services = 0;

	if (board->rule != 0)
		return;
	bind_all(board);
	smlm_bluetooth_start();
	CHECK(smlm_bluetooth_started() && zephyr.advertises);
	CHECK(zephyr.row_count == board->row_count);
	if (board->row_count == 0)
		return;
	phone_comes();
	for (uint32_t i = 0; i < board->row_count; i++) {
		services += board->rows[i].kind == SMLM_BLUETOOTH_ROW_KIND_SERVICE;
		check_row(board, &board->rows[i], zephyr.rows[i]);
	}
	CHECK(zephyr.services == services);
}

static const smlm_bluetooth_board_t *
board_of(const char *name)
{
	const smlm_bluetooth_board_t *board = smlm_bluetooth_check_vector;

	while (strcmp(board->name, name) != 0)
		board++;
	return (board);
}

/* Where Zephyr refuses a service, the first or a later one, none is served. */
static void
test_table_refused(uint32_t which)
{
	bind_all(board_of("two_apps"));
	zephyr.refuses_service = which + 1;
	smlm_bluetooth_start();
	CHECK(driver.sleeps && !zephyr.ready && !smlm_bluetooth_started());
	/* The program's side is storage. */
	writes(1, "8");
	CHECK(holds(1, "8") && program_counts(1) == 0);
}

/* ---- a phone's requests ---- */

/* What Bluetooth calls the answer: an error, or 0. */
static uint32_t
error_of(smlm_bluetooth_answer_t answer)
{
	smlm_bluetooth_answer_info_t info;

	CHECK(smlm_bluetooth_answer_lookup(answer, &info));
	return (info.code);
}

static void
test_reads(uint32_t which)
{
	static const uint8_t value[] = "ABCDEFGHIJKLMNOPQRST";
	const smlm_phone_read_t *asked = &smlm_phone_read[which];
	uint8_t bytes[SMLM_BLUETOOTH_VALUE_BYTES + 2];
	const struct bt_gatt_attr *row;
	uint32_t count;

	offer(0, SMLM_BLUETOOTH_VALUE_BYTES, asked->allowed ? READS : WRITES);
	smlm_bluetooth_start();
	program_writes(0, value, asked->held);
	phone_comes();
	row = row_of(0, 0);
	CHECK(phone_reads(row, asked->offset, bytes, sizeof(bytes), &count) ==
	    error_of(asked->answer));
	if (asked->answer != SMLM_BLUETOOTH_ANSWER_SERVED)
		return;
	CHECK(count == asked->held - asked->offset);
	CHECK(memcmp(bytes, &value[asked->offset], count) == 0);
	/* A phone has no more bytes than it has room for. */
	if (count > 0) {
		CHECK(phone_reads(row, asked->offset, bytes, count - 1,
		    &count) == 0);
		CHECK(count == asked->held - asked->offset - 1);
	}
	/* The greatest offset that it can ask for lies behind every value. */
	CHECK(phone_reads(row, UINT16_MAX, bytes, sizeof(bytes), &count) ==
	    error_of(SMLM_BLUETOOTH_ANSWER_OFFSET_PAST_END));
}

/* A write that is not served leaves no trace; both parts of one in parts. */
static void
test_writes(uint32_t which)
{
	static const uint8_t value[] = "abcdefghijklmnopqrst";
	const smlm_phone_write_t *asked =
	    &smlm_phone_write[which % COUNT(smlm_phone_write)];
	const uint8_t part = which < COUNT(smlm_phone_write) ?
	    BT_GATT_WRITE_FLAG_PREPARE : BT_GATT_WRITE_FLAG_EXECUTE;
	const bool served = asked->answer == SMLM_BLUETOOTH_ANSWER_SERVED;
	const uint8_t flags = (uint8_t)((asked->asks ? 0 : BT_GATT_WRITE_FLAG_CMD) |
	    (asked->whole ? 0 : part));
	uint8_t bytes[SMLM_BLUETOOTH_VALUE_BYTES];

	offer(0, asked->most, asked->allowed ? WRITES : READS);
	smlm_bluetooth_start();
	phone_comes();
	CHECK(phone_writes(row_of(0, 0), value, asked->bytes, asked->offset,
	    flags) == error_of(asked->answer));
	CHECK(rings == served && smlm_bluetooth_written[0].signaled == served);
	CHECK(program_counts(0) == served);
	if (!served) {
		CHECK(holds(0, "F"));
		return;
	}
	CHECK(program_reads(0, bytes) == asked->bytes);
	CHECK(memcmp(bytes, value, asked->bytes) == 0);
}

/* ---- telling ---- */

static void
test_told(uint32_t unused)
{
	(void)unused;
	meet();
	writes(0, "a");
	CHECK(zephyr.told_count == 0);
	phone_subscribes(0, true);
	CHECK(zephyr.told_count == 0);

	/* Each change once; the bytes that are there already, never. */
	writes(0, "b");
	CHECK(told_last(0, 1, 0, "b"));
	writes(0, "b");
	CHECK(zephyr.told_count == 1);
	writes(0, "");
	CHECK(told_last(1, 1, 0, ""));
	writes(0, "ABCDEFGHIJKLMNOPQRST");
	CHECK(told_last(2, 1, 0, "ABCDEFGHIJKLMNOPQRST"));

	/* Nothing of a characteristic that the phone does not listen to. */
	writes(1, "c");
	CHECK(zephyr.told_count == 3);
	phone_subscribes(1, true);
	writes(1, "d");
	CHECK(told_last(3, 1, 1, "d"));

	/* Its own write is told to nobody, and neither is a reset. */
	CHECK(phone_sets(1, "e") == 0);
	program_ends(1);
	CHECK(zephyr.told_count == 4 && holds(1, "F"));
	phone_subscribes(0, false);
	writes(0, "f");
	CHECK(zephyr.told_count == 4 && smlm_bluetooth_refused() == 0);
}

/* An attempt that Zephyr refuses is counted and dropped; the next change is told. */
static void
test_told_refused(uint32_t unused)
{
	(void)unused;
	meet();
	phone_subscribes(0, true);
	zephyr.refuses_sending = true;
	writes(0, "a");
	writes(0, "b");
	CHECK(smlm_bluetooth_refused() == 2);
	zephyr.refuses_sending = false;
	writes(0, "b");
	pass(3 * pause_ticks);
	CHECK(zephyr.told_count == 0 && smlm_bluetooth_refused() == 2);
	writes(0, "c");
	CHECK(told_last(0, 1, 0, "c"));
}

/* What happens to a characteristic while a sending of its value waits. */
static void
test_changed_while_sending(uint32_t which)
{
	meet();
	phone_subscribes(0, true);
	zephyr.sending_waits = true;
	writes(0, "taken");
	CHECK(zephyr.held && zephyr.told_count == 0);
	switch (which) {
	case 0:
		program_ends(0);
		break;
	case 1:
		CHECK(phone_sets(0, "phone") == 0);
		break;
	case 2:
		/* Of a burst the last is told. */
		writes(0, "older");
		writes(0, "newer");
		break;
	case 3:
		/* The phone's write is over a change that nobody has taken. */
		writes(0, "older");
		CHECK(phone_sets(0, "phone") == 0);
		break;
	}
	let_driver_run();
	CHECK(!zephyr.held && zephyr.told_count >= 1);
	CHECK(zephyr.told[0].count == 5 &&
	    memcmp(zephyr.told[0].bytes, "taken", 5) == 0);
	if (which == 2)
		CHECK(told_last(1, 1, 0, "newer"));
	else
		CHECK(zephyr.told_count == 1);
	writes(0, "next");
	CHECK(told_last(which == 2 ? 2 : 1, 1, 0, "next"));
	CHECK(smlm_bluetooth_refused() == 0);
}

/* A second phone is owed nothing until it listens and a value changes. */
static void
second_phone(void)
{
	const uint32_t told = zephyr.told_count;

	CHECK(zephyr.starts == 2);
	phone_comes();
	CHECK(phone_connected() == 2 && zephyr.told_count == told);
	writes(0, "unheard");
	phone_subscribes(0, true);
	CHECK(zephyr.told_count == told && phone_finds(0, "unheard"));
	writes(0, "heard");
	CHECK(told_last(told, 2, 0, "heard"));
}

/*
 * The phone leaves while a sending to it waits, with changes that are owed to it
 * still.  They go to nobody, and the board can be found again once the sending has
 * given the connection back.
 */
static void
test_leaves_while_sending(uint32_t unused)
{
	(void)unused;
	meet();
	phone_subscribes(0, true);
	phone_subscribes(1, true);
	zephyr.sending_waits = true;
	writes(0, "a");
	writes(0, "b");
	writes(1, "c");
	phone_leaves();
	CHECK(zephyr.held && !zephyr.advertises && zephyr.starts == 1);
	let_driver_run();
	CHECK(zephyr.told_count == 0 && smlm_bluetooth_refused() == 0);
	CHECK(zephyr.advertises);
	second_phone();
}

/*
 * A phone that keeps every buffer for a while, and then takes what it was owed, once;
 * or that wishes to be told no more, which is no refusal of Zephyr's.
 */
static void
test_sending_waits_long(uint32_t gives_up)
{
	meet();
	phone_subscribes(0, true);
	zephyr.sending_waits = zephyr.phone_is_mute = true;
	writes(0, "a");
	for (uint32_t i = 0; i < 5; i++)
		let_driver_run();
	CHECK(zephyr.held && zephyr.told_count == 0);
	if (gives_up != 0)
		phone_subscribes(0, false);
	zephyr.phone_is_mute = false;
	let_driver_run();
	CHECK(driver.sleeps && smlm_bluetooth_refused() == 0);
	if (gives_up != 0)
		CHECK(zephyr.told_count == 0);
	else
		CHECK(told_last(0, 1, 0, "a"));
}

/* While a phone keeps every buffer, a message goes out as if there were no phone. */
static void
test_message_beside_mute_phone(uint32_t unused)
{
	static smlm_board_messages_t place;
	static smlm_ready_t ready;
	smlm_lent_t lent;

	(void)unused;
	smlm_messages_hold(&place, &ready, 0);
	meet();
	CHECK(messages_script.listens);
	phone_subscribes(0, true);
	zephyr.sending_waits = zephyr.phone_is_mute = true;
	writes(0, "a");
	CHECK(zephyr.held);
	CHECK(smlm_messages_lend_room(&place.messages, &lent));
	lent.room[0] = SMLM_BLUETOOTH_MESSAGE_FORM_TEXT;
	smlm_messages_accept(&place.messages, 1);
	for (uint32_t i = 0; i < 30; i++) {
		pass(CONFIG_SYS_CLOCK_TICKS_PER_SEC / 100);
		let_driver_run();
	}
	CHECK(zephyr.held && zephyr.told_count == 0);
	CHECK(messages_script.starts == SMLM_BLUETOOTH_MESSAGE_TIMES);
	zephyr.phone_is_mute = false;
	let_driver_run();
	CHECK(told_last(0, 1, 0, "a"));
}

/* For a value that is longer than the link's packets no buffer is waited for. */
static void
test_packets_too_short(uint32_t unused)
{
	(void)unused;
	meet();
	phone_subscribes(0, true);
	zephyr.packet = 10;
	writes(0, "abcdefgh");
	CHECK(driver.sleeps && zephyr.told_count == 0);
	CHECK(smlm_bluetooth_refused() == 1);
	writes(0, "abcdefg");
	CHECK(told_last(0, 1, 0, "abcdefg") && smlm_bluetooth_refused() == 1);
}

/* The phone leaves at each point at which it can interrupt the driver's thread. */
static void
test_leaves_at_each_step(uint32_t which)
{
	meet();
	phone_subscribes(0, true);
	meanwhile = (meanwhile_t){ .act = phone_leaves, .n = which + 1 };
	writes(0, "a");
	if (meanwhile.n > 0) {
		meanwhile.n = 0;
		phone_leaves();
	}
	CHECK(zephyr.told_count <= 1 && smlm_bluetooth_refused() == 0);
	CHECK(zephyr.advertises);
	second_phone();
}

/*
 * Whatever a phone wrote into the rows in which it subscribes, bits that mean nothing
 * among them, the next one can subscribe there; one row is Zephyr's own.
 */
static void
test_leaves_nothing_behind(uint32_t which)
{
	static const uint8_t left[][2] = { { 0, 0 }, { 1, 1 }, { 4, 4 }, { 1, 4 },
	    { 5, 5 }, { 0x80, 0x80 } };
	static const uint8_t meaningless[2] = { 4 };

	meet();
	CHECK(phone_asks(0, left[which][0]) == 0);
	CHECK(phone_asks(0, left[which][1]) == 0);
	CHECK(phone_writes(&host_row, meaningless, 2, 0, 0) == 0);
	phone_leaves();
	second_phone();
	CHECK(phone_writes(&host_row, meaningless, 2, 0, 0) == 0);
}

/* ---- a board that advertises data ---- */

static const uint8_t reading_of[] = { 0xB1 };

static const smlm_advertisement_vector_t *
board_that_advertises(void)
{
	const smlm_advertisement_vector_t *board = smlm_advertisement_vector;

	while (strcmp(board->name, "porch") != 0)
		board++;
	return (board);
}

/* A board that is found by a phone and advertises data. */
static const smlm_advertisement_vector_t *
advertising_board(void)
{
	const smlm_advertisement_vector_t *board = board_that_advertises();

	offer(0, 1, READS);
	bind_advertisement(&board->lines);
	return (board);
}

/* ---- a link that Bluetooth does not allow ---- */

static const struct bt_conn_le_info common = { .interval_us = 30000, .timeout = 72 };

/*
 * The host is ended and started again, which ends the link as any other ends: the
 * program's changes are told to nobody, its values stay, and the next phone finds the
 * board as it was.
 */
static void
refused(void)
{
	CHECK(phone_connected() == 0 && !smlm_bluetooth_connected());
	CHECK(smlm_bluetooth_started() && zephyr.advertises);
	CHECK(smlm_bluetooth_advertises() && !smlm_bluetooth_outstanding());
	CHECK(zephyr.row_count == 9 && zephyr.services == 1);
	CHECK(driver.sleeps && driver.wakes_at == -1);
	chosen = common;
	second_phone();
	CHECK(smlm_bluetooth_connected() && smlm_bluetooth_refused() == 0);
}

/* Timeouts and sleeps outside of what Bluetooth allows, each at its edge too. */
static void
test_link_without_end(uint32_t which)
{
	static const struct bt_conn_le_info asked[] = {
		{ .interval_us = 30000, .timeout = 0 },
		{ .interval_us = 7500, .timeout = 9 },
		{ .interval_us = 30000, .timeout = 3201 },
		{ .interval_us = 30000, .timeout = 65535 },
		{ .interval_us = 50000, .timeout = 10 },
		{ .interval_us = 4000000, .latency = 3, .timeout = 3200 },
		{ .interval_us = 7500, .latency = 500, .timeout = 3200 },
		{ .interval_us = 4000000, .latency = 1073, .timeout = 3200 },
	};

	chosen = which < COUNT(asked) ? asked[which] : common;
	meet();
	if (which < COUNT(asked)) {
		refused();
		return;
	}
	/* The phone listens, and in one case holds every buffer, when it asks. */
	phone_subscribes(0, true);
	CHECK(zephyr.starts == 1);
	if (which == COUNT(asked)) {
		zephyr.sending_waits = zephyr.phone_is_mute = true;
		writes(0, "a");
		CHECK(zephyr.held);
	}
	chosen = asked[0];
	phone_updates();
	if (which == COUNT(asked)) {
		let_driver_run();
		CHECK(phone_connected() == 0 && zephyr.told_count == 0);
		zephyr.sending_waits = zephyr.phone_is_mute = zephyr.held = false;
	}
	refused();
}

/* What Bluetooth allows, to its edges, and what phones and computers choose. */
static void
test_link_that_ends(uint32_t which)
{
	static const struct bt_conn_le_info asked[] = {
		{ .interval_us = 7500, .timeout = 10 },
		{ .interval_us = 48750, .timeout = 10 },
		{ .interval_us = 4000000, .latency = 2, .timeout = 3200 },
		{ .interval_us = 7500, .latency = 499, .timeout = 3200 },
		{ .interval_us = 15000, .timeout = 72 },
		{ .interval_us = 30000, .timeout = 72 },
		{ .interval_us = 15000, .latency = 30, .timeout = 200 },
		{ .interval_us = 48750, .timeout = 500 },
		{ .interval_us = 45000, .timeout = 2000 },
	};

	if (which % 2 == 0)
		chosen = asked[which / 2];
	meet();
	if (which % 2 != 0) {
		chosen = asked[which / 2];
		phone_updates();
	}
	CHECK(phone_connected() == 1 && zephyr.starts == 1);
	phone_subscribes(0, true);
	writes(0, "a");
	CHECK(told_last(0, 1, 0, "a"));
	phone_leaves();
	CHECK(zephyr.starts == 2 && zephyr.advertises);
}

/*
 * A host that does not start again is tried again after each pause, whatever an update
 * before had the thread wait for.
 */
static void
test_not_started_again(uint32_t unused)
{
	uint32_t calls;

	(void)unused;
	(void)advertising_board();
	smlm_bluetooth_start();
	zephyr.refuses = ADVERTISEMENT;
	advertise(reading_of, sizeof(reading_of));
	CHECK(smlm_bluetooth_outstanding());
	zephyr.refuses = 0;
	zephyr.enable_error = -1;
	chosen = (struct bt_conn_le_info){ .interval_us = 30000 };
	phone_comes();
	for (uint32_t i = 0; i < 5; i++) {
		CHECK(driver.sleeps && driver.wakes_at == ticks + pause_ticks);
		CHECK(!smlm_bluetooth_started() && zephyr.row_count > 0);
		/* What the program has to say meanwhile shortens no pause. */
		calls = zephyr.calls;
		advertise((const uint8_t[]){ (uint8_t)i }, 1);
		pass(pause_ticks - 1);
		CHECK(zephyr.calls == calls);
		pass(1);
		CHECK(zephyr.calls > calls);
	}
	zephyr.enable_error = 0;
	chosen = common;
	pass(pause_ticks);
	CHECK(smlm_bluetooth_started() && zephyr.advertises);
	CHECK(!smlm_bluetooth_outstanding() && driver.wakes_at == -1);
}

/* The engine is given up while the driver's thread ends such a link. */
static void
test_given_up_without_end(uint32_t unused)
{
	(void)unused;
	chosen = (struct bt_conn_le_info){ .interval_us = 30000 };
	zephyr.keeps_storage = true;
	meet();
	CHECK(!smlm_bluetooth_started() && smlm_bluetooth_connected());
	smlm_bluetooth_quiesce();
	CHECK(!smlm_bluetooth_quiet());
	storage_given_back();
	CHECK(smlm_bluetooth_quiet() && driver.ended);
	CHECK(!zephyr.ready && zephyr.row_count == 0);
}

/* ---- the advertising beside a phone ---- */

/* While a phone is connected nothing is tried, for however long it stays. */
static void
test_connected(uint32_t changes)
{
	smlm_advertisement_packets_t before;
	uint32_t calls;

	(void)advertising_board();
	smlm_bluetooth_start();
	CHECK((zephyr.param.options & BT_LE_ADV_OPT_CONN) != 0);
	before = zephyr.air;
	phone_comes();
	calls = zephyr.calls;
	CHECK(!smlm_bluetooth_outstanding());
	if (changes != 0) {
		advertise(reading_of, sizeof(reading_of));
		CHECK(smlm_bluetooth_outstanding());
	}
	for (uint32_t i = 0; i < 5; i++)
		pass(pause_ticks);
	CHECK(zephyr.calls == calls && driver.sleeps && driver.wakes_at == -1);

	memset(&zephyr.air, 0, sizeof(zephyr.air));
	phone_leaves();
	CHECK(zephyr.starts == 2 && zephyr.advertises);
	CHECK(!smlm_bluetooth_outstanding());
	CHECK(on_air(&before) == (changes == 0));
	phone_comes();
	phone_leaves();
	CHECK(zephyr.starts == 3 && zephyr.advertises);
}

/* A phone has left, and Zephyr has its connection's storage in use for a while. */
static void
test_storage_kept(uint32_t unused)
{
	(void)unused;
	meet();
	zephyr.keeps_storage = true;
	phone_leaves();
	pass(5 * pause_ticks);
	CHECK(zephyr.starts == 1 && !zephyr.advertises);
	storage_given_back();
	CHECK(zephyr.starts == 2 && zephyr.advertises);
}

/* The board can be found again behind a phone that left before Zephyr told of it. */
static void
test_gone_before_told(uint32_t unused)
{
	(void)unused;
	offer(0, SMLM_BLUETOOTH_VALUE_BYTES, READS | LISTENS);
	smlm_bluetooth_start();
	phone_comes_and_is_gone();
	CHECK(zephyr.advertises && !smlm_bluetooth_outstanding());
	second_phone();
}

/* The start behind a phone, refused at a step, is tried again after the pause. */
static void
test_start_refused_behind_phone(uint32_t which)
{
	(void)advertising_board();
	smlm_bluetooth_start();
	phone_comes();
	zephyr.refuses = which + 1;
	phone_leaves();
	CHECK(!zephyr.advertises && zephyr.starts == 2);
	CHECK(smlm_bluetooth_outstanding());
	zephyr.refuses = 0;
	pass(pause_ticks - 1);
	CHECK(zephyr.starts == 2);
	pass(1);
	CHECK(zephyr.starts == 3 && zephyr.advertises);
	CHECK(!smlm_bluetooth_outstanding());
}

/* A phone comes, and stays or leaves, with Zephyr before each step of an update. */
static void
test_comes_while_updating(uint32_t which)
{
	const bool stays = which % 2 == 0;
	uint32_t starts;

	(void)advertising_board();
	smlm_bluetooth_start();
	zephyr.holds = which / 2 + 1;
	advertise(reading_of, sizeof(reading_of));
	CHECK(zephyr.held);
	phone_comes();
	if (!stays)
		phone_leaves();
	let_driver_run();
	starts = zephyr.starts;
	pass(5 * pause_ticks);
	CHECK(zephyr.starts == starts && zephyr.advertises == !stays);
	if (stays)
		phone_leaves();
	CHECK(zephyr.advertises && !smlm_bluetooth_outstanding());
	/* Of what is advertised only the reading has this byte. */
	CHECK(memchr(zephyr.air.advertisement.bytes, reading_of[0],
	    zephyr.air.advertisement.count) != NULL);
}

/*
 * The engine's thread is held from the start on: a phone comes, reads, writes,
 * listens and leaves, each of its callbacks returns, and what Zephyr runs behind
 * them runs, which gives the connection back and has the board advertise.
 */
static void
test_phone_beside_engine(uint32_t unused)
{
	(void)unused;
	meet();
	for (uint32_t phones = 1; phones <= 3; phones++) {
		CHECK(phone_connected() == phones);
		CHECK(phone_finds(0, phones == 1 ? "F" : "x"));
		CHECK(phone_sets(0, "older") == 0 && phone_sets(0, "x") == 0);
		CHECK(phone_finds(0, "x"));
		phone_subscribes(1, true);
		phone_leaves();
		CHECK(zephyr.advertises && zephyr.starts == phones + 1);
		if (phones < 3)
			phone_comes();
	}
	/* What the engine then finds: one signal, and every write counted. */
	CHECK(smlm_bluetooth_written[0].signaled == 1);
	CHECK(program_counts(0) == 6 && holds(0, "x"));
}

/* ---- the port made quiet ---- */

/* What the driver's thread is in the middle of when it is to retire. */
enum { SENDING, STORAGE_KEPT, RECYCLED_LATE, ADVERTISING, OUTSTANDING, NOT_RESET,
	NOT_ENDED, NOT_STARTED, PART_REFUSED, NEVER_BEGUN, GIVEN_UP };

/* An engine that has the radio, up to that point. */
static void
begin_first(uint32_t point)
{
	if (point == PART_REFUSED) {
		zephyr.refuses_service = 2;
		bind_all(board_of("two_apps"));
		smlm_bluetooth_start();
		CHECK(driver.sleeps && zephyr.services == 1);
		return;
	}
	if (point <= RECYCLED_LATE) {
		meet();
		phone_subscribes(0, true);
		CHECK(phone_sets(1, "x") == 0);
		zephyr.sending_waits = zephyr.phone_is_mute = point == SENDING;
		zephyr.keeps_storage = point == STORAGE_KEPT;
		zephyr.recycles_late = point == RECYCLED_LATE;
		writes(0, "a");
		CHECK(smlm_bluetooth_connected() && !smlm_bluetooth_advertises());
		return;
	}
	offer(0, SMLM_BLUETOOTH_VALUE_BYTES, READS | WRITES | LISTENS);
	zephyr.enable_error = point == NOT_STARTED ? -1 : 0;
	zephyr.refuses = point == OUTSTANDING ? ADVERTISEMENT : 0;
	zephyr.refuses_end = point == NOT_ENDED;
	zephyr.refuses_reset = point == NOT_RESET;
	if (point != NEVER_BEGUN)
		smlm_bluetooth_start();
}

/*
 * The firmware gives an engine up and has another one, with another service.  Nothing
 * of the radio's is left behind for it, and the driver's thread keeps the first's
 * devices only until it has said that the port is quiet.  To ask for that again, before
 * it is or after, changes nothing.
 */
static void
test_given_up(uint32_t point)
{
	const bool asks_again = point == NOT_RESET || point == NOT_ENDED;
	const bool waits = point <= STORAGE_KEPT || asks_again;
	uint32_t rung;

	begin_first(point);
	rung = rings;
	smlm_bluetooth_quiesce();
	CHECK(smlm_bluetooth_quiet() == !waits);
	if (waits) {
		smlm_bluetooth_quiesce();
		CHECK(rings == rung && !smlm_bluetooth_quiet());
	}
	/* The phone stays, and takes nothing. */
	if (point == SENDING)
		let_driver_run();
	if (point == STORAGE_KEPT)
		storage_given_back();
	if (asks_again)
		pass(pause_ticks);
	CHECK(smlm_bluetooth_quiet() && !smlm_bluetooth_started());
	CHECK(point == NEVER_BEGUN || (driver.ended && rings == rung + 1));
	CHECK(!zephyr.recycled_waits);
	CHECK(!zephyr.ready && !zephyr.advertises && phone_connected() == 0);
	CHECK(zephyr.row_count == 0 && zephyr.services == 0);
	CHECK(!smlm_bluetooth_outstanding() && smlm_bluetooth_refused() == 0);

	smlm_bluetooth_quiesce();
	give_arena_up();
	zephyr = (zephyr_t){ 0 };
	offer(7, 2, READS | WRITES);
	smlm_bluetooth_start();
	CHECK(smlm_bluetooth_started() && smlm_bluetooth_advertises());
	CHECK(zephyr.starts == 1 && zephyr.services == 1);
	phone_comes();
	CHECK(phone_finds(0, "F") && program_counts(0) == 0);
	CHECK(phone_sets(0, "y") == 0 && holds(0, "y"));
	phone_leaves();
	CHECK(zephyr.advertises && smlm_bluetooth_advertises());
	CHECK(given_up_are_left());
}

/*
 * What a program names is what its engine has of the radio: neither kind, for which no
 * radio starts; a characteristic alone, which is advertised under the board's own name;
 * the advertisement alone; or both.  Each engine is given up, and one with the other
 * choice follows it.
 */
enum { CHARACTERISTIC = 1, DATA = 2 };

static void
run_engine_with(uint32_t named)
{
	static const uint8_t own_name[] = "SML-M-3F2A";
	const smlm_advertisement_packet_t *answer = &zephyr.air.scan_answer;
	const uint32_t rung = rings;

	zephyr = (zephyr_t){ 0 };
	if (named == (CHARACTERISTIC | DATA))
		(void)advertising_board();
	else if (named == CHARACTERISTIC)
		offer(0, 1, READS);
	else if (named == DATA)
		bind_advertisement(&board_that_advertises()->lines);
	smlm_bluetooth_start();
	CHECK(smlm_bluetooth_advertises() == (named != 0));
	CHECK(zephyr.services == (named & CHARACTERISTIC));
	CHECK(named != 0 || zephyr.calls == 0);
	CHECK(named == 0 || ((zephyr.param.options & BT_LE_ADV_OPT_CONN) != 0) ==
	    ((named & CHARACTERISTIC) != 0));
	CHECK((named == CHARACTERISTIC) ==
	    (answer->count == sizeof(own_name) - 1 + 2 &&
	    memcmp(&answer->bytes[2], own_name, sizeof(own_name) - 1) == 0));
	if ((named & DATA) != 0) {
		advertise(reading_of, sizeof(reading_of));
		CHECK(zephyr.updates == 1);
		advertiser_ends();
		CHECK(zephyr.updates == 2 && !smlm_bluetooth_outstanding());
	}
	if ((named & CHARACTERISTIC) != 0) {
		phone_comes();
		CHECK(phone_finds(0, "F"));
	}
	smlm_bluetooth_quiesce();
	CHECK(smlm_bluetooth_quiet() && rings == rung + (named != 0));
	CHECK(zephyr.row_count == 0 && !zephyr.ready && phone_connected() == 0);
	give_arena_up();
}

static void
test_follows_the_program(uint32_t named)
{
	run_engine_with(named);
	run_engine_with(named ^ (CHARACTERISTIC | DATA));
	CHECK(given_up_are_left());
}

static const case_t cases[] = {
	{ "test_given_up", test_given_up, GIVEN_UP },
	{ "test_follows_the_program", test_follows_the_program, 4 },
	{ "test_table", test_table, COUNT(smlm_bluetooth_check_vector) },
	{ "test_table_refused", test_table_refused, 3 },
	{ "test_reads", test_reads, COUNT(smlm_phone_read) },
	{ "test_writes", test_writes, 2 * COUNT(smlm_phone_write) },
	{ "test_told", test_told, 1 },
	{ "test_told_refused", test_told_refused, 1 },
	{ "test_changed_while_sending", test_changed_while_sending, 4 },
	{ "test_sending_waits_long", test_sending_waits_long, 2 },
	{ "test_message_beside_mute_phone", test_message_beside_mute_phone, 1 },
	{ "test_packets_too_short", test_packets_too_short, 1 },
	{ "test_leaves_while_sending", test_leaves_while_sending, 1 },
	{ "test_leaves_at_each_step", test_leaves_at_each_step, 12 },
	{ "test_leaves_nothing_behind", test_leaves_nothing_behind, 6 },
	{ "test_link_without_end", test_link_without_end, 10 },
	{ "test_link_that_ends", test_link_that_ends, 18 },
	{ "test_not_started_again", test_not_started_again, 1 },
	{ "test_given_up_without_end", test_given_up_without_end, 1 },
	{ "test_connected", test_connected, 2 },
	{ "test_gone_before_told", test_gone_before_told, 1 },
	{ "test_storage_kept", test_storage_kept, 1 },
	{ "test_start_refused_behind_phone", test_start_refused_behind_phone,
	    ENABLE },
	{ "test_comes_while_updating", test_comes_while_updating,
	    2 * SCAN_ANSWER },
	{ "test_phone_beside_engine", test_phone_beside_engine, 1 },
};

int
main(int argc, char *argv[])
{
	return (run_cases(cases, COUNT(cases), argc, argv));
}
