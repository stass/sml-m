/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The parts of one whole at a load: devices at them have the same values, in one
 * app, across two and under a policy, and the one that states others is refused
 * with the holder of the first named; and a whole of which the firmware uses a
 * part is the firmware's.
 */

#include <stdlib.h>
#include <string.h>

#include "assembly.h"
#include "bound.h"
#include "container_samples.h"
#include "defs.h"
#include "refusal_text.h"
#include "smlm_image.h"
#include "smlmicro.h"
#include "unit.h"

#define	COUNT(a)	(sizeof(a) / sizeof((a)[0]))

/*
 * The two halves of a serial line, a clock beside its speed, a part that has a
 * name and a speed, and one that is told apart by an address and has a speed.
 */
enum { READER, WRITER, CLOCKED, NAMED, PART, KINDS };

#define	READER_ID	{ 'r', 'e', 'a', 'd', 0, 0, 0, 1 }
#define	WRITER_ID	{ 'w', 'r', 'i', 't', 'e', 0, 0, 2 }
#define	CLOCKED_ID	{ 'c', 'l', 'o', 'c', 'k', 0, 0, 3 }
#define	NAMED_ID	{ 'n', 'a', 'm', 'e', 0, 0, 0, 4 }
#define	PART_ID		{ 'p', 'a', 'r', 't', 0, 0, 0, 5 }

static const smlm_operation_t one_operation[] = { { .arguments = 1 } };

#define	SPEED		{ .least = 0, .greatest = 4000000 }

static const smlm_parameter_t speeds[] = { SPEED, SPEED };
static const smlm_parameter_t name_and_speed[] = {
	{ .greatest = 8, .sort = SMLM_SORT_STRING }, SPEED };
static const smlm_parameter_t address_and_speed[] = {
	{ .least = 8, .greatest = 119, .identity = 1 }, SPEED };

#define	KIND(id, those, count)						\
		.operations = one_operation, .operation_count = 1,		\
	    .end_count = 1, .identification = id, .parameters = (those), \
	    .parameter_count = (count)

static const smlm_kind_t kinds[KINDS] = {
	[READER] = { KIND(READER_ID, speeds, 1) },
	[WRITER] = { KIND(WRITER_ID, speeds, 1) },
	[CLOCKED] = { KIND(CLOCKED_ID, speeds, 2) },
	[NAMED] = { KIND(NAMED_ID, name_and_speed, 2) },
	[PART] = { KIND(PART_ID, address_and_speed, 2) } };

static uint64_t
operate(void *state SMLM_UNUSED, uint32_t a SMLM_UNUSED, uint32_t b SMLM_UNUSED,
    uint32_t c SMLM_UNUSED)
{
	return (0);
}

static void
reset(void *state SMLM_UNUSED, uint32_t end SMLM_UNUSED)
{
}

/* The first value that a device was configured with, and how often it was. */
typedef struct {
	uint32_t	configured;
	int64_t		first;
} place_t;

static void
configure(void *state, smlm_ready_t *ready SMLM_UNUSED,
    void *storage SMLM_UNUSED, const int64_t values[],
    const uint8_t strings[] SMLM_UNUSED, uint32_t end SMLM_UNUSED)
{
	place_t *p = state;

	p->configured++;
	p->first = values[0];
}

static smlm_device_call_t *const calls[] = { operate };
static const uint8_t ends[] = { 1 };
static const smlm_range_t speed_admits[] = { { 300, 4000000 }, { 0, 4000000 } };
static const smlm_range_t name_admits[] = { { 0, 8 }, { 0, 4000000 } };
static const smlm_range_t part_admits[] = { { 8, 100 }, { 0, 4000000 } };

/*
 * Each entry is on the unit of its row, and G1 to G4 are pads of one UART's
 * halves, two of each.  G5 is a half of the UART that the firmware's console has
 * the other of, at G6; G7 is a reader that is part of nothing; G8 has the UART's
 * whole and another kind's parameters; LEFT, RIGHT and BACK are parts of a third
 * whole, of which BACK has a number for the others' string, and WEST and EAST of a
 * fourth.
 */
