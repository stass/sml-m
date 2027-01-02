/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' devices that lend: see runner_streams.h. */

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "runner_streams.h"

/* Each table is in the order of the operations' names. */
const smlm_operation_t runner_bus_operations[] = {
	{ .results = 1, .form = SMLM_FORM_TAKE, .units = 1 },	/* answer */
	{ .arguments = 1, .results = 1, .form = SMLM_FORM_FILL,
	    .units = 1 } };					/* exchange */
const smlm_operation_t runner_tag_operations[] = {
	{ .results = 2, .form = SMLM_FORM_TAKE, .units = 1 } };	/* identify */

/* The number of each error case, one more than its place in name order. */
enum { TAKE_CLOSED = 1, TAKE_EMPTY, TAKE_FAILED, TAKE_LOST };
enum { SEND_BUSY = 1, SEND_CLOSED, SEND_FAILED };
enum { ANSWER_EMPTY = 1, ANSWER_NO_ANSWER, ANSWER_TIMEOUT,
	ANSWER_UNAVAILABLE };
enum { SPI_ANSWER_UNAVAILABLE = ANSWER_EMPTY + 1 };
enum { EXCHANGE_BUSY = 1, EXCHANGE_TOO_LARGE };
enum { IDENTIFY_REFUSED = 1 };

static uint64_t
words(uint32_t first, uint32_t second)
{
	return ((uint64_t)second << 32 | first);
}

void
runner_print_act(const runner_device_state_t *device, const char *act,
    uint32_t operation)
{
	printf("%" PRIu32 " %" PRIu32 " %s %" PRIu32 " %" PRIu32, device->slot,
	    runner_generation(device->slot), act, device->place, operation);
}

void
runner_print_bytes(const char *how, const uint8_t *bytes, uint32_t count)
{
	printf(" %s ", how);
	for (uint32_t i = 0; i < count; i++)
		printf("%02x", bytes[i]);
	puts(count == 0 ? "-" : "");
}

void
runner_print_opening(const runner_device_state_t *device, uint32_t operation,
    uint64_t answer, const smlm_lent_t *lent)
{
	runner_print_act(device, "opened", operation);
	if (answer != 0)
		printf(" = declined %" PRIu64 "\n", answer);
	else if (lent->room != NULL)
		printf(" = room %" PRIu32 "\n", lent->length);
	else
		runner_print_bytes("= lent", lent->bytes, lent->length);
}

/* What a reader meets, in this order; the end stays. */
typedef struct {
	enum { INPUT, PAUSE, LOSS, END }	 what;
	uint8_t					 count;	/* of bytes */
	uint8_t					 bytes[8];
} arrival_t;

/* Two frames of a counter behind a byte of noise, cut as they arrive. */
static const arrival_t arrivals[] = {
	{ INPUT, 7, { 0x00, 0xa7, 0x21, 0x00, 0x04, 0x9c, 0xff } },
	{ INPUT, 7, { 0x01, 0x02, 0x02, 0x03, 0xa7, 0x23, 0x00 } },
	{ PAUSE, 0, { 0 } },
	{ INPUT, 5, { 0x02, 0x05, 0x00, 0x09, 0x09 } },
	{ LOSS, 3, { 0 } },
	{ INPUT, 2, { 'h', 'i' } },
	{ END, 0, { 0 } },
};

static void
arrives(runner_device_state_t *device)
{
	const arrival_t *next = &arrivals[device->serial];

	if (next->what != INPUT ||
	    device->held_count + next->count > sizeof(device->held))
		return;
	memcpy(device->held + device->held_count, next->bytes, next->count);
	device->held_count += next->count;
	device->serial++;
}

static uint64_t
take_declined(runner_device_state_t *device, uint32_t status, uint32_t word)
{
	printf(" = declined %" PRIu32 " %" PRIu32 "\n", status, word);
	if (status == TAKE_LOST || status == TAKE_EMPTY)
		smlm_device_ready(device->ready);
	return (words(status, word));
}

