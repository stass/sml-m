/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The storage that a driver keeps for a device, which the load that binds the
 * device reserves with the blocks of its app: that a need adds the bytes of its
 * place and no more, that a size which no arena has is refused, that a refused
 * load leaves nothing behind, that a shared heap gives way to the places, that the
 * engine's copy of a counted value decides, and that a driver finds its storage
 * zero and to itself.
 */

#include <stdlib.h>
#include <string.h>

#include "assembly.h"
#include "bound.h"
#include "container_samples.h"
#include "defs.h"
#include "engine.h"
#include "image_kinds.h"
#include "peers.h"
#include "refusal_text.h"
#include "smlm_image.h"
#include "smlmicro.h"
#include "text_queue.h"
#include "unit.h"

#define	COUNT(a)	(sizeof(a) / sizeof((a)[0]))

/* --------------------------------------------------------------- a board */

/* A pin; a part of a bus, told by its address; and a strip with its pixels. */
enum { PIN, PART, STRIP, KINDS };

#define	PIN_ID		{ 'p', 'i', 'n', 0, 0, 0, 0, 1 }
#define	PART_ID		{ 'p', 'a', 'r', 't', 0, 0, 0, 2 }
#define	STRIP_ID	{ 's', 't', 'r', 'i', 'p', 0, 0, 3 }

/* The parameters of a strip. */
enum { ORDER, PIXELS, LABEL, STRIP_PARAMETERS };

static const smlm_operation_t one_operation[] = { { .arguments = 0 } };
static const smlm_parameter_t part_parameters[] = {
	{ .least = 8, .greatest = 119, .identity = 1 } };
static const smlm_parameter_t strip_parameters[STRIP_PARAMETERS] = {
	[ORDER] = { .least = -1, .greatest = 8 },
	[PIXELS] = { .least = 0, .greatest = UINT32_MAX },
	[LABEL] = { .least = 0, .greatest = 4, .sort = SMLM_SORT_STRING } };

static const smlm_kind_t kinds[KINDS] = {
	[PIN] = { .operations = one_operation, .operation_count = 1,
	    .end_count = 1, .identification = PIN_ID },
	[PART] = { .operations = one_operation, .operation_count = 1,
	    .end_count = 1, .parameters = part_parameters,
	    .parameter_count = 1, .identification = PART_ID },
	[STRIP] = { .operations = one_operation, .operation_count = 1,
	    .end_count = 2, .parameters = strip_parameters,
	    .parameter_count = STRIP_PARAMETERS, .identification = STRIP_ID,
	    .setting = 1 } };

/* The bytes of a part's place, and of a strip's beside its pixels. */
enum { PART_BYTES = 20, STRIP_BYTES = 12, PIXEL_BYTES = 3, MOST_PIXELS = 300 };

/* What a driver was handed at a configuration, which marks its storage. */
typedef struct {
	const void	*own;
	smlm_ready_t	*ready;
	uint8_t		*storage;
	size_t		 bytes;
	uint32_t	 calls, resets, end;
} configured_t;

static configured_t configured[8];
static uint32_t configurations, dirty;

/* The bytes of image to change once the needs are bound, or none. */
static uint8_t *image_count;

/* The device whose functions are handed state, or one that none has. */
static configured_t *
device_of(const void *state)
{
	uint32_t i = 0;

	while (i < configurations && configured[i].storage != state &&
	    (configured[i].storage != NULL || configured[i].own != state))
		i++;
	return (&configured[i]);
}

static uint64_t
operate(void *state, uint32_t first SMLM_UNUSED, uint32_t second SMLM_UNUSED,
    uint32_t third SMLM_UNUSED)
{
	device_of(state)->calls++;
	return (0);
}

static void
reset(void *state, uint32_t end)
{
	device_of(state)->resets++;
	device_of(state)->end = end;
}

static void
keep(void *state, smlm_ready_t *ready, void *storage, size_t bytes)
{
	uint8_t *at = storage;

	for (size_t i = 0; i < bytes; i++) {
		dirty += at[i] != 0;
		at[i] = (uint8_t)(configurations + 1);
	}
	configured[configurations++] = (configured_t){ .own = state,
	    .ready = ready, .storage = storage, .bytes = bytes };
}

static void
configure_pin(void *state, smlm_ready_t *ready, void *storage,
    const int64_t values[] SMLM_UNUSED, const uint8_t strings[] SMLM_UNUSED,
    uint32_t end SMLM_UNUSED)
{
	keep(state, ready, storage, 0);
}

static void
configure_part(void *state, smlm_ready_t *ready, void *storage,
    const int64_t values[] SMLM_UNUSED, const uint8_t strings[] SMLM_UNUSED,
    uint32_t end SMLM_UNUSED)
{
	keep(state, ready, storage, PART_BYTES);
}

