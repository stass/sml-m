/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A board's entries STORE (ports/store/store_devices.h): which images the check of its unit
 * refuses at a load, each hand-assembled from one that is admitted; whose values a start
 * hands out; and what its calls cost.
 */

#include <stdlib.h>
#include <string.h>

#include "assembly.h"
#include "container_samples.h"
#include "defs.h"
#include "smlm_image.h"
#include "smlm_isa.h"
#include "store_check.h"
#include "store_devices.h"
#include "unit.h"

enum {
	GET = SMLM_KINDS_OPERATION_Store_number_get,
	SET = SMLM_KINDS_OPERATION_Store_number_set,
	KEY = SMLM_KINDS_PARAMETER_Store_number_key,
	FIRST = SMLM_KINDS_PARAMETER_Store_number_first,
	PARAMETERS = SMLM_KINDS_PARAMETERS_Store_number,
	READ = SMLM_KINDS_OPERATION_Store_bytes_read,
	WRITE = SMLM_KINDS_OPERATION_Store_bytes_write,
	MOST = SMLM_KINDS_PARAMETER_Store_bytes_bytes,
	KEEP = SMLM_KINDS_END_Store_number_keep,
	HZ = 1000,
};

/* One list of parameters states either kind: its key, and a first value or the most bytes. */
static_assert(PARAMETERS == SMLM_KINDS_PARAMETERS_Store_bytes &&
    KEY == SMLM_KINDS_PARAMETER_Store_bytes_key && FIRST == MOST &&
    KEEP == SMLM_KINDS_END_Store_bytes_keep);

/* ---- a board ---- */

static smlm_store_devices_t kept;
static smlm_store_devices_t *kept_at = &kept;
static uint8_t memory[SMLM_STORE_UNITS][SMLM_STORE_SLOTS][SMLM_STORE_SLOT_BYTES];
static uint32_t reads, changes;	/* of the memory */

enum { NUMBERS, BYTES };	/* the entries */
static const smlm_device_t devices[] = {
	[NUMBERS] = SMLM_STORE_NUMBER_ENTRY(&kept_at, 0),
	[BYTES] = SMLM_STORE_BYTES_ENTRY(&kept_at, 0) };
static const smlm_unit_t units[] = { { .check = smlm_store_check } };
static const smlm_board_t board = { .devices = devices, .units = units,
    .device_count = 2, .unit_count = 1 };

static void
carry_out(const smlm_range_op_t *op)
{
	uint8_t *const slot = memory[op->unit][op->slot];

	if (op->work == SMLM_RANGE_READ) {
		reads++;
		memcpy(op->to, slot, SMLM_STORE_SLOT_BYTES);
		return;
	}
	changes++;
	if (op->work == SMLM_RANGE_ERASE)
		memset(slot, 0xFF, sizeof(memory[op->unit]));
	else
		memcpy(slot, op->from, SMLM_STORE_SLOT_BYTES);
}

/* What is due at the instant now. */
static void
turn(uint64_t now)
{
	smlm_range_op_t op;

	while ((op = smlm_store_devices_next(&kept, now)).work !=
	    SMLM_RANGE_NOTHING) {
		carry_out(&op);
		smlm_store_ended(&kept.store, true);
	}
}

static void
settle(void)
{
	uint64_t wake;

	while ((wake = smlm_store_wake(&kept.store)) != SMLM_NEVER)
		turn(wake);
}

/* ---- loads ---- */

static uint64_t
now(void *ctx SMLM_UNUSED)
{
	return (0);
}

static void
alarm_at(void *ctx SMLM_UNUSED, uint64_t at SMLM_UNUSED)
{
}

/* An engine of two apps, and the memory it was lent. */
typedef struct host {
	smlm_engine_t	*e;
	void		*arena;
} host_t;

static void
host_open(smlm_unit_t *unit, host_t *h)
{
	const smlm_port_t port = { .now = now, .alarm = alarm_at,
	    .tick_hz = HZ };
	const smlm_config_t cfg = { .apps = 2, .normal_bytes = 16384,
	    .kinds = smlm_kinds_table, .kind_count = SMLM_KINDS_COUNT,
	    .board = &board };
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };

	smlm_store_devices_open(&kept, HZ, SMLM_STORE_RP2040_PACE_MS);
	SMLM_CHECK_EQ(unit, smlm_size_arenas(&arena, 1, &cfg), SMLM_OK);
	arena.base = h->arena = smlm_unit_alloc(arena.bytes);
	SMLM_CHECK_EQ(unit, smlm_init(&h->e, &arena, 1, &cfg, &port), SMLM_OK);
}

