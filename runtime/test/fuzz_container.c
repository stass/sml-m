/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fuzz target of the container reader (fuzz_container.h).  It aborts
 * where the reader breaks a promise of container.h:
 *
 *   - a refusal is one of the rules and leaves *out unchanged;
 *   - an accepted image's sections lie inside its bytes, after the header
 *     and the directory,
 *     on the alignment and disjoint, so no reader of a section can be led
 *     outside the image or into another section;
 *   - the answer is the same on a second read.
 *
 * Then it loads the image, its CRC corrected so that the engine that makes
 * the inputs reaches past it, starts it and runs it on a little fuel, and
 * aborts where the loader breaks a promise of smlmicro.h:
 *
 *   - a refused load leaves the engine's tables as they were;
 *   - each pin of the board has one holder, whether a device has it for its entry
 *     or for a pad, and a pad is an output pin that admits the end of a pad;
 *   - a pad that is read has an entry as an input that admits the pull and that
 *     the policy lets a request name;
 *   - a device goes without a pad only where its kind lets it;
 *   - no byte of the image is written, whatever its process does.
 *
 * And it judges that image (judge.h), and aborts where the verdict breaks a promise:
 *
 *   - SMLM_VERIFY_SCRATCH_BYTES is enough, and with less there is no other verdict;
 *   - no load takes an image that the container reader or admission refuses, nor
 *     finds fault with the form of one that is admitted.
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "container.h"
#include "defs.h"
#include "engine.h"
#include "fuzz_container.h"
#include "image_kinds.h"
#include "judge.h"
#include "sample_devices.h"
#include "smlm_image.h"
#include "smlmicro.h"

/* The shares of the engine an input is loaded into, its runs and their fuel. */
#define	FAST_SHARE	16384u
#define	NORMAL_SHARE	32768u
#define	RUNS		4
#define	RUN_FUEL	2048u

/* The drivers of a board with every sample kind, which do nothing else. */
static uint64_t
operate(void *state SMLM_UNUSED, uint32_t a SMLM_UNUSED,
    uint32_t b SMLM_UNUSED, uint32_t c SMLM_UNUSED)
{
	return (0);
}

/* The storage of a place of the bus, which its address counts. */
enum { STORED = 13, EACH_STORED = 5 };

/* Storage is zero, and the device's own to its last byte. */
static void
configure(void *state SMLM_UNUSED, smlm_ready_t *ready SMLM_UNUSED,
    void *storage, const int64_t values[],
    const uint8_t strings[] SMLM_UNUSED, uint32_t end SMLM_UNUSED)
{
	uint8_t *at = storage;

	if (storage == NULL)
		return;
	for (int64_t i = 0; i < STORED + EACH_STORED * values[0]; i++) {
		if (at[i] != 0)
			abort();
		at[i] = 0xFF;
	}
}

static void
reset(void *state SMLM_UNUSED, uint32_t end SMLM_UNUSED)
{
}

/* The pins that the devices configured so far have, a bit for each. */
static uint32_t held;
/* The sum of the strings' bytes, so that each is read. */
static volatile uint32_t seen;
/* The unit of each pin of the board, its driver's state. */
static uint32_t pin_units[] = { 0, 1, 2, 7, 8, 9, 11, 12, 13 };

static void	hold(uint32_t number);
static void	configure_pin(void *state, smlm_ready_t *ready, void *storage,
    const int64_t values[], const uint8_t strings[], uint32_t end);
static void	configure_part(void *state, smlm_ready_t *ready, void *storage,
    const int64_t values[], const uint8_t strings[], uint32_t end);
static void	configure_line(void *state, smlm_ready_t *ready, void *storage,
    const int64_t values[], const uint8_t strings[], uint32_t end);
static void	take_pad(int64_t pad);

static smlm_device_call_t *const calls[BUS_OPERATIONS] = { operate, operate,
    operate, operate, operate, operate };
static uint8_t state;

/*
 * Reads every byte that it is handed, and refuses a note that starts with '!'.
 */
