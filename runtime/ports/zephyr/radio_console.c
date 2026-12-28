/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The console that is a Bluetooth service: radio_console.h.
 *
 * Seed: SMLM_ZEPHYR_SEED_TAKES_IN_EVERY_START has the row that takes bytes in the table
 * of a start that runs a program too.
 */

#include "bluetooth_port.h"
#include "console_identifier.h"
#include "radio_console.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_ready.h"

enum {
	/* Room for a few lines, whose rest waits for more. */
	OUT_BYTES = 512,
	/* The most that goes out at once: a value of Zephyr's longest packet. */
	TOLD_BYTES = 244,
};

/* The console's characteristics, which are the firmware's in every start. */
static smlm_zephyr_rows_t to_host, to_board;

/* What this start has of the console, settled before the radio starts. */
static struct {
	bool	served;
	bool	takes;
	uint8_t	service[SMLM_BLUETOOTH_IDENTIFIER_BYTES];
	uint8_t	to_host[SMLM_BLUETOOTH_IDENTIFIER_BYTES];
	uint8_t	to_board[SMLM_BLUETOOTH_IDENTIFIER_BYTES];
} rows;

/*
 * Under the lock: what waits to be told, which belongs to one opening, whose end drops
 * it, and the link that listens, or 0.
 */
static struct {
	uint32_t	link;
	uint32_t	openings;
	uint8_t		bytes[OUT_BYTES];
	uint32_t	put;
	uint32_t	got;
} out;

/* ---- the table ---------------------------------------------------------- */

void
smlm_radio_console_serve(bool takes)
{
	rows.served = true;
	rows.takes = takes;
#ifdef SMLM_ZEPHYR_SEED_TAKES_IN_EVERY_START
	rows.takes = true;
#endif
	smlm_bluetooth_console_identifier(SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_SERVICE,
	    rows.service);
	smlm_bluetooth_console_identifier(SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_TO_HOST,
	    rows.to_host);
	smlm_bluetooth_console_identifier(SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_TO_BOARD,
	    rows.to_board);
}

bool
smlm_radio_console_serves(void)
{
	return (rows.served);
}

bool
smlm_radio_console_takes(void)
{
	return (rows.takes);
}

bool
smlm_radio_console_has(const void *characteristic)
{
	return (characteristic == &to_host || characteristic == &to_board);
}

const uint8_t *
smlm_radio_console_service(void)
{
	return (rows.service);
}

/* The one that listens is the first of all, where a computer looks for it. */
bool
smlm_radio_console_add(void)
{
	static const uint8_t says[] = { 'S', 'a', 'y', 's' };
	static const uint8_t takes[] = { 'T', 'a', 'k', 'e', 's' };
	smlm_zephyr_characteristic_t row = { .itself = &to_host,
	    .service = rows.service,
	    .identifier = rows.to_host, .description = says,
	    .description_bytes = sizeof(says), .begins = true, .listens = true };

	if (!rows.served)
		return (true);
	if (!smlm_zephyr_bluetooth_add(&to_host, &row))
		return (false);
	if (!rows.takes)
		return (true);
	row = (smlm_zephyr_characteristic_t){ .itself = &to_board,
	    .service = rows.service,
	    .identifier = rows.to_board, .description = takes,
	    .description_bytes = sizeof(takes), .writes = true };
	return (smlm_zephyr_bluetooth_add(&to_board, &row));
}

/* ---- what the board says ------------------------------------------------ */

const uint32_t smlm_zephyr_usb_repeat_ms = 0;

uint32_t
smlm_zephyr_usb_opening(void)
{
	uint32_t opening;

	smlm_bluetooth_lock();
	opening = out.link == 0 ? 0 : out.openings;
	smlm_bluetooth_unlock();
	return (opening);
}

size_t
smlm_zephyr_usb_offer(uint32_t opening, const uint8_t *bytes, size_t count)
{
	size_t taken = 0;

	smlm_bluetooth_lock();
	if (out.link != 0 && opening == out.openings) {
		while (taken < count && out.put - out.got < OUT_BYTES)
			out.bytes[out.put++ % OUT_BYTES] = bytes[taken++];
	}
	smlm_bluetooth_unlock();
	if (taken > 0)
		smlm_bluetooth_wake();
	return (taken);
}

void
smlm_radio_console_listens(uint32_t link)
{
	smlm_bluetooth_lock();
	if (link != 0)
		out.openings = out.openings == UINT32_MAX ? 1 : out.openings + 1;
	out.link = link;
	out.got = out.put;
	smlm_bluetooth_unlock();
	smlm_bluetooth_ring();
}

/* Takes what fits one value of the link that listens, and gives how much and whose. */
static uint32_t
take(uint8_t value[TOLD_BYTES], uint32_t *link)
{
	uint32_t room, count = 0;

	smlm_bluetooth_lock();
	*link = out.link;
	smlm_bluetooth_unlock();
	room = *link == 0 ? 0 : smlm_zephyr_bluetooth_room(*link);
	room = room < TOLD_BYTES ? room : TOLD_BYTES;
	smlm_bluetooth_lock();
	if (*link == out.link) {
		while (count < room && out.got != out.put)
			value[count++] = out.bytes[out.got++ % OUT_BYTES];
	}
	smlm_bluetooth_unlock();
	return (count);
}

/*
 * What Zephyr refuses is lost, and the line with it, whose reader tells by its check;
 * each line that matters is said again.
 */
void
smlm_radio_console_tell(void)
{
	static uint8_t value[TOLD_BYTES];
	uint32_t link, count;

	while ((count = take(value, &link)) > 0) {
		(void)smlm_bluetooth_tell(link, &to_host, value, count);
		smlm_bluetooth_ring();
	}
}

/* ---- what a computer writes --------------------------------------------- */

/* A stream has no place but its end, and no part that comes ahead of the whole. */
smlm_bluetooth_answer_t
smlm_radio_console_write(const void *characteristic, uint32_t offset,
    const uint8_t *bytes, uint32_t count, bool part)
{
	if (!rows.takes || characteristic != &to_board)
		return (SMLM_BLUETOOTH_ANSWER_WRITE_NOT_PERMITTED);
	if (part || offset != 0)
		return (SMLM_BLUETOOTH_ANSWER_NOT_SUPPORTED);
	smlm_zephyr_usb_received(bytes, count);
	return (SMLM_BLUETOOTH_ANSWER_SERVED);
}

void
smlm_radio_console_link_ended(void)
{
	smlm_radio_console_listens(0);
	if (rows.takes)
		smlm_ready_link_ended();
}