/*
 * A value of an image: the last byte of its key, whose others are 'k', and a number's
 * first value, or the most of a value of bytes.
 */
typedef struct value {
	uint8_t	key;
	int32_t	first;
	uint8_t	most;		/* 0 for a number */
} value_t;

static uint32_t
entry_of(const value_t *value)
{
	return (value->most == 0 ? NUMBERS : BYTES);
}

static int64_t
stated_of(const value_t *value)
{
	return (value->most == 0 ? value->first : value->most);
}

/*
 * Loads an app that has the count values, as many as a process may have in its first
 * process and the rest in a second, which return at once.
 */
static smlm_err
load(const host_t *h, const value_t *stated, uint32_t count)
{
	static const uint8_t table[] = { 0, 0, 0, 15 };
	static uint8_t image[SMLM_SAMPLE_MAX];
	static smlm_sample_need_t needs[SMLM_SAMPLE_NEEDS];
	static uint8_t keys[SMLM_SAMPLE_NEEDS][SMLM_STORE_KEY_BYTES];
	static int64_t values[SMLM_SAMPLE_NEEDS][PARAMETERS];
	static char names[SMLM_SAMPLE_NEEDS][2];
	const uint32_t first = count < SMLM_IMAGE_GREATEST_NEEDS ? count :
	    SMLM_IMAGE_GREATEST_NEEDS;
	const smlm_class_t classes[] = {
		{ .stack_bytes = 64, .heap_space_bytes = 64, SMLM_STARTS(1),
		    .needs = first },
		{ .stack_bytes = 64, .heap_space_bytes = 64, SMLM_STARTS(1),
		    .needs = count - first } };
	smlm_asm_t code = { .size = 0 };
	size_t size;

	for (uint32_t i = 0; i < count; i++) {
		memset(keys[i], 'k', sizeof(keys[i]));
		keys[i][SMLM_STORE_KEY_BYTES - 1] = stated[i].key;
		values[i][KEY] = SMLM_SAMPLE_STRING(SMLM_STORE_KEY_BYTES);
		values[i][FIRST] = stated_of(&stated[i]);
		names[i][0] = (char)('a' + i);
		needs[i] = (smlm_sample_need_t){ .field = names[i],
		    .asked = "STORE", .values = values[i],
		    .value_count = PARAMETERS,
		    .end = KEEP,
		    .strings = keys[i], .strings_bytes = sizeof(keys[i]) };
		memcpy(needs[i].kind,
		    devices[entry_of(&stated[i])].kind->identification,
		    sizeof(needs[i].kind));
	}
	smlm_op_ret(&code, 0, 0);
	size = smlm_asm_finish(&code);
	size = count == 0 ? smlm_sample_app(code.bytes, size, table,
	    sizeof(table), classes, 1, image) :
	    smlm_sample_devices_app(code.bytes, size, table, sizeof(table),
	    classes, count > first ? 2 : 1, needs, image);
	return (smlm_load(h->e, &(smlm_image_t){ .bytes = image, .size = size },
	    &(smlm_policy_t){ .entry_count = SMLM_EVERY_ENTRY }, NULL));
}

/* Whether the last load was refused by the check, for the rule, at the need. */
static bool
refused(const host_t *h, smlm_store_rule_t rule, uint32_t need)
{
	smlm_health_report_t report;

	smlm_health(h->e, &report);
	return (report.refusal.rule == SMLM_RULE_UNIT_CHECK_REFUSED &&
	    report.refusal.check == (uint32_t)rule &&
	    report.refusal.need == need);
}

/* SMLM_STORE_NUMBERS numbers and one more, each of a key of its own. */
static void
fill(value_t numbers[static SMLM_STORE_NUMBERS + 1])
{
	for (uint32_t i = 0; i <= SMLM_STORE_NUMBERS; i++)
		numbers[i] = (value_t){ .key = (uint8_t)i,
		    .first = (int32_t)i - 9 };
}

static void
test_key_twice(smlm_unit_t *unit)
{
	value_t numbers[SMLM_STORE_NUMBERS + 1];
	host_t h;

	fill(numbers);
	host_open(unit, &h);
	numbers[5].key = numbers[2].key;
	SMLM_CHECK_EQ(unit, load(&h, numbers, 6), SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, refused(&h, SMLM_STORE_RULE_KEY_TWICE, 5));
	/* A key is one value's, whatever the kinds. */
	numbers[5].most = 3;
	SMLM_CHECK_EQ(unit, load(&h, numbers, 6), SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, refused(&h, SMLM_STORE_RULE_KEY_TWICE, 5));
	numbers[5].key = 5;
	SMLM_CHECK_EQ(unit, load(&h, numbers, 6), SMLM_OK);
	free(h.arena);
}