/* The device in the second place fails where another ends. */
static uint64_t
take_open(void *state, uint32_t a, uint32_t b, uint32_t c, smlm_lent_t *lent)
{
	runner_device_state_t *device = state;
	const uint32_t dropped = device->dropped;
	const arrival_t *next;

	(void)a;
	(void)b;
	(void)c;
	runner_print_act(device, "opened", 1);
	if (device->out)
		return (take_declined(device, TAKE_EMPTY, 0));
	arrives(device);
	if (device->held_count > 0) {
		device->out = true;
		*lent = (smlm_lent_t){ .bytes = device->held,
			.length = device->held_count };
		runner_print_bytes("= lent", device->held, device->held_count);
		return (0);
	}
	next = &arrivals[device->serial];
	if (next->what == PAUSE) {
		device->serial++;
		return (take_declined(device, TAKE_EMPTY, 0));
	}
	device->dropped = 0;
	if (next->what == LOSS) {
		device->serial++;
		return (take_declined(device, TAKE_LOST, dropped + next->count));
	}
	if (dropped > 0)
		return (take_declined(device, TAKE_LOST, dropped));
	return (take_declined(device,
	    device->place == 1 ? TAKE_FAILED : TAKE_CLOSED, 0));
}

/*
 * What a take leaves is lent again with what follows, unless nothing follows
 * that could complete it.
 */
static void
take_close(void *state, uint32_t count)
{
	runner_device_state_t *device = state;

	runner_print_act(device, "closed", 1);
	printf(" prefix %" PRIu32 "\n", count);
	device->out = false;
	device->held_count -= count;
	memmove(device->held, device->held + count, device->held_count);
	if (count == 0 && arrivals[device->serial].what == PAUSE)
		device->serial++;
	if (count == 0 && arrivals[device->serial].what != INPUT) {
		device->dropped += device->held_count;
		device->held_count = 0;
	}
	smlm_device_ready(device->ready);
}

static uint64_t
reader_room(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	(void)a;
	(void)b;
	(void)c;
	runner_print_act(state, "called", 0);
	printf(" = %zu\n", sizeof(((runner_device_state_t *)state)->held));
	return (sizeof(((runner_device_state_t *)state)->held));
}

/* The room of each send; behind the last, the line has ended. */
enum { NO_ROOM = UINT8_MAX };
static const uint8_t rooms[] = { 16, 3, NO_ROOM, 16, 0, 16, 16, NO_ROOM, 16,
	16 };

/* Lends count bytes of room, all of a value that no program writes. */
static uint64_t
lend_room(runner_device_state_t *device, uint32_t count, smlm_lent_t *lent)
{
	device->out = true;
	memset(device->held, 0xee, sizeof(device->held));
	*lent = (smlm_lent_t){ .room = device->held, .length = count };
	printf(" = room %" PRIu32 "\n", count);
	return (0);
}

static void
close_fill(runner_device_state_t *device, uint32_t operation, uint32_t count)
{
	device->out = false;
	runner_print_act(device, "closed", operation);
	runner_print_bytes("sent", device->held, count);
}

static void
discard_fill(runner_device_state_t *device, uint32_t operation)
{
	device->out = false;
	runner_print_act(device, "closed", operation);
	puts(" nothing");
}

static uint64_t
send_open(void *state, uint32_t a, uint32_t b, uint32_t c, smlm_lent_t *lent)
{
	runner_device_state_t *device = state;
	uint32_t status;

	(void)a;
	(void)b;
	(void)c;
	runner_print_act(device, "opened", 0);
	if (device->serial == sizeof(rooms))
		status = device->place == 1 ? SEND_FAILED : SEND_CLOSED;
	else if (device->out || rooms[device->serial++] == NO_ROOM)
		status = SEND_BUSY;
	else
		return (lend_room(device, rooms[device->serial - 1], lent));
	if (status == SEND_BUSY)
		smlm_device_ready(device->ready);
	printf(" = declined %" PRIu32 "\n", status);
	return (status);
}