static uint32_t
check_notes(const smlm_unit_bindings_t *bindings, uint32_t *index)
{
	smlm_unit_binding_t b;
	uint32_t sum = 0;

	for (uint32_t i = 0; i < bindings->count; i++) {
		bindings->at(bindings->of, i, &b);
		for (int64_t at = 0; at < b.parameters[1]; at++)
			sum += b.strings[at];
		*index = i;
		if (b.strings[0] == '!')
			return (1 + sum);
	}
	return (0);
}

/*
 * A pin, one that is a line of the bus, the firmware's, the bus twice, and
 * notes; a part twice, a pin that is a line of these, the first pin under
 * another name, and one more; a line; and three of the pins as inputs, of which the
 * second has a lower pull alone and the last is one that not every policy lets a
 * request name.
 */
#define	DEVICE(row, printed, on, admitted)				\
	SAMPLE_DEVICE(row, printed, calls, configure, reset, &state, admitted), \
	    .unit = (on)
#define	OUTPUT(printed, at, admitted)					\
	SAMPLE_DEVICE(PIN, printed, calls, configure_pin, reset,	\
	    &pin_units[(at)], admitted)

#define	INPUT_PIN(printed, at, pulls)					\
	SAMPLE_DEVICE(INPUT, printed, calls, configure_pin, reset,	\
	    &pin_units[(at)], 1), .admits = (pulls), .places = 1

static const smlm_range_t part_admits[] = { { 0, 4 }, { 0, UINT32_MAX } };
static const smlm_range_t line_admits[] = { { 0, UINT32_MAX },
	{ 0, UINT32_MAX } };
static const smlm_range_t every_pull[] = { { 0, PULL_MOST } };
static const smlm_range_t lower_pull[] = { { 0, LINE_PULL - 1 } };
static const smlm_device_t devices[] = {
	{ OUTPUT("D7", 0, 4), .unit = 0, .places = 1 },
	{ OUTPUT("D2", 1, 2), .unit = 1, .places = 1 },
	{ OUTPUT("TX", 2, 4), .unit = 2, .places = 1 },
	{ DEVICE(BUS, "I2C0", 3, 1), .admits = bus_admits, .places = 2,
	    .storage = { .fixed = STORED, .each = EACH_STORED } },
	{ DEVICE(SLOW, "S", 4, 1), .places = 1 },
	{ DEVICE(NOTE, "NOTE", 5, 1), .admits = note_admits, .places = 2 },
	{ SAMPLE_DEVICE(PART, "SPI", calls, configure_part, reset, &state, 1),
	    .admits = part_admits, .unit = 6, .places = 2 },
	{ OUTPUT("D4", 3, 4), .unit = 7, .places = 1 },
	{ OUTPUT("LED", 4, 4), .unit = 8, .places = 1 },
	{ OUTPUT("D5", 5, 4), .unit = 9, .places = 1 },
	{ SAMPLE_DEVICE(LINE, "LINE", calls, configure_line, reset, &state, 1),
	    .admits = line_admits, .unit = 10, .places = 2 },
	{ INPUT_PIN("D7", 6, every_pull), .unit = 11 },
	{ INPUT_PIN("D5", 7, lower_pull), .unit = 12 },
	{ INPUT_PIN("LED", 8, every_pull), .unit = 13 } };
#define	DEVICES		(sizeof(devices) / sizeof(devices[0]))
/* What a policy lets a request name: all of them, or all but the last. */
static const uint32_t named[DEVICES - 1] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10,
	11, 12 };
#define	NAMED		(sizeof(named) / sizeof(named[0]))
/* How many of the first entries the policy of the load at hand has so. */
static size_t reachable;
static const uint16_t pins[] = { 0, 1, 2, 3, 4, 5 };
static const smlm_unit_t units[] = {
	{ .pins = &pins[0], .pin_count = 1 },
	{ .pins = &pins[1], .pin_count = 1 },
	{ .pins = &pins[2], .pin_count = 1, .firmware = 1 },
	{ .pins = &pins[1], .pin_count = 1 },
	{ .pins = &pins[3], .pin_count = 1 },
	{ .check = check_notes },
	{ .pins = &pins[4], .pin_count = 1 },
	{ .pins = &pins[4], .pin_count = 1 },
	{ .pins = &pins[0], .pin_count = 1 },
	{ .pins = &pins[5], .pin_count = 1 },
	{ .pins = NULL },
	{ .pins = &pins[0], .pin_count = 1 },
	{ .pins = &pins[5], .pin_count = 1 },
	{ .pins = &pins[0], .pin_count = 1 } };