static void
test_past_the_room(smlm_unit_t *unit)
{
	value_t numbers[SMLM_STORE_NUMBERS + 1];
	host_t h;

	fill(numbers);
	host_open(unit, &h);
	SMLM_CHECK_EQ(unit, load(&h, numbers, SMLM_STORE_NUMBERS + 1),
	    SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, refused(&h, SMLM_STORE_RULE_ROOM, SMLM_STORE_NUMBERS));
	SMLM_CHECK_EQ(unit, load(&h, numbers, SMLM_STORE_NUMBERS),
	    SMLM_OK);
	free(h.arena);
}

/* Bytes count at their most, and as many values as any program can have find places. */
static void
test_bytes_past_the_room(smlm_unit_t *unit)
{
	value_t stated[] = { { .key = 1, .most = 200 }, { .key = 2 },
	    { .key = 3, .most = 11 } };
	value_t shortest[SMLM_STORE_VALUES + 1];
	host_t h;

	host_open(unit, &h);
	SMLM_CHECK_EQ(unit, load(&h, stated, 3), SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, refused(&h, SMLM_STORE_RULE_ROOM, 2));
	stated[2].most = 10;
	SMLM_CHECK_EQ(unit, load(&h, stated, 3), SMLM_OK);
	free(h.arena);

	for (uint32_t i = 0; i <= SMLM_STORE_VALUES; i++)
		shortest[i] = (value_t){ .key = (uint8_t)i, .most = 1 };
	host_open(unit, &h);
	SMLM_CHECK_EQ(unit, load(&h, shortest, SMLM_STORE_VALUES + 1),
	    SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, refused(&h, SMLM_STORE_RULE_ROOM, SMLM_STORE_VALUES));
	SMLM_CHECK_EQ(unit, load(&h, shortest, SMLM_STORE_VALUES), SMLM_OK);
	free(h.arena);
}

/* An app without a kept value is admitted beside one that has some. */
static void
test_second_app(smlm_unit_t *unit)
{
	const value_t first[] = { { .key = 1 }, { .key = 2 } };
	const value_t other[] = { { .key = 3 } };
	host_t h;

	host_open(unit, &h);
	SMLM_CHECK_EQ(unit, load(&h, first, 2), SMLM_OK);
	SMLM_CHECK_EQ(unit, load(&h, other, 1), SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, refused(&h, SMLM_STORE_RULE_ONE_APP, 0));
	SMLM_CHECK_EQ(unit, load(&h, other, 0), SMLM_OK);
	free(h.arena);
}

/* A start reads the range once, and one without a kept value never. */
static void
test_start_reads(smlm_unit_t *unit)
{
	const value_t number = { .key = 1 };
	host_t h;

	for (uint32_t count = 0; count <= 1; count++) {
		host_open(unit, &h);
		SMLM_CHECK_EQ(unit, load(&h, &number, count), SMLM_OK);
		SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
		reads = changes = 0;
		settle();
		SMLM_CHECK_EQ(unit, reads,
		    count * SMLM_STORE_UNITS * SMLM_STORE_SLOTS);
		SMLM_CHECK_EQ(unit, changes, 0);
		SMLM_CHECK_EQ(unit, kept.store.state, SMLM_STORE_SAVING);
		free(h.arena);
	}
}

/* ---- the calls, on places that no engine reserves ---- */

/* A place of either kind: a number's is no more than a value of bytes has at its most. */
typedef struct place {
	alignas(smlm_store_bytes_t) uint8_t all[sizeof(smlm_store_bytes_t) +
	    2 * SMLM_STORE_GREATEST_BYTES];
} place_t;

static place_t places[SMLM_STORE_VALUES];

/* A start with the count values, which has read the range. */
static void
start(const value_t *stated, uint32_t count)
{
	smlm_store_devices_open(&kept, HZ, SMLM_STORE_RP2040_PACE_MS);
	for (uint32_t i = 0; i < count; i++) {
		const int64_t parameters[PARAMETERS] = {
			[KEY] = SMLM_STORE_KEY_BYTES,
			[FIRST] = stated_of(&stated[i]) };
		const uint8_t key[SMLM_STORE_KEY_BYTES] = { stated[i].key };
		const smlm_device_t *entry = &devices[entry_of(&stated[i])];

		memset(&places[i], 0, sizeof(places[i]));
		entry->configure(entry->state, NULL, &places[i], parameters,
		    key, KEEP);
	}
	turn(0);
}