static void
configure_strip(void *state, smlm_ready_t *ready, void *storage,
    const int64_t values[], const uint8_t strings[] SMLM_UNUSED,
    uint32_t end SMLM_UNUSED)
{
	keep(state, ready, storage,
	    STRIP_BYTES + PIXEL_BYTES * (size_t)values[PIXELS]);
}

/* Fits every unit, and changes the count of a strip in the image behind it. */
static uint32_t
change_image(const smlm_unit_bindings_t *bindings SMLM_UNUSED,
    uint32_t *index SMLM_UNUSED)
{
	if (image_count != NULL)
		memset(image_count, 0, SMLM_IMAGE_REQUEST_VALUE_SIZE);
	return (0);
}

static smlm_device_call_t *const calls[] = { operate };
static const uint8_t ends[] = { 1, 2 };
static const smlm_range_t part_admits[] = { { 8, 100 } };
static const smlm_range_t strip_admits[STRIP_PARAMETERS] = {
	[ORDER] = { -1, 8 }, [PIXELS] = { 1, MOST_PIXELS }, [LABEL] = { 0, 4 } };
static uint32_t hardware;
static smlm_ready_t ready[2];

enum { D7, BUS, LED, OTHER_LED, ENTRIES };

static const smlm_device_t entries[ENTRIES] = {
	[D7] = { .kind = &kinds[PIN], .name = "D7", .calls = calls,
	    .reset = reset, .configure = configure_pin, .state = &hardware,
	    .ends = ends, .end_count = 1, .unit = D7, .places = 1 },
	[BUS] = { .kind = &kinds[PART], .name = "I2C", .calls = calls,
	    .reset = reset, .configure = configure_part, .state = &hardware,
	    .ready = ready, .admits = part_admits, .ends = ends,
	    .end_count = 1, .unit = BUS, .places = 2,
	    .storage = { .fixed = PART_BYTES } },
	[LED] = { .kind = &kinds[STRIP], .name = "LED", .calls = calls,
	    .reset = reset, .configure = configure_strip, .state = &hardware,
	    .admits = strip_admits, .ends = ends, .end_count = 2, .unit = LED,
	    .places = 1, .storage = { .fixed = STRIP_BYTES,
	    .each = PIXEL_BYTES, .counted = PIXELS } },
	[OTHER_LED] = { .kind = &kinds[STRIP], .name = "D8", .calls = calls,
	    .reset = reset, .configure = configure_strip, .state = &hardware,
	    .admits = strip_admits, .ends = ends, .end_count = 2,
	    .unit = OTHER_LED, .places = 1, .storage = { .fixed = STRIP_BYTES,
	    .each = PIXEL_BYTES, .counted = PIXELS } } };

static const uint16_t pins[] = { 0, 1, 2, 3 };
static const smlm_unit_t units[ENTRIES] = {
	[D7] = { .pins = &pins[0], .pin_count = 1 },
	[BUS] = { .pins = &pins[1], .pin_count = 1 },
	[LED] = { .pins = &pins[2], .pin_count = 1, .check = change_image },
	[OTHER_LED] = { .pins = &pins[3], .pin_count = 1 } };
static const smlm_board_t board = { .devices = entries, .units = units,
    .device_count = ENTRIES, .unit_count = ENTRIES, .pin_count = 4 };

/* -------------------------------------------------------------- an engine */

static uint64_t
now(void *ctx SMLM_UNUSED)
{
	return (0);
}

static void
alarm_at(void *ctx SMLM_UNUSED, uint64_t at SMLM_UNUSED)
{
}

typedef struct {
	smlm_engine_t	*e;
	uint8_t		*normal;
	size_t		 bytes;
} host_t;

enum { ROOM = 1 << 15, LEFT = 0xA5 };

/* The configuration of an engine whose loads share room bytes, over on. */
static smlm_config_t
config_of(const smlm_board_t *on, uint32_t room)
{
	return ((smlm_config_t){ .apps = 2, .normal_bytes = room,
	    .kinds = kinds, .kind_count = KINDS, .board = on });
}

/* An engine of cfg in one arena, which something else has filled before. */
static void
host_open_as(smlm_unit_t *unit, host_t *h, smlm_config_t cfg)
{
	static const smlm_port_t port = { .now = now, .alarm = alarm_at,
	    .tick_hz = 1000000 };
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };

	memset(configured, 0, sizeof(configured));
	configurations = dirty = 0;
	SMLM_CHECK_EQ(unit, smlm_size_arenas(&arena, 1, &cfg), SMLM_OK);
	arena.base = h->normal = smlm_unit_alloc(arena.bytes);
	memset(h->normal, LEFT, arena.bytes);
	SMLM_CHECK_EQ(unit, smlm_init(&h->e, &arena, 1, &cfg, &port), SMLM_OK);
	h->bytes = arena.bytes;
}

/* An engine over on whose loads have room bytes. */
static void
host_open(smlm_unit_t *unit, host_t *h, const smlm_board_t *on, uint32_t room)
{
	host_open_as(unit, h, config_of(on, room));
}