enum { G1, G2, G3, G4, G5, G6, G7, G8, LEFT, RIGHT, BACK, WEST, EAST,
    ENTRIES };
enum { UART = 1, CONSOLE, SIDES, BUS };

static place_t states[ENTRIES];

#define	ENTRY(row, printed, those, at, count)				\
		.kind = &kinds[(row)], .name = (printed), .calls = calls,	\
	    .reset = reset, .configure = configure, .state = &states[(at)], \
	    .unit = (at), .places = (count), .ends = ends, .end_count = 1,  \
	    .admits = (those)

static const smlm_device_t entries[ENTRIES] = {
	[G1] = { ENTRY(READER, "G1", speed_admits, G1, 1) },
	[G2] = { ENTRY(READER, "G2", speed_admits, G2, 1) },
	[G3] = { ENTRY(WRITER, "G3", speed_admits, G3, 1) },
	[G4] = { ENTRY(WRITER, "G4", speed_admits, G4, 1) },
	[G5] = { ENTRY(READER, "G5", speed_admits, G5, 1) },
	[G6] = { ENTRY(WRITER, "G6", speed_admits, G6, 1) },
	[G7] = { ENTRY(READER, "G7", speed_admits, G7, 1) },
	[G8] = { ENTRY(CLOCKED, "G8", speed_admits, G8, 1) },
	[LEFT] = { ENTRY(NAMED, "LEFT", name_admits, LEFT, 2) },
	[RIGHT] = { ENTRY(NAMED, "RIGHT", name_admits, RIGHT, 1) },
	[BACK] = { ENTRY(PART, "BACK", part_admits, BACK, 1) },
	[WEST] = { ENTRY(PART, "WEST", part_admits, WEST, 2) },
	[EAST] = { ENTRY(PART, "EAST", part_admits, EAST, 2) } };

/* A pad each, and behind it the half of the UART. */
static const uint16_t pins[][2] = { [G1] = { 1, 21 }, [G2] = { 2, 21 },
	[G3] = { 3, 22 }, [G4] = { 4, 22 }, [G5] = { 5, 23 }, [G6] = { 6, 24 },
	[G7] = { 7, 0 }, [G8] = { 8, 0 } };

#define	HALF(at, of)							\
		.pins = pins[(at)], .pin_count = 2, .whole = (of)

static const smlm_unit_t units[ENTRIES] = {
	[G1] = { HALF(G1, UART) }, [G2] = { HALF(G2, UART) },
	[G3] = { HALF(G3, UART) }, [G4] = { HALF(G4, UART) },
	[G5] = { HALF(G5, CONSOLE) },
	[G6] = { HALF(G6, CONSOLE), .firmware = 1 },
	[G7] = { .pins = pins[G7], .pin_count = 1 },
	[G8] = { .pins = pins[G8], .pin_count = 1, .whole = UART },
	[LEFT] = { .whole = SIDES }, [RIGHT] = { .whole = SIDES },
	[BACK] = { .whole = SIDES },
	[WEST] = { .whole = BUS }, [EAST] = { .whole = BUS } };
static const smlm_board_t board = { .devices = entries, .units = units,
    .device_count = ENTRIES, .unit_count = ENTRIES, .pin_count = 25 };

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

static const smlm_port_t port = { .now = now, .alarm = alarm_at,
    .tick_hz = 1000000 };

typedef struct {
	smlm_engine_t	*e;
	uint8_t		*normal;
	uint32_t	 loaded;
} host_t;

enum { APPS = 3 };

/* The images of the apps loaded, which an engine reads as long as it lives. */
static uint8_t images[APPS][SMLM_SAMPLE_MAX];

static void
host_open(smlm_unit_t *unit, host_t *h)
{
	const smlm_config_t cfg = { .apps = APPS, .normal_bytes = 1 << 15,
	    .kinds = kinds, .kind_count = KINDS, .board = &board };
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };

	memset(states, 0, sizeof(states));
	h->loaded = 0;
	SMLM_CHECK_EQ(unit, smlm_size_arenas(&arena, 1, &cfg), SMLM_OK);
	arena.base = h->normal = smlm_unit_alloc(arena.bytes);
	SMLM_CHECK_EQ(unit, smlm_init(&h->e, &arena, 1, &cfg, &port), SMLM_OK);
}