static int32_t
get(uint32_t place)
{
	return ((int32_t)devices[NUMBERS].calls[GET](&places[place], 0, 0, 0));
}

static void
set(uint32_t place, int32_t to)
{
	(void)devices[NUMBERS].calls[SET](&places[place], (uint32_t)to, 0, 0);
}

/* What the read or the write of the bytes at a place lends; false where it refuses. */
static bool
lends(uint32_t place, uint32_t operation, smlm_lent_t *lent)
{
	return (devices[BYTES].scopes[operation].open(&places[place], 0, 0, 0,
	    lent) == 0);
}

/* Writes a text, as the basis does: into what the device lends, and then the end. */
static void
write_text(uint32_t place, const char *text)
{
	const smlm_scope_t *scope = &devices[BYTES].scopes[WRITE];
	const uint32_t length = (uint32_t)strlen(text);
	smlm_lent_t lent;

	if (!lends(place, WRITE, &lent))
		abort();
	if (length > lent.length) {
		memcpy(lent.room, text, lent.length);
		scope->discard(&places[place]);
		return;
	}
	memcpy(lent.room, text, length);
	scope->close(&places[place], length);
}

static bool
reads_text(uint32_t place, const char *text)
{
	smlm_lent_t lent;
	bool same;

	if (!lends(place, READ, &lent))
		return (false);
	same = lent.length == strlen(text) &&
	    memcmp(lent.bytes, text, lent.length) == 0;
	devices[BYTES].scopes[READ].close(&places[place], lent.length);
	return (same);
}

/*
 * As many numbers as a board keeps, each set to one of its own, are theirs in the next
 * start in whatever order the program states them; one that was never set has the first
 * value that its line then states, and one that was set has no more of it.
 */
static void
test_values_by_key(smlm_unit_t *unit)
{
	value_t numbers[SMLM_STORE_NUMBERS + 1], turned[SMLM_STORE_NUMBERS];

	memset(memory, 0xFF, sizeof(memory));
	fill(numbers);
	start(numbers, SMLM_STORE_NUMBERS);
	for (uint32_t i = 0; i < SMLM_STORE_NUMBERS; i++) {
		SMLM_CHECK_EQ(unit, get(i), numbers[i].first);
		if (i != 0)
			set(i, INT32_MIN + (int32_t)i);
	}
	settle();

	for (uint32_t i = 0; i < SMLM_STORE_NUMBERS; i++) {
		turned[i] = numbers[SMLM_STORE_NUMBERS - 1 - i];
		turned[i].first = 1000;
	}
	start(turned, SMLM_STORE_NUMBERS);
	for (uint32_t i = 0; i < SMLM_STORE_NUMBERS; i++)
		SMLM_CHECK_EQ(unit, get(i), turned[i].key == 0 ? 1000 :
		    INT32_MIN + turned[i].key);
}

/* Whether the store has bytes of the kind of bytes under the key. */
static bool
has_bytes(smlm_store_value_t *value)
{
	value->kept = false;
	smlm_store_hand(&kept.store.sequence, value);
	return (value->kept);
}

/*
 * Bytes under a number's key are no number: it has its first value, and they stay, also
 * while another number is saved, until it is set.
 */
static void
test_bytes_under_the_key(smlm_unit_t *unit)
{
	const value_t numbers[] = { { .key = 1, .first = 7 }, { .key = 2 } };
	uint8_t bytes[SMLM_STORE_NUMBER_BYTES] = { 9, 9, 9, 9 };
	smlm_store_value_t value = { .key = 1, .bytes = bytes,
	    .kind = SMLM_STORE_VALUE_KIND_BYTES, .most = sizeof(bytes),
	    .length = sizeof(bytes), .kept = true };
	smlm_store_slot_t slot;

	memset(memory, 0xFF, sizeof(memory));
	(void)smlm_store_make(&slot, &(smlm_store_sequence_t){ .slot = NULL },
	    &value, 1, 1);
	memcpy(memory[0][0], slot.bytes, sizeof(slot.bytes));
	start(numbers, 2);
	SMLM_CHECK(unit, has_bytes(&value));
	SMLM_CHECK_EQ(unit, get(0), 7);
	set(1, 5);
	settle();
	SMLM_CHECK(unit, has_bytes(&value));
	set(0, 8);
	settle();
	SMLM_CHECK(unit, !has_bytes(&value));
	start(numbers, 2);
	SMLM_CHECK(unit, get(0) == 8 && get(1) == 5);
}

