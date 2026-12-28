/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * An SPI bus in the table of a board, under the engine: a program that names no
 * part has no byte for it, one that names a part has the storage of that one
 * place, and the driver is handed the part as its line states it.
 */

#include <stdlib.h>
#include <string.h>

#include "assembly.h"
#include "bound.h"
#include "container_samples.h"
#include "defs.h"
#include "engine.h"
#include "smlm_fake.h"
#include "smlm_image.h"
#include "smlm_kind_Pin_output.h"
#include "smlm_kinds.h"
#include "smlm_kinds_fake.h"
#include "smlmicro.h"
#include "spi.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

/* --------------------------------------------------------------- a board */

/* The bus's places, the bytes of a room, and the bounds of a clock. */
enum { PARTS = 3, ROOM = 256, SLOWEST = 100000, FASTEST = 20000000 };

/* The bus is the last entry, so that a table can leave it out. */
enum { LED, GP17, GP5, SPI, ENTRIES };

static smlm_bus_t unit_of_parts;
static smlm_ready_t ready[PARTS];
static smlm_fake_t pads[SPI];

/* The parts that the driver configured, in their order. */
static const smlm_spi_part_t *attached[PARTS];
static uint32_t attachments;

static void
attach(const smlm_spi_part_t *part)
{
	if (attachments < PARTS)
		attached[attachments] = part;
	attachments++;
}

static uint32_t
lock(smlm_bus_t *unit SMLM_UNUSED)
{
	return (0);
}

static void
unlock(smlm_bus_t *unit SMLM_UNUSED, uint32_t before SMLM_UNUSED)
{
}

static void
start(smlm_bus_t *unit SMLM_UNUSED, const smlm_bus_client_t *client SMLM_UNUSED)
{
	/* No program here asks for an exchange. */
	abort();
}

static const smlm_bus_driver_t controller = { .start = start,
	.abort = smlm_spi_no_abort, .alarm = smlm_spi_no_alarm, .lock = lock,
	.unlock = unlock };

static const uint8_t pad_ends[] = { SMLM_KINDS_END_Pin_output_high };

#define	PAD(id, printed)						\
	[id] = { .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Pin_output],	\
	    .calls = smlm_kinds_fake_Pin_output, .reset = smlm_fake_reset, \
	    .configure = smlm_fake_configure, .state = &pads[id],	\
	    .name = (printed), .ends = pad_ends, .end_count = 1,	\
	    .unit = (id), .places = 1 }

static smlm_device_t entries[ENTRIES] = { PAD(LED, "LED"),
	PAD(GP17, "GP17"), PAD(GP5, "GP5"),
	[SPI] = SMLM_SPI_ENTRY(SPI, "SPI", &unit_of_parts, attach, PARTS, ready,
	    ROOM, SLOWEST, FASTEST) };

static const uint16_t pins[] = { 25, 17, 5, 16, 18, 19 };
static const smlm_unit_t units[ENTRIES] = {
	[LED] = { .pins = &pins[0], .pin_count = 1 },
	[GP17] = { .pins = &pins[1], .pin_count = 1 },
	[GP5] = { .pins = &pins[2], .pin_count = 1 },
	[SPI] = { .pins = &pins[3], .pin_count = 3 } };

/* The board, and the same without the bus. */
static const smlm_board_t with_bus = { .devices = entries, .units = units,
    .device_count = ENTRIES, .unit_count = ENTRIES, .pin_count = 30 };
static const smlm_board_t without_bus = { .devices = entries, .units = units,
    .device_count = SPI, .unit_count = SPI, .pin_count = 30 };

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
	size_t		 bytes;		/* of the arena that it asked for */
	size_t		 taken;		/* of it, once an app is loaded */
} host_t;

static void
host_open(smlm_unit_t *unit, host_t *h, const smlm_board_t *board)
{
	static const smlm_port_t port = { .now = now, .alarm = alarm_at,
	    .tick_hz = 1000000 };
	smlm_config_t cfg = { .apps = 1, .normal_bytes = 1 << 15,
	    .kinds = smlm_kinds_table, .kind_count = SMLM_KINDS_COUNT,
	    .board = board };
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };

#ifdef TEST_SPI_SEED_PLACES_TOGETHER
	/* Seeded fault: a part takes the storage of every place. */
	entries[SPI].storage.fixed = PARTS * (sizeof(smlm_spi_part_t) + ROOM);
#endif
	attachments = 0;
	unit_of_parts = (smlm_bus_t)SMLM_SPI_UNIT(&controller);
	SMLM_CHECK_EQ(unit, smlm_size_arenas(&arena, 1, &cfg), SMLM_OK);
	arena.base = h->normal = smlm_unit_alloc(arena.bytes);
	SMLM_CHECK_EQ(unit, smlm_init(&h->e, &arena, 1, &cfg, &port), SMLM_OK);
	h->bytes = arena.bytes;
}

/* The app's lines: an LED, then a part with nothing left out and one slower. */
#define	ASK_PART(name, pad, rate, mode)					\
	{ .field = (name), .asked = "SPI",				\
	    .end = SMLM_KINDS_END_Spi_device_finish,			\
	    .values = (const int64_t[]){				\
		[SMLM_KINDS_PARAMETER_Spi_device_mode] = (mode),	\
		[SMLM_KINDS_PARAMETER_Spi_device_rate] = (rate),	\
		[SMLM_KINDS_PARAMETER_Spi_device_select] =		\
		    SMLM_SAMPLE_STRING(sizeof(pad) - 1) },		\
	    .value_count = SMLM_KINDS_PARAMETERS_Spi_device,		\
	    .strings = (const uint8_t *)(pad),				\
	    .strings_bytes = sizeof(pad) - 1 }