typedef struct {
	uint8_t	image[SMLM_SAMPLE_MAX];
	size_t	size;
} app_t;

/*
 * An app of one class, whose process holds needs and returns at once.  Its heap is
 * of heap bytes, or of at most as many where it shares one.  Its text queue has a
 * ring of text_ring bytes; 0 says that it has none.
 */
static void
speaking_app_of(smlm_unit_t *unit, app_t *a, const smlm_sample_need_t *needs,
    uint32_t count, uint32_t heap, bool shares, uint32_t text_ring)
{
	/* One function at 0, of the last slot 15. */
	static const uint8_t table[] = { 0, 0, 0, 15 };
	const smlm_class_t class = { .stack_bytes = 64,
	    .heap_space_bytes = heap, .shares_heap = shares,
	    SMLM_STARTS(1), .needs = count };
	smlm_asm_t code = { .size = 0 };

	smlm_op_ret(&code, 0, 0);
	a->size = smlm_sample_speaking_app(code.bytes, smlm_asm_finish(&code),
	    table, sizeof(table), &class, 1, needs, text_ring, a->image);
	SMLM_CHECK(unit, a->size != 0);
}

static void
app_of(smlm_unit_t *unit, app_t *a, const smlm_sample_need_t *needs,
    uint32_t count, uint32_t heap, bool shares)
{
	speaking_app_of(unit, a, needs, count, heap, shares, 0);
}

static smlm_err
load_by(host_t *h, const app_t *a, const smlm_policy_t *policy)
{
	return (smlm_load(h->e, &(smlm_image_t){ .bytes = a->image,
	    .size = a->size }, policy, NULL));
}

static smlm_err
load(host_t *h, const app_t *a)
{
	const smlm_policy_t any = { .entry_count = SMLM_EVERY_ENTRY };

	return (load_by(h, a, &any));
}

#define	ASK(id, name, asks, count, ...)					\
	{ .kind = id, .field = (name), .asked = (asks), .end = 1,	\
	    .values = (const int64_t[]){ __VA_ARGS__ }, .value_count = (count) }
#define	ASK_STRIP(name, asks, pixels)					\
	ASK(STRIP_ID, name, asks, STRIP_PARAMETERS, 0, pixels,		\
	    SMLM_SAMPLE_STRING(0))

/* A pin, two parts of one bus, a short strip and the longest of an entry. */
static const smlm_sample_need_t needs[] = {
	{ .kind = PIN_ID, .field = "led", .asked = "D7", .end = 1 },
	ASK(PART_ID, "thermo", "I2C", 1, 72), ASK(PART_ID, "clock", "I2C", 1, 73),
	ASK_STRIP("eyes", "LED", 30), ASK_STRIP("mouth", "D8", MOST_PIXELS) };

/*
 * Puts a word of no instruction in the place of the one that a's function has, for
 * admission to refuse, by which time the blocks of the app are taken.
 */
static void
break_code(smlm_unit_t *unit, app_t *a)
{
	static const uint8_t table[] = { 0, 0, 0, 15 };
	static const uint8_t code[] = { 0xFF, 0xFF, 0xFF, 0xFF };
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1), .needs = COUNT(needs) };

	a->size = smlm_sample_devices_app(code, sizeof(code), table,
	    sizeof(table), &class, 1, needs, a->image);
	SMLM_CHECK(unit, a->size != 0);
}

/* Finds the least room in which an app of the first count of needs loads. */
static void
least_room(smlm_unit_t *unit, uint32_t count, size_t *out)
{
	uint32_t refused = 0, taken = ROOM / SMLM_ARENA_ALIGN, room;
	smlm_err err;
	host_t h;
	app_t a;

	app_of(unit, &a, needs, count, 64, false);
	while (taken - refused > 1) {
		room = refused + (taken - refused) / 2;
		host_open(unit, &h, &board, room * SMLM_ARENA_ALIGN);
		err = load(&h, &a);
		free(h.normal);
		SMLM_CHECK(unit, err == SMLM_OK || err == SMLM_ERR_MEMORY);
		if (err == SMLM_OK)
			taken = room;
		else
			refused = room;
	}
	*out = taken * SMLM_ARENA_ALIGN;
}

/* The bytes, in whole units of an arena. */
static size_t
units_of(size_t bytes)
{
	return ((bytes + SMLM_ARENA_ALIGN - 1) / SMLM_ARENA_ALIGN *
	    SMLM_ARENA_ALIGN);
}

/* ----------------------------------------------------------------- sizes */

/*
 * A need adds its row, the two addresses by which its process finds that and its
 * kind, and the storage of its one place, whatever its entry could have had; and
 * the size that a host asks for is the size that a load takes.
 */