static void
send_close(void *state, uint32_t count)
{
	close_fill(state, 0, count);
}

static void
send_discard(void *state)
{
	discard_fill(state, 0);
}

/* The outcomes of the exchanges, in turn; one of no reply is a case. */
typedef struct {
	uint8_t	status;
	uint8_t	count;		/* of the reply's bytes */
	uint8_t	reply[2];
} outcome_t;

static const outcome_t outcomes[] = { { 0, 2, { 0x01, 0x90 } },
	{ ANSWER_TIMEOUT, 0, { 0 } }, { 0, 1, { 0x01 } },
	{ ANSWER_NO_ANSWER, 0, { 0 } }, { ANSWER_UNAVAILABLE, 0, { 0 } } };
static const outcome_t spi_outcomes[] = { { 0, 2, { 0x01, 0x90 } },
	{ SPI_ANSWER_UNAVAILABLE, 0, { 0 } }, { 0, 1, { 0xff } } };
/*
 * What the part on SPI answers to the one byte CONVERT, as an MCP3008 does: a bit
 * of no meaning, a zero, the ten bits of its reading and four bits more.  A part
 * that is not there reads as all ones, whose second bit is no zero.
 */
enum { CONVERT = 0x18 };
static const outcome_t converter_outcomes[] = {
	{ 0, 2, { 0x00, 0x00 } },	/* 0 */
	{ 0, 2, { 0x20, 0x00 } },	/* 512 */
	{ 0, 2, { 0xbf, 0xf5 } },	/* 1023 */
	{ 0, 2, { 0xff, 0xff } },
	{ SPI_ANSWER_UNAVAILABLE, 0, { 0 } },
	{ 0, 2, { 0xab, 0xc5 } },	/* 700 */
};

/* The most bytes that go either way. */
enum { BUS_ROOM = 4 };

/* dropped is 1 where an outcome waits for its take. */
static uint64_t
exchange_open(void *state, uint32_t count, uint32_t b, uint32_t c,
    smlm_lent_t *lent)
{
	runner_device_state_t *device = state;
	uint32_t status = EXCHANGE_BUSY;

	(void)b;
	(void)c;
	runner_print_act(device, "opened", 1);
	printf(" %" PRId32, (int32_t)count);
	if (!device->out && device->dropped == 0) {
		if (count <= BUS_ROOM)
			return (lend_room(device, BUS_ROOM, lent));
		status = EXCHANGE_TOO_LARGE;
	}
	printf(" = declined %" PRIu32 "\n", status);
	return (status);
}

static void
exchange_close(void *state, uint32_t count)
{
	runner_device_state_t *device = state;

	close_fill(device, 1, count);
	device->dropped = 1;
	smlm_device_ready(device->ready);
}

/* The part on SPI is a converter for as long as it is sent CONVERT. */
static void
spi_exchange_close(void *state, uint32_t count)
{
	runner_device_state_t *device = state;

	device->converts = count == 1 && device->held[0] == CONVERT;
	exchange_close(state, count);
}

static void
exchange_discard(void *state)
{
	discard_fill(state, 1);
}

static uint64_t
open_outcome(runner_device_state_t *device, const outcome_t *outcome,
    smlm_lent_t *lent)
{
	uint32_t status = outcome->status;

	runner_print_act(device, "opened", 0);
	if (device->out || device->dropped == 0)
		status = ANSWER_EMPTY;
	if (status == 0) {
		device->out = true;
		*lent = (smlm_lent_t){ .bytes = outcome->reply,
			.length = outcome->count };
		runner_print_bytes("= lent", outcome->reply, outcome->count);
		return (0);
	}
	if (status != ANSWER_EMPTY) {
		device->dropped = 0;
		device->serial++;
	}
	printf(" = declined %" PRIu32 "\n", status);
	return (status);
}