/* Loads an app of one class, whose process holds needs and returns at once. */
static smlm_err
load(host_t *h, const smlm_sample_need_t *needs,
    uint32_t count, const smlm_policy_t *policy)
{
	/* One function at 0, of the last slot 15. */
	static const uint8_t table[] = { 0, 0, 0, 15 };
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1), .needs = count };
	uint8_t *image = images[h->loaded];
	smlm_asm_t code = { .size = 0 };
	smlm_err err;
	size_t size;

	smlm_op_ret(&code, 0, 0);
	size = smlm_sample_devices_app(code.bytes, smlm_asm_finish(&code),
	    table, sizeof(table), &class, 1, needs, image);
	err = smlm_load(h->e, &(smlm_image_t){ .bytes = image, .size = size },
	    policy, NULL);
	h->loaded += err == SMLM_OK;
	return (err);
}

static const smlm_policy_t any = { .entry_count = SMLM_EVERY_ENTRY };

static smlm_device_refusal_t
refusal_of(const host_t *h)
{
	smlm_health_report_t report;

	smlm_health(h->e, &report);
	return (report.refusal);
}

/* ---------------------------------------------------------------- requests */

#define	ASK(id, name, at, count, ...)					\
		{ .kind = id, .field = (name), .asked = (at), .end = 1,		\
	    .values = (const int64_t[]){ __VA_ARGS__ }, .value_count = (count) }
#define	ASK_READER(name, at, speed)	ASK(READER_ID, name, at, 1, speed)
#define	ASK_WRITER(name, at, speed)	ASK(WRITER_ID, name, at, 1, speed)
#define	ASK_PART(name, at, address, speed)				\
	ASK(PART_ID, name, at, 2, address, speed)
#define	ASK_NAMED(name, at, called, speed)				\
		{ .kind = NAMED_ID, .field = (name), .asked = (at), .end = 1,	\
	    .values = (const int64_t[]){					\
	    SMLM_SAMPLE_STRING(sizeof(called) - 1), speed },		\
	    .value_count = 2, .strings = (const uint8_t *)(called),	\
	    .strings_bytes = sizeof(called) - 1 }