static void
test_each_need_adds_its_place(smlm_unit_t *unit)
{
	static const size_t places[COUNT(needs)] = { 0, PART_BYTES, PART_BYTES,
		STRIP_BYTES + PIXEL_BYTES * 30,
		STRIP_BYTES + PIXEL_BYTES * MOST_PIXELS };
	static const uint32_t entry_of[COUNT(needs)] = { D7, BUS, BUS, LED,
		OTHER_LED };
	size_t before = 0, with_it = 0;

	least_room(unit, 1, &before);
	for (uint32_t i = 1; i < COUNT(needs); i++) {
		const smlm_device_t *entry = &entries[entry_of[i]];
		const size_t row = sizeof(smlm_held_t) +
		    entry->kind->parameter_count * sizeof(int64_t);

		SMLM_CHECK(unit, smlm_place_bytes(entry, needs[i].values) ==
		    units_of(places[i]));
		SMLM_CHECK(unit, smlm_binding_bytes(entry, needs[i].values) ==
		    row + units_of(places[i]));
		least_room(unit, i + 1, &with_it);
		SMLM_CHECK(unit, with_it - before == row +
		    units_of(places[i]) + 2 * sizeof(void *));
		before = with_it;
	}
	/* The least count that the entry admits. */
	SMLM_CHECK(unit, smlm_place_bytes(&entries[LED],
	    (const int64_t[]){ 0, 1, 0 }) == units_of(STRIP_BYTES + PIXEL_BYTES));
}

/* What an entry states of its storage, and whether its table stands. */
static const struct {
	smlm_storage_t	storage;
	smlm_range_t	count;
	bool		stands;
} stated[] = {
	{ { 0, 0, 0 }, { 1, 9 }, true },
	{ { 1, 0, 0 }, { 1, 9 }, true },
	{ { 0, 1, PIXELS }, { 0, 9 }, true },
	/* A count that nothing uses. */
	{ { 0, 0, PIXELS }, { 1, 9 }, false },
	{ { 1, 0, PIXELS }, { 1, 9 }, false },
	/* A parameter that can be below 0, is a string or is none. */
	{ { 0, 1, ORDER }, { 1, 9 }, false },
	{ { 0, 1, LABEL }, { 1, 9 }, false },
	{ { 0, 1, STRIP_PARAMETERS }, { 1, 9 }, false },
	/* A size that wraps at the greatest count alone, or passes any arena. */
	{ { 16, UINT32_MAX, PIXELS }, { 0, UINT32_MAX }, false },
#if SIZE_MAX == UINT32_MAX
	{ { INT32_MAX - 6, 0, 0 }, { 1, 9 }, false },
	{ { UINT32_MAX, 0, 0 }, { 1, 9 }, false },
	{ { 0, 0x10000, PIXELS }, { 1, 0x10000 }, false },
	{ { 0, 0x10000, PIXELS }, { 1, 0x7FFF }, true },
	{ { 0x10000, 0x10000, PIXELS }, { 1, 0xFFFF }, false },
#endif
};

static void
test_storage_stated(smlm_unit_t *unit)
{
	for (size_t i = 0; i < COUNT(stated); i++) {
		const smlm_range_t admits[] = { [ORDER] = { -1, 8 },
			[PIXELS] = stated[i].count, [LABEL] = { 0, 4 } };
		smlm_device_t entry = entries[LED];
		const smlm_board_t one = { .devices = &entry, .units = units,
		    .device_count = 1, .unit_count = ENTRIES, .pin_count = 4 };
		const smlm_config_t cfg = config_of(&one, ROOM);
		smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };

		entry.admits = admits;
		entry.storage = stated[i].storage;
		SMLM_CHECK_EQ(unit, smlm_size_arenas(&arena, 1, &cfg),
		    stated[i].stands ? SMLM_OK : SMLM_ERR_CONFIG);
	}
}

/* Four places of a quarter of what a size holds, which are none together. */
static void
test_sum_refused(smlm_unit_t *unit)
{
	const uint32_t half = (uint32_t)1 << (sizeof(size_t) * 4 - 1);
	const smlm_range_t admits[] = { [ORDER] = { -1, 8 },
		[PIXELS] = { 1, half }, [LABEL] = { 0, 4 } };
	const smlm_sample_need_t four[] = { ASK_STRIP("a", "LED", half),
		ASK_STRIP("b", "LED", half), ASK_STRIP("c", "LED", half),
		ASK_STRIP("d", "LED", half) };
	smlm_device_t entry = entries[LED];
	const smlm_board_t one = { .devices = &entry, .units = units,
	    .device_count = 1, .unit_count = ENTRIES, .pin_count = 4 };
	host_t h;
	app_t a;

	entry.admits = admits;
	entry.places = COUNT(four);
	entry.storage = (smlm_storage_t){ .each = half, .counted = PIXELS };
	host_open(unit, &h, &one, ROOM);
	app_of(unit, &a, four, COUNT(four), 64, false);
	SMLM_CHECK_EQ(unit, load(&h, &a), SMLM_ERR_MEMORY);
	app_of(unit, &a, four, 1, 64, false);
	SMLM_CHECK_EQ(unit, load(&h, &a), SMLM_ERR_MEMORY);
	free(h.normal);
}