static const smlm_sample_need_t lines[] = {
	{ .field = "led", .asked = "LED",
	    .end = SMLM_KINDS_END_Pin_output_high },
	ASK_PART("knob", "GP17", 1000000, 0),
	ASK_PART("display", "GP5", 40000000, 3) };

/* Loads an app of the first count of lines, whose process returns at once. */
static void
load(smlm_unit_t *unit, host_t *h, uint32_t count)
{
	/* One function at 0, of the last slot 15. */
	static const uint8_t table[] = { 0, 0, 0, 15 };
	static uint8_t image[SMLM_SAMPLE_MAX];
	const smlm_policy_t any = { .entry_count = SMLM_EVERY_ENTRY };
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1), .needs = count };
	smlm_sample_need_t needs[COUNT(lines)];
	smlm_asm_t code = { .size = 0 };
	const uint8_t *free_from;
	size_t code_bytes, size;

	memcpy(needs, lines, sizeof(needs));
	for (uint32_t i = 0; i < COUNT(lines); i++)
		memcpy(needs[i].kind, smlm_kinds_table[i == 0 ?
		    SMLM_KINDS_KIND_Pin_output :
		    SMLM_KINDS_KIND_Spi_device].identification,
		    sizeof(needs[i].kind));
	smlm_op_ret(&code, 0, 0);
	code_bytes = smlm_asm_finish(&code);
	if (count == 0)
		size = smlm_sample_app(code.bytes, code_bytes, table,
		    sizeof(table), &class, 1, image);
	else
		size = smlm_sample_devices_app(code.bytes, code_bytes, table,
		    sizeof(table), &class, 1, needs, image);
	SMLM_CHECK(unit, size != 0);
	SMLM_CHECK_EQ(unit, smlm_load(h->e, &(smlm_image_t){ .bytes = image,
	    .size = size }, &any, NULL), SMLM_OK);
	free_from = smlm_engine_lend(h->e, SMLM_ARENA_ALIGN);
	h->taken = (size_t)(free_from - h->normal);
}

/* The bytes that an app of the first count of the lines leaves taken. */
static size_t
taken_by(smlm_unit_t *unit, const smlm_board_t *board, uint32_t count)
{
	host_t h = { .taken = 0 };

	host_open(unit, &h, board);
	load(unit, &h, count);
	free(h.normal);
	return (h.taken);
}

/* --------------------------------------------------------------- the tests */

/*
 * The engine's tables and an app that names no part take the same of an arena
 * whether the board has the bus or not.
 */
static void
test_no_part_no_byte(smlm_unit_t *unit)
{
	host_t with, without;

	host_open(unit, &with, &with_bus);
	host_open(unit, &without, &without_bus);
	SMLM_CHECK(unit, with.bytes == without.bytes);
	free(with.normal);
	free(without.normal);
	for (uint32_t count = 0; count <= 1; count++)
		SMLM_CHECK(unit, taken_by(unit, &with_bus, count) ==
		    taken_by(unit, &without_bus, count));
}

/*
 * A part adds its row, the two addresses by which its process finds that and
 * its kind, and the storage of one place: the driver's state with one room.
 */
static void
test_part_takes_its_place(smlm_unit_t *unit)
{
	const size_t place = (sizeof(smlm_spi_part_t) + ROOM +
	    SMLM_ARENA_ALIGN - 1) / SMLM_ARENA_ALIGN * SMLM_ARENA_ALIGN;
	const size_t part = sizeof(smlm_held_t) +
	    SMLM_KINDS_PARAMETERS_Spi_device * sizeof(int64_t) + place +
	    2 * sizeof(void *);

	for (uint32_t count = 2; count <= COUNT(lines); count++)
		SMLM_CHECK(unit, taken_by(unit, &with_bus, count) -
		    taken_by(unit, &with_bus, count - 1) == part);
}

/*
 * Each part is configured with its own line: the entry of its select's pad, its
 * mode, and its rate or the fastest clock of the bus.
 */
static void
test_part_as_its_line_states(smlm_unit_t *unit)
{
	static const struct {
		uint32_t	select, rate, mode;
	} stated[] = { { GP17, 1000000, 0 }, { GP5, FASTEST, 3 } };
	host_t h;

	host_open(unit, &h, &with_bus);
	load(unit, &h, COUNT(lines));
	SMLM_CHECK_EQ(unit, attachments, 0);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK_EQ(unit, attachments, COUNT(stated));
	for (uint32_t i = 0; i < COUNT(stated); i++) {
		const smlm_spi_part_t *part = attached[i];

		SMLM_CHECK_EQ(unit, part->client.part, stated[i].select);
		SMLM_CHECK_EQ(unit, part->rate, stated[i].rate);
		SMLM_CHECK_EQ(unit, part->mode, stated[i].mode);
		SMLM_CHECK_EQ(unit, part->client.size, ROOM);
		SMLM_CHECK(unit, part->client.ready == &ready[i]);
	}
	(void)smlm_run(h.e, 10000, SMLM_NEVER);
	SMLM_CHECK(unit, smlm_bus_quiet(&unit_of_parts));
	free(h.normal);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_no_part_no_byte),
	SMLM_UNIT_CASE(test_part_takes_its_place),
	SMLM_UNIT_CASE(test_part_as_its_line_states),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