static const struct {
	smlm_sample_need_t	needs[3];
	uint32_t		count, rule, entry, holder, holder_need;
} refused_alone[] = {
	/* The halves of a UART, either first, at two speeds. */
	{ { ASK_READER("in", "G1", 9600), ASK_WRITER("out", "G3", 9601) }, 2,
	    SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES, G3,
	    SMLM_HOLDER_THIS_APP, 0 },
	{ { ASK_READER("other", "G7", 300), ASK_WRITER("out", "G4", 9600),
	    ASK_READER("in", "G2", 300) }, 3,
	    SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES, G2,
	    SMLM_HOLDER_THIS_APP, 1 },
	/* One half twice is one pin twice, whatever the speeds. */
	{ { ASK_READER("in", "G1", 9600), ASK_READER("again", "G2", 9600) }, 2,
	    SMLM_RULE_REQUESTED_PIN_IN_USE, G2, SMLM_HOLDER_THIS_APP, 0 },
	{ { ASK_READER("in", "G1", 9600), ASK_READER("again", "G2", 300) }, 2,
	    SMLM_RULE_REQUESTED_PIN_IN_USE, G2, SMLM_HOLDER_THIS_APP, 0 },
	/* The firmware's own half, and the other one. */
	{ { ASK_WRITER("out", "G6", 9600) }, 1,
	    SMLM_RULE_FIRMWARE_UNIT_REQUESTED, G6, SMLM_HOLDER_FIRMWARE, 0 },
	{ { ASK_READER("in", "G5", 9600) }, 1,
	    SMLM_RULE_FIRMWARE_UNIT_REQUESTED, G5, SMLM_HOLDER_FIRMWARE, 0 },
	/* A kind of one parameter more. */
	{ { ASK_READER("in", "G1", 9600), ASK(CLOCKED_ID, "at", "G8", 2, 9600,
	    0) }, 2, SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES, G8,
	    SMLM_HOLDER_THIS_APP, 0 },
	/* The bytes of a string, its length, the value behind it, and one part. */
	{ { ASK_NAMED("a", "LEFT", "abc", 1), ASK_NAMED("b", "RIGHT", "abd",
	    1) }, 2, SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES, RIGHT,
	    SMLM_HOLDER_THIS_APP, 0 },
	{ { ASK_NAMED("a", "LEFT", "abc", 1), ASK_NAMED("b", "RIGHT", "ab",
	    1) }, 2, SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES, RIGHT,
	    SMLM_HOLDER_THIS_APP, 0 },
	{ { ASK_NAMED("a", "LEFT", "abc", 1), ASK_NAMED("b", "RIGHT", "abc",
	    2) }, 2, SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES, RIGHT,
	    SMLM_HOLDER_THIS_APP, 0 },
	{ { ASK_NAMED("a", "LEFT", "abc", 1), ASK_NAMED("b", "LEFT", "abc",
	    2) }, 2, SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES, LEFT,
	    SMLM_HOLDER_THIS_APP, 0 },
	/* A number that is a string's length, either first. */
	{ { ASK_NAMED("a", "LEFT", "abcdefgh", 1), ASK_PART("b", "BACK", 8,
	    1) }, 2, SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES, BACK,
	    SMLM_HOLDER_THIS_APP, 0 },
	{ { ASK_PART("b", "BACK", 8, 1), ASK_NAMED("a", "LEFT", "abcdefgh",
	    1) }, 2, SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES, LEFT,
	    SMLM_HOLDER_THIS_APP, 0 },
	/* The first of two that hold the whole is named. */
	{ { ASK_NAMED("a", "LEFT", "abc", 1), ASK_NAMED("b", "RIGHT", "abc",
	    1), ASK_NAMED("c", "LEFT", "abc", 2) }, 3,
	    SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES, LEFT,
	    SMLM_HOLDER_THIS_APP, 0 },
	/* An address in use comes before the values, whichever is met first. */
	{ { ASK_PART("a", "WEST", 72, 1), ASK_PART("b", "EAST", 72, 1),
	    ASK_PART("c", "EAST", 72, 2) }, 3,
	    SMLM_RULE_REQUESTED_IDENTITY_IN_USE, EAST, SMLM_HOLDER_THIS_APP,
	    1 },
};

static void
test_one_app_refused(smlm_unit_t *unit)
{
	smlm_device_refusal_t r;
	host_t h;

	host_open(unit, &h);
	for (size_t i = 0; i < COUNT(refused_alone); i++) {
		SMLM_CHECK_EQ(unit, load(&h, refused_alone[i].needs,
		    refused_alone[i].count, &any), SMLM_ERR_CATALOG);
		r = refusal_of(&h);
		SMLM_CHECK_EQ(unit, r.rule, refused_alone[i].rule);
		SMLM_CHECK_EQ(unit, r.need, refused_alone[i].count - 1);
		SMLM_CHECK_EQ(unit, r.entry, refused_alone[i].entry);
		SMLM_CHECK_EQ(unit, r.holder, refused_alone[i].holder);
		SMLM_CHECK_EQ(unit, r.holder_need, refused_alone[i].holder_need);
	}
	free(h.normal);
}

/* What an app holds at one speed, beside a reader that is part of nothing. */
static const smlm_sample_need_t line[] = { ASK_READER("other", "G7", 300),
	ASK_READER("in", "G1", 9600), ASK_WRITER("out", "G3", 9600) };
static const smlm_sample_need_t sides[] = { ASK_NAMED("a", "LEFT", "abc", 1),
	ASK_NAMED("b", "RIGHT", "abc", 1), ASK_NAMED("c", "LEFT", "abc", 1) };