static uint64_t
answer_open(void *state, uint32_t a, uint32_t b, uint32_t c, smlm_lent_t *lent)
{
	runner_device_state_t *device = state;

	(void)a;
	(void)b;
	(void)c;
	return (open_outcome(device, &outcomes[device->serial %
	    (sizeof(outcomes) / sizeof(*outcomes))], lent));
}

static uint64_t
spi_answer_open(void *state, uint32_t a, uint32_t b, uint32_t c,
    smlm_lent_t *lent)
{
	runner_device_state_t *device = state;

	(void)a;
	(void)b;
	(void)c;
	if (device->converts)
		return (open_outcome(device, &converter_outcomes[device->serial %
		    (sizeof(converter_outcomes) /
		    sizeof(*converter_outcomes))], lent));
	return (open_outcome(device, &spi_outcomes[device->serial %
	    (sizeof(spi_outcomes) / sizeof(*spi_outcomes))], lent));
}

static void
answer_close(void *state, uint32_t count)
{
	runner_device_state_t *device = state;

	(void)count;
	device->out = false;
	device->dropped = 0;
	device->serial++;
	runner_print_act(device, "closed", 0);
	puts(" whole");
}

/* No reference, though it comes back where the callback's might. */
enum { REFUSED_WITH = 0x7ffffff5 };

/* The device names itself at every other request, and refuses the others. */
static uint64_t
identify_open(void *state, uint32_t a, uint32_t b, uint32_t c,
    smlm_lent_t *lent)
{
	static const uint8_t name[] = { 'l', 'm', '7', '5' };
	runner_device_state_t *device = state;

	(void)a;
	(void)b;
	(void)c;
	runner_print_act(device, "opened", 0);
	if (device->out || device->serial++ % 2 != 0) {
		printf(" = declined %d %d\n", IDENTIFY_REFUSED, REFUSED_WITH);
		return (words(IDENTIFY_REFUSED, REFUSED_WITH));
	}
	device->out = true;
	*lent = (smlm_lent_t){ .bytes = name, .length = sizeof(name) };
	runner_print_bytes("= lent", name, sizeof(name));
	return (0);
}

static void
identify_close(void *state, uint32_t count)
{
	runner_device_state_t *device = state;

	(void)count;
	device->out = false;
	runner_print_act(device, "closed", 0);
	puts(" whole");
}

/* In the place of a scoped operation, which no image that is admitted calls. */
static uint64_t
never(void *state, uint32_t a, uint32_t b, uint32_t c)
{
	(void)a;
	(void)b;
	(void)c;
	runner_print_act(state, "called", UINT32_MAX);
	puts(" = a scoped operation was called");
	return (0);
}

smlm_device_call_t *const runner_reader_calls[] = { reader_room, never };
smlm_device_call_t *const runner_writer_calls[] = { never };
smlm_device_call_t *const runner_bus_calls[] = { never, never };
smlm_device_call_t *const runner_tag_calls[] = { never };
const smlm_scope_t runner_reader_scopes[] = { { .open = NULL },
	{ .open = take_open, .close = take_close } };
const smlm_scope_t runner_writer_scopes[] = { { .open = send_open,
	.close = send_close, .discard = send_discard } };
const smlm_scope_t runner_bus_scopes[] = {
	{ .open = answer_open, .close = answer_close },
	{ .open = exchange_open, .close = exchange_close,
	    .discard = exchange_discard } };
const smlm_scope_t runner_spi_scopes[] = {
	{ .open = spi_answer_open, .close = answer_close },
	{ .open = exchange_open, .close = spi_exchange_close,
	    .discard = exchange_discard } };
const smlm_scope_t runner_tag_scopes[] = {
	{ .open = identify_open, .close = identify_close } };

void
runner_show_entry(const smlm_device_t entries[], uint32_t count,
    smlm_unit_binding_t *binding)
{
	for (uint32_t i = 0; i < count; i++)
		if (entries[i].calls == binding->entry->calls) {
			binding->entry = &entries[i];
			return;
		}
}