static const smlm_board_t board = { .devices = devices, .units = units,
    .device_count = DEVICES,
    .unit_count = sizeof(units) / sizeof(units[0]), .pin_count = 6 };

/* Takes the pins of a unit, which nothing has and the firmware does not use. */
static void
hold(uint32_t number)
{
	const smlm_unit_t *unit = &units[number];

	if (unit->firmware != 0)
		abort();
	for (uint32_t i = 0; i < unit->pin_count; i++) {
		if ((held & 1u << unit->pins[i]) != 0)
			abort();
		held |= 1u << unit->pins[i];
	}
}

static void
configure_pin(void *of, smlm_ready_t *ready SMLM_UNUSED,
    void *storage SMLM_UNUSED, const int64_t values[] SMLM_UNUSED,
    const uint8_t strings[] SMLM_UNUSED, uint32_t end SMLM_UNUSED)
{
	hold(*(const uint32_t *)of);
}

/* Takes the pad that a device is handed, an output that admits its end. */
static void
take_pad(int64_t pad)
{
	uint32_t i = 0;

	if (pad < 0 || pad >= (int64_t)DEVICES ||
	    devices[pad].kind != &sample_kinds[PIN])
		abort();
	while (i < devices[pad].end_count && devices[pad].ends[i] != PART_PAD_END)
		i++;
	if (i == devices[pad].end_count)
		abort();
	hold(devices[pad].unit);
}

/*
 * The first pad of a line is the output of an input that a request may name; the
 * second is one that the line may go without.
 */
static void
configure_line(void *of SMLM_UNUSED, smlm_ready_t *ready SMLM_UNUSED,
    void *storage SMLM_UNUSED, const int64_t values[],
    const uint8_t strings[] SMLM_UNUSED, uint32_t end SMLM_UNUSED)
{
	const smlm_device_t *input;
	bool readable = false;

	take_pad(values[0]);
	if (values[1] != SMLM_NONE)
		take_pad(values[1]);
	for (size_t i = 0; i < reachable; i++) {
		input = &devices[i];
		readable |= input->kind == &sample_kinds[INPUT] &&
		    strcmp(input->name, devices[values[0]].name) == 0 &&
		    input->admits[0].least <= LINE_PULL &&
		    input->admits[0].greatest >= LINE_PULL;
	}
	if (!readable)
		abort();
}

/* Two parts share the line of their bus, which no pad may have. */
static void
configure_part(void *of SMLM_UNUSED, smlm_ready_t *ready SMLM_UNUSED,
    void *storage SMLM_UNUSED, const int64_t values[], const uint8_t strings[],
    uint32_t end SMLM_UNUSED)
{
	if (values[0] > 4)
		abort();
	for (int64_t at = 0; at < values[0]; at++)
		seen += strings[at];
	take_pad(values[1]);
	if (devices[values[1]].unit == 7)
		abort();
}

static uint64_t
now(void *ctx)
{
	return (*(const uint64_t *)ctx);
}

static void
alarm_none(void *ctx SMLM_UNUSED, uint64_t at SMLM_UNUSED)
{
}

/* Writes the CRC of the image of size bytes, at least a header, in place. */
static void
correct_crc(uint8_t *image, size_t size)
{
	uint8_t *at = image + SMLM_IMAGE_HEADER_CRC32_OFFSET;
	uint32_t crc = UINT32_MAX;

	memset(at, 0, SMLM_IMAGE_HEADER_CRC32_SIZE);
	for (size_t i = 0; i < size; i++) {
		crc ^= image[i];
		for (int bit = 0; bit < 8; bit++)
			crc = crc >> 1 ^ (crc & 1 ? 0xedb88320u : 0);
	}
	for (int i = 0; i < SMLM_IMAGE_HEADER_CRC32_SIZE; i++)
		at[i] = (uint8_t)(~crc >> 8 * i);
}