static void
test_one_configuration_admitted(smlm_unit_t *unit)
{
	host_t h;

	host_open(unit, &h);
	SMLM_CHECK_EQ(unit, load(&h, line, COUNT(line), &any), SMLM_OK);
	SMLM_CHECK_EQ(unit, load(&h, sides, COUNT(sides), &any), SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK(unit, states[G1].configured == 1 && states[G1].first == 9600);
	SMLM_CHECK(unit, states[G3].configured == 1 && states[G3].first == 9600);
	SMLM_CHECK_EQ(unit, states[G7].first, 300);
	free(h.normal);
}

/* The two halves in two apps: the later app states the speed of the first. */
static void
test_two_apps(smlm_unit_t *unit)
{
	const smlm_sample_need_t other = ASK_WRITER("out", "G3", 300);
	const smlm_sample_need_t same = ASK_WRITER("out", "G3", 9600);
	const smlm_refusal_words_t words = { .kinds = kinds, .board = &board,
	    .app = "late", .holder = "early" };
	smlm_device_refusal_t r;
	char told[128];
	host_t h;

	host_open(unit, &h);
	SMLM_CHECK_EQ(unit, load(&h, line, 2, &any), SMLM_OK);
	SMLM_CHECK_EQ(unit, load(&h, &other, 1, &any), SMLM_ERR_CATALOG);
	r = refusal_of(&h);
	SMLM_CHECK(unit, r.rule == SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES &&
	    r.entry == G3 && r.holder == SMLM_HOLDER_APP && r.holder_app == 0 &&
	    r.holder_need == 1 && r.holder_entry == G1);
	SMLM_CHECK(unit, r.holder_field.bytes == 2 &&
	    memcmp(r.holder_field.untrusted, "in", 2) == 0);
	smlm_refusal_put(&r, &words, told, sizeof(told));
	SMLM_CHECK(unit, strcmp(told, "late: out = \"G3\": G3 shares one speed "
	    "with G1, which the app early uses at another (in)") == 0);
	SMLM_CHECK_EQ(unit, load(&h, &same, 1, &any), SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK(unit, states[G1].first == 9600 && states[G3].first == 9600);
	free(h.normal);
}

/* ------------------------------------------------------------------ policy */

static const int64_t fast[] = { 9600 }, slow[] = { 300 };

#define	BIND(name, at, speed)						\
		{ .field = (name), .device = (at), .end = 1,			\
	    .parameters = (speed), .parameter_count = 1 }

/* Bindings that disagree, or that take the firmware's whole, stand nowhere. */
static void
test_policy_refused(smlm_unit_t *unit)
{
	static const smlm_binding_t apart[] = { BIND("in", G1, fast),
		BIND("out", G3, slow) };
	static const smlm_binding_t console = BIND("in", G5, fast);
	smlm_policy_t policy = { .bindings = apart, .binding_count = 2,
	    .entry_count = SMLM_EVERY_ENTRY };
	const smlm_refusal_words_t words = { .kinds = kinds, .board = &board,
	    .app = "lamp" };
	smlm_device_refusal_t r;
	char told[128];
	host_t h;

	host_open(unit, &h);
	SMLM_CHECK_EQ(unit, load(&h, &line[1], 2, &policy),
	    SMLM_ERR_CATALOG);
	r = refusal_of(&h);
	SMLM_CHECK(unit, r.rule == SMLM_RULE_WHOLE_CONFIGURED_TWICE &&
	    r.need == 1 && r.entry == G3 && r.holder == SMLM_HOLDER_THIS_APP &&
	    r.holder_need == SMLM_NONE && r.holder_entry == G1);
	smlm_refusal_put(&r, &words, told, sizeof(told));
	SMLM_CHECK(unit, strcmp(told, "lamp: out: G3 shares one speed with G1, "
	    "which this app itself uses at another (in)") == 0);
	SMLM_CHECK(unit, r.holder_field.bytes == 2 &&
	    memcmp(r.holder_field.untrusted, "in", 2) == 0);
	policy.bindings = &console;
	policy.binding_count = 1;
	SMLM_CHECK_EQ(unit, load(&h, &line[1], 1, &policy),
	    SMLM_ERR_CATALOG);
	r = refusal_of(&h);
	SMLM_CHECK(unit, r.rule == SMLM_RULE_FIRMWARE_UNIT_BOUND &&
	    r.entry == G5 && r.holder == SMLM_HOLDER_FIRMWARE);
	/* A binding beside what an app that was loaded before asked for. */
	SMLM_CHECK_EQ(unit, load(&h, line, 2, &any), SMLM_OK);
	policy.bindings = &apart[1];
	SMLM_CHECK_EQ(unit, load(&h, &line[2], 1, &policy),
	    SMLM_ERR_CATALOG);
	r = refusal_of(&h);
	SMLM_CHECK(unit, r.rule == SMLM_RULE_WHOLE_CONFIGURED_TWICE &&
	    r.need == 0 && r.holder == SMLM_HOLDER_APP && r.holder_app == 0 &&
	    r.holder_need == 1);
	free(h.normal);
}

/* A request, judged before the need that policy binds, states its speed. */
static void
test_policy_first(smlm_unit_t *unit)
{
	const smlm_sample_need_t two[] = { ASK_WRITER("out", "G3", 9600),
		ASK_READER("in", "G77", 9600) };
	smlm_binding_t binding = BIND("in", G1, slow);
	const smlm_policy_t policy = { .bindings = &binding,
	    .binding_count = 1, .entry_count = SMLM_EVERY_ENTRY };
	smlm_device_refusal_t r;
	host_t h;

	host_open(unit, &h);
	SMLM_CHECK_EQ(unit, load(&h, two, 2, &policy), SMLM_ERR_CATALOG);
	r = refusal_of(&h);
	SMLM_CHECK(unit, r.rule == SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES &&
	    r.need == 0 && r.entry == G3 && r.holder == SMLM_HOLDER_THIS_APP &&
	    r.holder_need == SMLM_NONE && r.holder_entry == G1);
	SMLM_CHECK(unit, r.holder_field.bytes == 2 &&
	    memcmp(r.holder_field.untrusted, "in", 2) == 0);
	binding.parameters = fast;
	SMLM_CHECK_EQ(unit, load(&h, two, 2, &policy), SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK(unit, states[G1].first == 9600 && states[G3].first == 9600);
	free(h.normal);
}

/* --------------------------------------------------------------- the passes */

#if defined(SMLM_BOUND_COUNTS_PASSES) || defined(SMLM_BOUND_SEED_WHOLE_BY_ITSELF)

static uint32_t passes;

/* What the engine calls as it begins a pass over the record. */
void	smlm_bound_passes(void);

void
smlm_bound_passes(void)
{
	passes++;
}

/*
 * The passes for a need, whoever binds it: one for its pins, two for the places of
 * its entry, and one for its identity, in which its values are compared too.
 */
enum { PASSES_OF_A_NEED = 4 };

static void
test_passes(smlm_unit_t *unit)
{
	static const smlm_binding_t binding = BIND("in", G1, fast);
	const smlm_policy_t policy = { .bindings = &binding,
	    .binding_count = 1, .entry_count = SMLM_EVERY_ENTRY };
	host_t h;

	host_open(unit, &h);
	passes = 0;
	SMLM_CHECK_EQ(unit, load(&h, line, COUNT(line), &policy), SMLM_OK);
	SMLM_CHECK_EQ(unit, load(&h, sides, COUNT(sides), &any), SMLM_OK);
	SMLM_CHECK_EQ(unit, passes,
	    PASSES_OF_A_NEED * (COUNT(line) + COUNT(sides)));
	free(h.normal);
}

#endif

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_one_app_refused),
	SMLM_UNIT_CASE(test_one_configuration_admitted),
	SMLM_UNIT_CASE(test_two_apps),
	SMLM_UNIT_CASE(test_policy_refused),
	SMLM_UNIT_CASE(test_policy_first),
#if defined(SMLM_BOUND_COUNTS_PASSES) || defined(SMLM_BOUND_SEED_WHOLE_BY_ITSELF)
	SMLM_UNIT_CASE(test_passes),
#endif
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