/* --------------------------------------------------------------- refusals */

/*
 * With a unit less than it takes an app is refused behind places already
 * counted, and so is one whose code is refused once the blocks are taken.  What is
 * free begins where it did, no row counts, and the same app loads in the room that
 * holds it, a part that policy binds at the place that it claimed.
 */
static void
test_refused_leaves_nothing(smlm_unit_t *unit)
{
	const smlm_device_refusal_t none = { .rule = SMLM_RULE_NONE };
	const smlm_binding_t claim = { .field = "thermo", .device = BUS,
	    .parameters = (const int64_t[]){ 72 }, .parameter_count = 1,
	    .end = 1 };
	const smlm_policy_t policy = { .bindings = &claim, .binding_count = 1,
	    .entry_count = SMLM_EVERY_ENTRY };
	size_t whole = 0;
	const void *front;
	app_t a, broken;
	host_t h;

	least_room(unit, COUNT(needs), &whole);
	app_of(unit, &a, needs, COUNT(needs), 64, false);
	break_code(unit, &broken);
	for (uint32_t lacks = 0; lacks <= 1; lacks++) {
		host_open(unit, &h, &board, (uint32_t)whole - lacks * SMLM_ARENA_ALIGN);
		front = smlm_engine_lend(h.e, SMLM_ARENA_ALIGN);
		smlm_engine_refused(h.e, &none);
		if (lacks != 0) {
			SMLM_CHECK_EQ(unit, load_by(&h, &a, &policy),
			    SMLM_ERR_MEMORY);
		} else {
			SMLM_CHECK_EQ(unit, load_by(&h, &broken, &policy),
			    SMLM_ERR_IMAGE);
		}
		SMLM_CHECK(unit, smlm_engine_lend(h.e, SMLM_ARENA_ALIGN) ==
		    front);
		smlm_engine_refused(h.e, &none);
		SMLM_CHECK(unit, smlm_engine_bound(h.e)->first == NULL);
		SMLM_CHECK_EQ(unit, smlm_engine_apps(h.e), 0);
		app_of(unit, &a, needs, COUNT(needs) - lacks, 64, false);
		SMLM_CHECK_EQ(unit, load_by(&h, &a, &policy), SMLM_OK);
		SMLM_CHECK(unit, smlm_engine_bound(h.e)->first->after->ready ==
		    &ready[0]);
		free(h.normal);
	}
}

/*
 * A refusal for memory names the device whose storage takes the most, with its bytes,
 * the first of two that take as much and also where the least heap does not fit; an
 * app of no such device is refused without a rule.
 */
static void
test_largest_is_named(smlm_unit_t *unit)
{
	static const char *const nouns[KINDS] = { [STRIP] = "strip" };
	const smlm_sample_need_t alike[] = { needs[1], ASK_STRIP("eyes", "LED", 30),
		ASK_STRIP("mouth", "D8", 30) };
	const struct {
		const smlm_sample_need_t *needs;
		uint32_t	count, rule, need, kind, entry;
		size_t		bytes;
	} refused[] = {
		{ needs, COUNT(needs), SMLM_RULE_STORAGE_FINDS_NO_ROOM, 4, STRIP,
		    OTHER_LED, STRIP_BYTES + PIXEL_BYTES * MOST_PIXELS },
		{ alike, COUNT(alike), SMLM_RULE_STORAGE_FINDS_NO_ROOM, 1, STRIP,
		    LED, STRIP_BYTES + PIXEL_BYTES * 30 },
		{ needs, 2, SMLM_RULE_STORAGE_FINDS_NO_ROOM, 1, PART, BUS,
		    PART_BYTES },
		{ needs, 1, SMLM_RULE_NONE, 0, 0, 0, 0 },
	};
	smlm_health_report_t report;
	char line[160];
	host_t h;
	app_t a;

	for (uint32_t i = 0; i < 2 * COUNT(refused); i++) {
		const smlm_device_refusal_t *r = &report.refusal;

		/* Room for the rows, and for none of the app's blocks. */
		host_open(unit, &h, &board, 640);
		app_of(unit, &a, refused[i / 2].needs, refused[i / 2].count,
		    8192, i % 2 != 0);
		SMLM_CHECK_EQ(unit, load(&h, &a), SMLM_ERR_MEMORY);
		smlm_health(h.e, &report);
		SMLM_CHECK_EQ(unit, r->rule, refused[i / 2].rule);
		SMLM_CHECK_EQ(unit, r->need, refused[i / 2].need);
		SMLM_CHECK_EQ(unit, r->kind, refused[i / 2].kind);
		SMLM_CHECK_EQ(unit, r->entry, refused[i / 2].entry);
		SMLM_CHECK(unit, r->bytes == units_of(refused[i / 2].bytes));
		if (i == 0) {
			smlm_refusal_put(r, &(smlm_refusal_words_t){
			    .kinds = kinds, .board = &board, .nouns = nouns,
			    .app = "lamp" }, line, sizeof(line));
			SMLM_CHECK(unit, strcmp(line, "lamp: mouth: there is too "
			    "little memory left, and of the app's devices D8 "
			    "takes the most, 912 bytes") == 0);
		}
		free(h.normal);
	}
}