/* The verdict on the image in an allocation of exactly scratch_bytes. */
static smlm_verdict_t
judged(const smlm_image_t *image, size_t scratch_bytes)
{
	void *scratch = malloc(scratch_bytes);
	smlm_verdict_t v;

	if (scratch == NULL)
		abort();
	v = smlm_judge(SMLM_ISA_ROLE_APP, sample_kinds, SAMPLE_KINDS,
	    image->bytes, image->size, scratch, scratch_bytes);
	free(scratch);
	return (v);
}

/* The verdict on the image, which a load answered with loaded. */
static void
check_verdict(const smlm_image_t *image, smlm_err loaded)
{
	const size_t enough = SMLM_VERIFY_SCRATCH_BYTES(image->size);
	const smlm_verdict_t v = judged(image, enough);
	/* The bytes of the image choose how much less than enough there is. */
	const smlm_verdict_t less = judged(image, 1 +
	    ((const uint8_t *)image->bytes)[image->size - 1] * enough / 256);

	if (v.kind == SMLM_VERDICT_UNJUDGED ||
	    (less.kind != SMLM_VERDICT_UNJUDGED && (less.kind != v.kind ||
	    less.container != v.container || less.unverified != v.unverified)))
		abort();
	if (v.kind == SMLM_VERDICT_ADMITTED && loaded == SMLM_ERR_IMAGE)
		abort();
	if (v.kind == SMLM_VERDICT_REFUSED && !v.unverified && loaded == SMLM_OK)
		abort();
}

/*
 * Loads and runs a copy of the image in arenas of exactly their sizes, on a clock
 * that goes to the wake time of each run, so that what waits for one goes on.
 */
static void
check_load(const uint8_t *data, size_t size)
{
	const smlm_config_t cfg = { .apps = 1, .fast_bytes = FAST_SHARE,
	    .normal_bytes = NORMAL_SHARE, .kinds = sample_kinds,
	    .kind_count = SAMPLE_KINDS, .board = &board };
	/* The CRC that the input states is replaced, so it is free to choose. */
	const bool every = (data[SMLM_IMAGE_HEADER_CRC32_OFFSET] & 1) != 0;
	const smlm_policy_t policy = { .entries = every ? NULL : named,
	    .entry_count = every ? SMLM_EVERY_ENTRY : NAMED };
	uint64_t clock = 0, wake;
	const smlm_port_t port = { .ctx = &clock, .now = now,
	    .alarm = alarm_none, .tick_hz = 1000000 };
	smlm_arena_t arenas[2];
	smlm_engine_t *e;
	smlm_layout_t layout;
	smlm_image_t image;
	uint8_t *bytes, *copy, *fast, *normal, *tables;
	smlm_err loaded;

	bytes = malloc(size);
	copy = malloc(size);
	fast = aligned_alloc(SMLM_ARENA_ALIGN, smlm_required(&cfg,
	    SMLM_MEMORY_FAST));
	normal = aligned_alloc(SMLM_ARENA_ALIGN, smlm_required(&cfg,
	    SMLM_MEMORY_NORMAL));
	if (!smlm_engine_layout(&cfg, SIZE_MAX, &layout))
		abort();
	tables = malloc(layout.tables_end);
	held = 0;
	reachable = every ? DEVICES : NAMED;
	if (bytes == NULL || copy == NULL || fast == NULL || normal == NULL ||
	    tables == NULL)
		abort();
	memcpy(bytes, data, size);
	correct_crc(bytes, size);
	memcpy(copy, bytes, size);
	arenas[0] = (smlm_arena_t){ .base = fast,
	    .bytes = smlm_required(&cfg, SMLM_MEMORY_FAST),
	    .memory_class = SMLM_MEMORY_FAST };
	arenas[1] = (smlm_arena_t){ .base = normal,
	    .bytes = smlm_required(&cfg, SMLM_MEMORY_NORMAL),
	    .memory_class = SMLM_MEMORY_NORMAL };
	if (smlm_init(&e, arenas, 2, &cfg, &port) != SMLM_OK)
		abort();
	memcpy(tables, normal, layout.tables_end);
	image = (smlm_image_t){ .bytes = bytes, .size = size };
	loaded = smlm_load(e, &image, &policy, NULL);
	check_verdict(&image, loaded);
	if (loaded != SMLM_OK) {
		/* All but the report of the refusal, which was empty. */
		smlm_engine_refused(e, &(smlm_device_refusal_t){
		    .rule = SMLM_RULE_NONE });
		if (memcmp(tables, normal, layout.tables_end) != 0)
			abort();
	} else {
		/* What was said of the image has every kind that it was given. */
		for (const smlm_held_t *row = smlm_engine_bound(e)->first;
		    row != NULL; row = row->after)
			if ((smlm_image_kinds(&image, cfg.kinds, cfg.kind_count) >>
			    (row->entry->kind - cfg.kinds) & 1) == 0)
				abort();
		if (smlm_start(e) != SMLM_OK)
			abort();
		for (int i = 0; i < RUNS; i++) {
			wake = smlm_run(e, RUN_FUEL, SMLM_NEVER).wake;
			if (wake != SMLM_NEVER && wake > clock)
				clock = wake;
		}
	}
	if (memcmp(copy, bytes, size) != 0)
		abort();
	free(tables);
	free(normal);
	free(fast);
	free(copy);
	free(bytes);
}