/*
 * A call touches no memory.  A set is saved a rest behind the loop's turn before it, as
 * it then stands; one to what the value is already owes nothing; and a holder's end
 * leaves the value.
 */
static void
test_calls(smlm_unit_t *unit)
{
	const value_t number = { .key = 1, .first = 7 };

	memset(memory, 0xFF, sizeof(memory));
	start(&number, 1);
	turn(100);
	reads = changes = 0;
	set(0, 8);
	set(0, -9);
	SMLM_CHECK_EQ(unit, get(0), -9);
	devices[NUMBERS].reset(&places[0], KEEP);
	SMLM_CHECK_EQ(unit, get(0), -9);
	SMLM_CHECK_EQ(unit, reads + changes, 0);
	SMLM_CHECK(unit, smlm_store_wake(&kept.store) ==
	    100 + SMLM_STORE_REST_MS);
	settle();
	SMLM_CHECK_EQ(unit, changes, 2);	/* an erase, and one write */

	set(0, -9);
	SMLM_CHECK(unit, smlm_store_wake(&kept.store) == SMLM_NEVER);
	start(&number, 1);
	SMLM_CHECK_EQ(unit, get(0), -9);
}

/*
 * Bytes are none until they are written, and then those, whole: what has no room changes
 * nothing, nor does a span whose holder ended in it.  One span is lent at a time.  A write
 * touches no memory, and the next start has what was written last.
 */
static void
test_calls_of_bytes(smlm_unit_t *unit)
{
	const value_t saved = { .key = 1, .most = 4 };
	smlm_lent_t lent, other;

	memset(memory, 0xFF, sizeof(memory));
	start(&saved, 1);
	reads = changes = 0;
	SMLM_CHECK(unit, reads_text(0, ""));
	write_text(0, "five!");
	SMLM_CHECK(unit, reads_text(0, ""));
	SMLM_CHECK(unit, smlm_store_wake(&kept.store) == SMLM_NEVER);
	write_text(0, "four");
	write_text(0, "five!");
	SMLM_CHECK(unit, reads_text(0, "four"));

	SMLM_CHECK(unit, lends(0, WRITE, &lent) && lent.length == saved.most);
	memset(lent.room, 'x', lent.length);
	SMLM_CHECK(unit, !lends(0, WRITE, &other) && !lends(0, READ, &other));
	devices[BYTES].reset(&places[0], KEEP);
	SMLM_CHECK(unit, reads_text(0, "four"));
	SMLM_CHECK(unit, lends(0, READ, &lent) && !lends(0, WRITE, &other));
	devices[BYTES].reset(&places[0], KEEP);
	SMLM_CHECK_EQ(unit, reads + changes, 0);
	settle();
	SMLM_CHECK_EQ(unit, changes, 2);	/* an erase, and one write */

	write_text(0, "four");
	SMLM_CHECK(unit, smlm_store_wake(&kept.store) == SMLM_NEVER);
	write_text(0, "");
	settle();
	start(&saved, 1);
	SMLM_CHECK(unit, reads_text(0, ""));
	SMLM_CHECK(unit, kept.values[0].kept);
}

/*
 * What a line does not admit stays on the board, while another value is saved, for the
 * line that admits it again: a line of fewer bytes, and one that is a number's.
 */
static void
test_edits_of_a_line(smlm_unit_t *unit)
{
	const value_t other = { .key = 2 };
	const value_t whole[] = { { .key = 1, .most = 6 }, other };
	const value_t edited[] = { { .key = 1, .most = 5 }, { .key = 1 } };

	for (uint32_t i = 0; i < 2; i++) {
		memset(memory, 0xFF, sizeof(memory));
		start(whole, 2);
		write_text(0, "longer");
		settle();
		start((const value_t[]){ edited[i], other }, 2);
		if (edited[i].most != 0)
			SMLM_CHECK(unit, reads_text(0, ""));
		else
			SMLM_CHECK_EQ(unit, get(0), 0);
		set(1, 5);
		settle();
		start(whole, 2);
		SMLM_CHECK(unit, reads_text(0, "longer") && get(1) == 5);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_key_twice),
	SMLM_UNIT_CASE(test_past_the_room),
	SMLM_UNIT_CASE(test_bytes_past_the_room),
	SMLM_UNIT_CASE(test_second_app),
	SMLM_UNIT_CASE(test_start_reads),
	SMLM_UNIT_CASE(test_values_by_key),
	SMLM_UNIT_CASE(test_bytes_under_the_key),
	SMLM_UNIT_CASE(test_calls),
	SMLM_UNIT_CASE(test_calls_of_bytes),
	SMLM_UNIT_CASE(test_edits_of_a_line),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