/*
 * No device is to blame where the memory that is short has no storage in it: one is
 * where FAST has no share, so that the block lies beside the storage.
 */
static void
test_lack_of_fast(smlm_unit_t *unit)
{
	static const uint8_t table[] = { 0, 0, 0, 15 };
	smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = ROOM,
	    SMLM_STARTS(1), .needs = 2 };
	smlm_config_t cfg = config_of(&board, ROOM);
	smlm_asm_t code = { .size = 0 };
	smlm_health_report_t report;
	host_t h;
	app_t a;

	class.memory = SMLM_IMAGE_PROCESS_MEMORY_FAST;
	smlm_op_ret(&code, 0, 0);
	a.size = smlm_sample_devices_app(code.bytes, smlm_asm_finish(&code),
	    table, sizeof(table), &class, 1, needs, a.image);
	SMLM_CHECK(unit, a.size != 0);
	for (uint32_t share = 0; share <= SMLM_ARENA_ALIGN;
	    share += SMLM_ARENA_ALIGN) {
		cfg.fast_bytes = share;
		host_open_as(unit, &h, cfg);
		SMLM_CHECK_EQ(unit, load(&h, &a), SMLM_ERR_MEMORY);
		smlm_health(h.e, &report);
		SMLM_CHECK_EQ(unit, report.refusal.rule, share == 0 ?
		    SMLM_RULE_STORAGE_FINDS_NO_ROOM : SMLM_RULE_NONE);
		free(h.normal);
	}
}

/*
 * An app that shares a heap is given the largest with which it fits beside its
 * places: stated as its own, that heap fits too and a word more does not.
 */
static void
test_heap_beside_places(smlm_unit_t *unit)
{
	enum { SHARE = 4096, WORD = SMLM_IMAGE_WORD_BYTES };
	smlm_app_health_t health = { .state = 0 };
	uint32_t given;
	host_t h;
	app_t a;

	for (uint32_t count = 1; count <= 2; count++) {
		app_of(unit, &a, &needs[3], count, SHARE, true);
		host_open(unit, &h, &board, SHARE);
		SMLM_CHECK_EQ(unit, load(&h, &a), SMLM_OK);
		SMLM_CHECK(unit, smlm_health_app(h.e,
		    (smlm_app_id_t){ .number = 1 }, &health));
		given = health.given_heap_bytes;
		SMLM_CHECK(unit, given > 0 && given < SHARE);
		free(h.normal);
		for (uint32_t more = 0; more <= WORD; more += WORD) {
			app_of(unit, &a, &needs[3], count, given + more, false);
			host_open(unit, &h, &board, SHARE);
			SMLM_CHECK_EQ(unit, load(&h, &a), more == 0 ?
			    SMLM_OK : SMLM_ERR_MEMORY);
			free(h.normal);
		}
	}
}

/* ------------------------------------------------------------ the drivers */

/*
 * Each driver finds its storage zero, whatever lay there, and to itself; its
 * functions are handed it, and a device without any its entry's own state; and a
 * reset is told the end policy of the binding.
 */