static void
check_sections(const uint8_t *image, size_t size, const smlm_container_t *c)
{
	/* Accepted, so the header and its section count are present. */
	const size_t dir_end = SMLM_IMAGE_HEADER_SIZE +
	    SMLM_IMAGE_DIRECTORY_RECORD_SIZE *
	    ((size_t)image[SMLM_IMAGE_HEADER_SECTION_COUNT_OFFSET] |
	    (size_t)image[SMLM_IMAGE_HEADER_SECTION_COUNT_OFFSET + 1] << 8);

	for (size_t k = 0; k < SMLM_IMAGE_SECTION_KIND_COUNT; k++) {
		const smlm_container_section_t *s = &c->sections[k];
		size_t at;

		if (s->bytes < image || s->bytes > image + size)
			abort();
		at = (size_t)(s->bytes - image);
		if (s->size > size - at)
			abort();
		if (s->size == 0)
			continue;
		if (at < dir_end ||
		    at % SMLM_IMAGE_ALIGNMENT != 0)
			abort();
		for (size_t j = 0; j < k; j++) {
			const smlm_container_section_t *t = &c->sections[j];

			if (t->size != 0 && s->bytes < t->bytes + t->size &&
			    t->bytes < s->bytes + s->size)
				abort();
		}
	}
}

smlm_container_rule_t
smlm_fuzz_container(const uint8_t *data, size_t size)
{
	smlm_container_t out, untouched;
	smlm_container_rule_t rule;
	uint8_t *image;

	if (size > SMLM_FUZZ_CONTAINER_MAX_INPUT)
		size = SMLM_FUZZ_CONTAINER_MAX_INPUT;
	/* An allocation of exactly the input, so a read past it reports. */
	image = malloc(size != 0 ? size : 1);
	if (image == NULL)
		abort();
	memcpy(image, data, size);
	memset(&out, 0xEE, sizeof(out));
	untouched = out;

	rule = smlm_container_read(image, size, &out);
	if (rule > SMLM_CONTAINER_RULE_LAST)
		abort();
	if (rule != SMLM_CONTAINER_ACCEPTED &&
	    memcmp(&out, &untouched, sizeof(out)) != 0)
		abort();
	if (rule == SMLM_CONTAINER_ACCEPTED)
		check_sections(image, size, &out);
	if (smlm_container_read(image, size, &out) != rule)
		abort();
	free(image);
	if (size >= SMLM_IMAGE_HEADER_SIZE)
		check_load(data, size);
	return (rule);
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	(void)smlm_fuzz_container(data, size);
	return (0);
}