static void
test_storage_of_each(smlm_unit_t *unit)
{
	smlm_sample_need_t asked[COUNT(needs)];
	host_t h;
	app_t a;

	memcpy(asked, needs, sizeof(asked));
	asked[3].end = 2;
	host_open(unit, &h, &board, ROOM);
	app_of(unit, &a, asked, COUNT(asked), 64, false);
	SMLM_CHECK_EQ(unit, load(&h, &a), SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK_EQ(unit, configurations, COUNT(asked));
	SMLM_CHECK_EQ(unit, dirty, 0);
	SMLM_CHECK(unit, configured[0].storage == NULL &&
	    configured[0].ready == NULL && configured[1].ready == &ready[0] &&
	    configured[2].ready == &ready[1]);
	(void)smlm_run(h.e, 10000, SMLM_NEVER);
	for (uint32_t i = 0; i < configurations; i++) {
		const configured_t *c = &configured[i];

		SMLM_CHECK(unit, c->own == &hardware);
		SMLM_CHECK(unit, i == 0 || (c->storage >= h.normal &&
		    c->storage + c->bytes <= h.normal + h.bytes &&
		    (uintptr_t)c->storage % SMLM_ARENA_ALIGN == 0));
		for (size_t b = 0; b < c->bytes; b++)
			SMLM_CHECK_EQ(unit, c->storage[b], i + 1);
		SMLM_CHECK_EQ(unit, c->resets, 1);
		SMLM_CHECK_EQ(unit, c->end, i == 3 ? 2 : 1);
	}
	smlm_reset_devices(h.e);
	SMLM_CHECK_EQ(unit, configured[3].resets, 2);
	free(h.normal);
}

/*
 * The places of an entry without storage share the entry's own state, and each has
 * a flag of its own.
 */
static void
test_places_share_state(smlm_unit_t *unit)
{
	const smlm_sample_need_t two[] = { ASK(PIN_ID, "one", "D7", 0, 0),
		ASK(PIN_ID, "other", "D7", 0, 0) };
	smlm_device_t entry = entries[D7];
	const smlm_board_t one = { .devices = &entry, .units = units,
	    .device_count = 1, .unit_count = ENTRIES, .pin_count = 4 };
	host_t h;
	app_t a;

	entry.places = COUNT(two);
	entry.ready = ready;
	host_open(unit, &h, &one, ROOM);
	app_of(unit, &a, two, COUNT(two), 64, false);
	SMLM_CHECK_EQ(unit, load(&h, &a), SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK_EQ(unit, configurations, COUNT(two));
	(void)smlm_run(h.e, 10000, SMLM_NEVER);
	for (uint32_t i = 0; i < COUNT(two); i++)
		SMLM_CHECK(unit, configured[i].own == &hardware &&
		    configured[i].storage == NULL &&
		    configured[i].ready == &ready[i]);
	/* A reset names neither place, so the first counts those of both. */
	SMLM_CHECK_EQ(unit, configured[0].resets, COUNT(two));
	free(h.normal);
}

/* A setting has storage as a need has, also in an app without a process. */
static void
test_storage_of_settings(smlm_unit_t *unit)
{
	static const uint8_t table[] = { 0, 0, 0, 15 };
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1) };
	const smlm_sample_need_t two[] = { ASK_STRIP("eyes", "LED", 1),
		ASK_STRIP("mouth", "D8", MOST_PIXELS) };
	smlm_asm_t code = { .size = 0 };
	const uint8_t *behind;
	size_t code_bytes;
	host_t h;
	app_t a;

	smlm_op_ret(&code, 0, 0);
	code_bytes = smlm_asm_finish(&code);
	for (uint32_t classes = 0; classes <= 1; classes++) {
		a.size = smlm_sample_settings_app(code.bytes, code_bytes, table,
		    sizeof(table), &class, classes, two, COUNT(two), 0, a.image);
		SMLM_CHECK(unit, a.size != 0);
		host_open(unit, &h, &board, ROOM);
		SMLM_CHECK_EQ(unit, load(&h, &a), SMLM_OK);
		behind = smlm_engine_lend(h.e, SMLM_ARENA_ALIGN);
		SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
		SMLM_CHECK_EQ(unit, configurations, COUNT(two));
		SMLM_CHECK_EQ(unit, dirty, 0);
		SMLM_CHECK(unit, configured[1].storage ==
		    configured[0].storage + units_of(configured[0].bytes) &&
		    configured[1].storage + units_of(configured[1].bytes) <=
		    behind);
		(void)smlm_run(h.e, 10000, SMLM_NEVER);
		for (size_t b = 0; b < configured[1].bytes; b++)
			SMLM_CHECK_EQ(unit, configured[1].storage[b], 2);
		free(h.normal);
	}
}

/*
 * The size and the configuration are of the count that was judged: an image whose
 * count changes behind that takes what it takes unchanged.
 */
static void
test_count_of_the_engine(smlm_unit_t *unit)
{
	enum { ODD = 0x0123 };
	static const uint8_t in_image[] = { 0x23, 0x01, 0, 0 };
	const smlm_sample_need_t two[] = { ASK_STRIP("eyes", "LED", ODD),
		ASK_STRIP("mouth", "D8", 30) };
	uint8_t *count = NULL;
	size_t taken[2];
	host_t h;
	app_t a;

	app_of(unit, &a, two, COUNT(two), 64, false);
	for (size_t at = 0; at + sizeof(in_image) <= a.size; at++)
		if (memcmp(&a.image[at], in_image, sizeof(in_image)) == 0) {
			SMLM_CHECK(unit, count == NULL);
			count = &a.image[at];
		}
	SMLM_CHECK(unit, count != NULL);
	for (uint32_t changed = 0; changed <= 1; changed++) {
		image_count = changed != 0 ? count : NULL;
		host_open(unit, &h, &board, ROOM);
		SMLM_CHECK_EQ(unit, load(&h, &a), SMLM_OK);
		SMLM_CHECK_EQ(unit, count[0], changed != 0 ? 0 : in_image[0]);
		image_count = NULL;
		taken[changed] = (size_t)((uint8_t *)smlm_engine_lend(h.e,
		    SMLM_ARENA_ALIGN) - h.normal);
		SMLM_CHECK(unit, taken[changed] == taken[0]);
		SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
		SMLM_CHECK_EQ(unit, dirty, 0);
		SMLM_CHECK(unit, configured[0].bytes ==
		    STRIP_BYTES + PIXEL_BYTES * ODD);
		free(h.normal);
	}
}

/*
 * An app's text queue lies behind the storage of its places, whether the app is the
 * engine's first or its second: the drivers fill all that they are given, and the
 * queue still says that nothing was said.  Rings of whole words, not all of whole
 * units of an arena.
 */
static void
test_queue_behind_places(smlm_unit_t *unit)
{
	static const uint32_t rings[] = { 120, 124, 128, 132, 256, 508, 512 };
	const uint8_t *end, *queue;
	const smlm_peers_t *peers;
	smlm_text_item_t item;
	app_t silent, speaker;
	host_t h;

	app_of(unit, &silent, NULL, 0, 64, false);
	for (uint32_t i = 0; i < 2 * COUNT(rings); i++) {
		const uint32_t ring = rings[i / 2], number = i % 2 + 1;

		speaking_app_of(unit, &speaker, needs, COUNT(needs), 64, false,
		    ring);
		host_open(unit, &h, &board, ROOM);
		if (number == 2)
			SMLM_CHECK_EQ(unit, load(&h, &silent), SMLM_OK);
		SMLM_CHECK_EQ(unit, load(&h, &speaker), SMLM_OK);
		peers = smlm_engine_peers(h.e, number - 1);
		SMLM_CHECK(unit, peers->speaks);
		SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
		SMLM_CHECK_EQ(unit, configurations, COUNT(needs));
		SMLM_CHECK_EQ(unit, dirty, 0);
		queue = (const uint8_t *)peers - smlm_text_queue_bytes(ring);
		for (uint32_t c = 0; c < configurations; c++) {
			if (configured[c].storage == NULL)
				continue;
			end = configured[c].storage + configured[c].bytes;
			SMLM_CHECK(unit, end <= queue);
		}
		SMLM_CHECK(unit, smlm_text_next(h.e,
		    (smlm_app_id_t){ .number = number }, &item));
		SMLM_CHECK(unit, item.kind == SMLM_TEXT_NOTHING && item.said == 0);
		free(h.normal);
	}
}

/* -------------------------------------------- the kinds before there is an engine */

/*
 * The kinds that an image is said to name are those of what a load binds for it, and an
 * image that a load refuses for its bytes or for a kind of no table is said to name none.
 */
static void
test_kinds_before_a_load(smlm_unit_t *unit)
{
	uint32_t bound;
	smlm_image_t image;
	host_t h;
	app_t a;

	for (uint32_t count = 1; count <= COUNT(needs); count++) {
		host_open(unit, &h, &board, 1 << 14);
		app_of(unit, &a, needs, count, 64, false);
		image = (smlm_image_t){ .bytes = a.image, .size = a.size };
		SMLM_CHECK_EQ(unit, load(&h, &a), SMLM_OK);
		bound = 0;
		for (const smlm_held_t *row = smlm_engine_bound(h.e)->first;
		    row != NULL; row = row->after)
			bound |= 1u << (row->entry->kind - kinds);
		SMLM_CHECK(unit, bound != 0);
		SMLM_CHECK_EQ(unit, smlm_image_kinds(&image, kinds, KINDS), bound);
		/* The table lacks the strip. */
		SMLM_CHECK_EQ(unit, smlm_image_kinds(&image, kinds, STRIP),
		    bound < 1u << STRIP ? bound : 0);
		a.image[a.size - 1] ^= 1;
		SMLM_CHECK_EQ(unit, smlm_image_kinds(&image, kinds, KINDS), 0);
		free(h.normal);
	}
	SMLM_CHECK_EQ(unit, smlm_image_kinds(&(smlm_image_t){ .bytes = NULL },
	    kinds, KINDS), 0);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_each_need_adds_its_place),
	SMLM_UNIT_CASE(test_storage_stated),
	SMLM_UNIT_CASE(test_sum_refused),
	SMLM_UNIT_CASE(test_refused_leaves_nothing),
	SMLM_UNIT_CASE(test_largest_is_named),
	SMLM_UNIT_CASE(test_lack_of_fast),
	SMLM_UNIT_CASE(test_heap_beside_places),
	SMLM_UNIT_CASE(test_storage_of_each),
	SMLM_UNIT_CASE(test_places_share_state),
	SMLM_UNIT_CASE(test_storage_of_settings),
	SMLM_UNIT_CASE(test_count_of_the_engine),
	SMLM_UNIT_CASE(test_queue_behind_places),
	SMLM_UNIT_CASE(test_kinds_before_a_load),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
