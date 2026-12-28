/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A parameter that names a pad of the board, at a load: what a request or a
 * binding of the policy may state for it, that the pad has the device for its one
 * holder, under whatever name, and what the device's driver is handed.
 */

#include <stdlib.h>
#include <string.h>

#include "assembly.h"
#include "bound.h"
#include "container_samples.h"
#include "defs.h"
#include "engine.h"
#include "refusal_text.h"
#include "smlm_image.h"
#include "smlmicro.h"
#include "unit.h"

#define	COUNT(a)	(sizeof(a) / sizeof((a)[0]))

/*
 * An output pin; an input; a part of a bus, told apart by its select pad, which
 * stands between two strings; a pair of pads; a line of two, the first of which its
 * driver also reads, with no pull, and the second of which it may go without; and a
 * loop of two that are both read so, and that it may go without.
 */
enum { OUT, IN, PART, PAIR, LINE, LOOP, KINDS };

#define	OUT_ID		{ 'o', 'u', 't', 0, 0, 0, 0, 1 }
#define	IN_ID		{ 'i', 'n', 0, 0, 0, 0, 0, 2 }
#define	PART_ID		{ 'p', 'a', 'r', 't', 0, 0, 0, 3 }
#define	PAIR_ID		{ 'p', 'a', 'i', 'r', 0, 0, 0, 4 }
#define	LINE_ID		{ 'l', 'i', 'n', 'e', 0, 0, 0, 5 }
#define	LOOP_ID		{ 'l', 'o', 'o', 'p', 0, 0, 0, 6 }

/* The end policies of an output pin. */
enum { HIGH = 1, LOW, RELEASE, OUT_ENDS = RELEASE };

/* The pulls of an input. */
enum { DOWN, NONE, UP };

static const smlm_kind_t kinds[KINDS];

#define	PAD(end)							\
	.greatest = UINT32_MAX, .sort = SMLM_SORT_PAD, .pad = &kinds[OUT],	\
	    .pad_end = (end)

enum { TAG, SELECT, RATE, NOTE, PART_PARAMETERS };

static const smlm_parameter_t part_parameters[PART_PARAMETERS] = {
	[TAG] = { .greatest = 4, .sort = SMLM_SORT_STRING },
	[SELECT] = { PAD(HIGH), .identity = 1 },
	[RATE] = { .least = 1, .greatest = 100 },
	[NOTE] = { .greatest = 8, .sort = SMLM_SORT_STRING } };
static const smlm_parameter_t pair_parameters[] = { { PAD(HIGH) },
	{ PAD(LOW) } };
static const smlm_parameter_t input_parameters[] = { { .greatest = UP } };
#define	READ_PAD	PAD(LOW), .input = &kinds[IN], .pull = NONE
static const smlm_parameter_t line_parameters[] = { { READ_PAD, .identity = 1 },
	{ PAD(LOW), .optional = 1 } };
static const smlm_parameter_t loop_parameters[] = { { READ_PAD, .optional = 1 },
	{ READ_PAD, .optional = 1 } };

static const smlm_operation_t one_operation[] = { { .arguments = 1 } };

#define	KIND(id, ends)							\
	.operations = one_operation, .operation_count = 1,		\
	    .end_count = (ends), .identification = id

static const smlm_kind_t kinds[KINDS] = {
	[OUT] = { KIND(OUT_ID, OUT_ENDS) },
	[IN] = { KIND(IN_ID, 1), .parameters = input_parameters,
	    .parameter_count = 1 },
	[PART] = { KIND(PART_ID, 1), .parameters = part_parameters,
	    .parameter_count = PART_PARAMETERS },
	[PAIR] = { KIND(PAIR_ID, 1), .parameters = pair_parameters,
	    .parameter_count = 2 },
	[LINE] = { KIND(LINE_ID, 1), .parameters = line_parameters,
	    .parameter_count = 2 },
	[LOOP] = { KIND(LOOP_ID, 1), .parameters = loop_parameters,
	    .parameter_count = 2 } };
static const char *const nouns[KINDS] = { [OUT] = "output pin",
	[IN] = "input pin" };

/* A place of an entry, as its driver sees it. */
typedef struct {
	uint32_t	configured, resets, calls;
	int64_t		values[PART_PARAMETERS];
	uint8_t		strings[12];
} place_t;

/* The entries; the bus and the pair have two places and one. */
enum { SPI, TWIN, G3, G4, G5, G6, LED, G7, G8, G9, IN9, ECHO, IN3, IN4, RING,
	ENTRIES };
enum { PLACES = ENTRIES + 1 };

static place_t states[PLACES];
static smlm_ready_t flags[PLACES];

/* A place's storage holds no more than which of states is the place's. */
typedef struct {
	place_t		*at;
} kept_t;

static uint64_t
operate(void *state, uint32_t a SMLM_UNUSED, uint32_t b SMLM_UNUSED,
    uint32_t c SMLM_UNUSED)
{
	((kept_t *)state)->at->calls++;
	return (0);
}

static void
reset(void *state, uint32_t end SMLM_UNUSED)
{
	((kept_t *)state)->at->resets++;
}

static void
configure(void *state SMLM_UNUSED, smlm_ready_t *ready, void *storage,
    const int64_t values[] SMLM_UNUSED, const uint8_t strings[] SMLM_UNUSED,
    uint32_t end SMLM_UNUSED)
{
	kept_t *kept = storage;

	kept->at = &states[ready - flags];
	kept->at->configured++;
}

static void
configure_part(void *state, smlm_ready_t *ready, void *storage,
    const int64_t values[], const uint8_t strings[], uint32_t end)
{
	place_t *p = &states[ready - flags];

	configure(state, ready, storage, values, strings, end);
	memcpy(p->values, values, sizeof(p->values));
	memcpy(p->strings, strings, (size_t)(values[TAG] + values[NOTE]));
}

static void
configure_pair(void *state, smlm_ready_t *ready, void *storage,
    const int64_t values[], const uint8_t strings[], uint32_t end)
{
	configure(state, ready, storage, values, strings, end);
	memcpy(states[ready - flags].values, values, 2 * sizeof(values[0]));
}

static smlm_device_call_t *const calls[] = { operate };
static const uint8_t every_end[] = { HIGH, LOW, RELEASE };
static const uint8_t released[] = { RELEASE };
static const smlm_range_t part_admits[PART_PARAMETERS] = {
	[TAG] = { 0, 4 }, [SELECT] = { 0, UINT32_MAX }, [RATE] = { 10, 100 },
	[NOTE] = { 0, 8 } };
static const smlm_range_t pair_admits[] = { { 0, UINT32_MAX },
	{ 0, UINT32_MAX } };
static const smlm_range_t every_pull[] = { { DOWN, UP } };
static const smlm_range_t pull_down[] = { { DOWN, DOWN } };
static const smlm_range_t pull_up[] = { { UP, UP } };

#define	ENTRY(of, printed, at, count, configures, ends_at, n)		\
	.kind = &kinds[(of)], .name = (printed), .calls = calls,	\
	    .reset = reset, .configure = (configures), .ready = &flags[(at)], \
	    .places = (count), .storage = { .fixed = sizeof(kept_t) },	\
	    .ends = (ends_at), .end_count = (n)
#define	OUTPUT(printed, at)	ENTRY(OUT, printed, (at) + 1, 1, configure,	\
	    every_end, 3)

#define	INPUT(printed, at)	ENTRY(IN, printed, (at) + 1, 1, configure,	\
	    every_end, 1)

/*
 * G3 and G4 are free, G5 may only be released, G6 and LED are one pad, G7 is a
 * line of the bus, G8 is the firmware's, and G9 has no pin.  G3, G4 and G9 are
 * inputs too, of which G4 is always pulled down and G9 up.
 */
static const smlm_device_t entries[ENTRIES] = {
	[SPI] = { ENTRY(PART, "SPI", 0, 2, configure_part, every_end, 1),
	    .admits = part_admits, .unit = 0 },
	[TWIN] = { ENTRY(PAIR, "TWIN", 2, 1, configure_pair, every_end, 1),
	    .admits = pair_admits, .unit = 1 },
	[G3] = { OUTPUT("G3", G3), .unit = 2 },
	[G4] = { OUTPUT("G4", G4), .unit = 3 },
	[G5] = { ENTRY(OUT, "G5", G5 + 1, 1, configure, released, 1), .unit = 4 },
	[G6] = { OUTPUT("G6", G6), .unit = 5 },
	[LED] = { OUTPUT("LED", LED), .unit = 6 },
	[G7] = { OUTPUT("G7", G7), .unit = 7 },
	[G8] = { OUTPUT("G8", G8), .unit = 8 },
	[G9] = { OUTPUT("G9", G9), .unit = 9 },
	[IN9] = { INPUT("G9", IN9), .admits = pull_up, .unit = 9 },
	[ECHO] = { ENTRY(LINE, "ECHO", ECHO + 1, 1, configure_pair, every_end, 1),
	    .admits = pair_admits, .unit = 10 },
	[IN3] = { INPUT("G3", IN3), .admits = every_pull, .unit = 11 },
	[IN4] = { INPUT("G4", IN4), .admits = pull_down, .unit = 12 },
	[RING] = { ENTRY(LOOP, "RING", RING + 1, 1, configure_pair, every_end, 1),
	    .admits = pair_admits, .unit = 13 } };

static const uint16_t pins[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8 };
static const smlm_unit_t units[] = {
	{ .pins = &pins[0], .pin_count = 2 },
	{ .pins = &pins[2], .pin_count = 1 },
	{ .pins = &pins[3], .pin_count = 1 },
	{ .pins = &pins[4], .pin_count = 1 },
	{ .pins = &pins[5], .pin_count = 1 },
	{ .pins = &pins[6], .pin_count = 1 },
	{ .pins = &pins[6], .pin_count = 1 },
	{ .pins = &pins[1], .pin_count = 1 },
	{ .pins = &pins[8], .pin_count = 1, .firmware = 1 },
	{ .pin_count = 0 },
	{ .pin_count = 0 },
	{ .pins = &pins[3], .pin_count = 1 },
	{ .pins = &pins[4], .pin_count = 1 },
	{ .pin_count = 0 } };
static const smlm_board_t board = { .devices = entries, .units = units,
    .device_count = ENTRIES, .unit_count = COUNT(units),
    .pin_count = COUNT(pins) };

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
static const smlm_config_t config = { .apps = 3, .normal_bytes = 1u << 15,
    .kinds = kinds, .kind_count = KINDS, .board = &board };

typedef struct {
	smlm_engine_t	*e;
	uint8_t		*normal;
	size_t		 tables;
} host_t;

static void
host_open(smlm_unit_t *unit, host_t *h)
{
	smlm_config_t none = config;
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };

	memset(states, 0, sizeof(states));
	SMLM_CHECK_EQ(unit, smlm_size_arenas(&arena, 1, &config), SMLM_OK);
	arena.base = h->normal = smlm_unit_alloc(arena.bytes);
	SMLM_CHECK_EQ(unit, smlm_init(&h->e, &arena, 1, &config, &port), SMLM_OK);
	none.normal_bytes = 0;
	h->tables = smlm_required(&none, SMLM_MEMORY_NORMAL);
}

/* Loads an app of one class, whose process holds needs and returns at once. */
static void
load(smlm_unit_t *unit, host_t *h, const smlm_sample_need_t *needs,
    uint32_t count, const smlm_policy_t *policy, smlm_err expected,
    smlm_device_refusal_t *refusal)
{
	/* One function at 0, of the last slot 15. */
	static const uint8_t table[] = { 0, 0, 0, 15 };
	/* The engine reads an app that it has loaded in place. */
	static uint8_t images[8][SMLM_SAMPLE_MAX];
	static uint32_t next;
	uint8_t *image = images[next++ % COUNT(images)];
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1), .needs = count };
	smlm_asm_t code = { .size = 0 };
	smlm_health_report_t report;
	size_t size;

	smlm_op_ret(&code, 0, 0);
	size = smlm_sample_devices_app(code.bytes, smlm_asm_finish(&code), table,
	    sizeof(table), &class, 1, needs, image);
	SMLM_CHECK(unit, size != 0);
	SMLM_CHECK_EQ(unit, smlm_load(h->e, &(smlm_image_t){ .bytes = image,
	    .size = size }, policy, NULL), expected);
	smlm_health(h->e, &report);
	*refusal = report.refusal;
}

static const smlm_policy_t any = { .entry_count = SMLM_EVERY_ENTRY };

/* The line of a refusal, as a string. */
typedef struct {
	char	text[512];
} line_t;

static line_t
line_of(const smlm_device_refusal_t *refusal)
{
	const smlm_refusal_words_t words = { .kinds = kinds, .board = &board,
	    .nouns = nouns, .app = "dial", .holder = "lamp" };
	line_t l;

	smlm_refusal_put(refusal, &words, l.text, sizeof(l.text));
	return (l);
}

/* ---------------------------------------------------------------- requests */

#define	ASK(id, name, asks, last)					\
	{ .kind = id, .field = (name), .asked = (asks), .end = (last) }
/* A part with the pad of a name of that many bytes, "ab" and "note" about it. */
#define	ASK_PART_OF(name, pad, bytes, rate)				\
	{ .kind = PART_ID, .field = (name), .asked = "SPI", .end = 1,	\
	    .values = (const int64_t[]){ SMLM_SAMPLE_STRING(2),		\
	    SMLM_SAMPLE_STRING(bytes), (rate), SMLM_SAMPLE_STRING(4) },	\
	    .value_count = PART_PARAMETERS,				\
	    .strings = (const uint8_t *)"ab" pad "note",		\
	    .strings_bytes = 6 + (bytes) }
#define	ASK_PART(name, pad)	ASK_PART_OF(name, pad, sizeof(pad) - 1, 50)
#define	ASK_PADS(id, name, asks, a, b)					\
	{ .kind = id, .field = (name), .asked = (asks), .end = 1,	\
	    .values = (const int64_t[]){ SMLM_SAMPLE_STRING(sizeof(a) - 1), \
	    SMLM_SAMPLE_STRING(sizeof(b) - 1) }, .value_count = 2,	\
	    .strings = (const uint8_t *)a b,				\
	    .strings_bytes = sizeof(a) + sizeof(b) - 2 }
#define	ASK_PAIR(name, a, b)	ASK_PADS(PAIR_ID, name, "TWIN", a, b)
#define	ASK_LINE(a, b)		ASK_PADS(LINE_ID, "echo", "ECHO", a, b)
#define	ASK_LINE_BY_NUMBER(second)					\
	{ .kind = LINE_ID, .field = "echo", .asked = "ECHO", .end = 1,	\
	    .values = (const int64_t[]){ SMLM_SAMPLE_STRING(2), (second) }, \
	    .value_count = 2, .strings = (const uint8_t *)"G3",		\
	    .strings_bytes = 2 }
#define	ASK_INPUT(name, pad)						\
	{ .kind = IN_ID, .field = (name), .asked = (pad), .end = 1,	\
	    .values = (const int64_t[]){ UP }, .value_count = 1 }

#define	THIRTY_ONE	"0123456789012345678901234567890"

typedef struct {
	smlm_sample_need_t	needs[2];
	uint32_t		count, rule, entry, value, holder, holder_entry;
	const char		*line;
} refused_t;

/* Each is refused by itself, for its last need. */
static const refused_t refused_alone[] = {
	{ { ASK_PART("knob", "G77") }, 1,
	    SMLM_RULE_REQUESTED_PAD_FINDS_NO_ENTRY, SMLM_NONE, SELECT, 0,
	    SMLM_NONE, "dial: knob: this board has no output pin G77. "
	    "It has: G3 G4 G5 G6 LED G7 G8 G9" },
	/* A name that begins another, and one that another kind alone has. */
	{ { ASK_PART("knob", "G") }, 1,
	    SMLM_RULE_REQUESTED_PAD_FINDS_NO_ENTRY, SMLM_NONE, SELECT, 0,
	    SMLM_NONE, NULL },
	{ { ASK_PART("knob", "SPI") }, 1,
	    SMLM_RULE_REQUESTED_PAD_FINDS_NO_ENTRY, SMLM_NONE, SELECT, 0,
	    SMLM_NONE, NULL },
	/* The longest name; one more, none, and one byte outside the grammar. */
	{ { ASK_PART("knob", THIRTY_ONE) }, 1,
	    SMLM_RULE_REQUESTED_PAD_FINDS_NO_ENTRY, SMLM_NONE, SELECT, 0,
	    SMLM_NONE, NULL },
	{ { ASK_PART("knob", THIRTY_ONE "1") }, 1,
	    SMLM_RULE_REQUESTED_VALUE_REFUSED, SPI, SELECT, 0, SMLM_NONE,
	    "dial: knob = \"SPI\": for this firmware its parameter 2 must "
	    "name a pad: write the name that the board prints beside it" },
	{ { ASK_PART("knob", "") }, 1, SMLM_RULE_REQUESTED_VALUE_REFUSED, SPI,
	    SELECT, 0, SMLM_NONE,
	    "dial: knob = \"SPI\": for this firmware its parameter 2 must "
	    "name a pad: write the name that the board prints beside it" },
	{ { ASK_PART("knob", "G\x1b") }, 1, SMLM_RULE_REQUESTED_VALUE_REFUSED,
	    SPI, SELECT, 0, SMLM_NONE, NULL },
	{ { ASK_PART("knob", "G 3") }, 1, SMLM_RULE_REQUESTED_VALUE_REFUSED,
	    SPI, SELECT, 0, SMLM_NONE, NULL },
	{ { ASK_PART("knob", "G\x7f") }, 1, SMLM_RULE_REQUESTED_VALUE_REFUSED,
	    SPI, SELECT, 0, SMLM_NONE, NULL },
	/* A pad stated by a number, as a binding of the policy states it. */
	{ { { .kind = PART_ID, .field = "knob", .asked = "SPI", .end = 1,
	    .values = (const int64_t[]){ SMLM_SAMPLE_STRING(0), G3, 50,
	    SMLM_SAMPLE_STRING(0) }, .value_count = PART_PARAMETERS } }, 1,
	    SMLM_RULE_REQUESTED_VALUE_REFUSED, SPI, SELECT, 0, SMLM_NONE, NULL },
	/* Of two rules that a request breaks, the first: a value behind it. */
	{ { ASK_PART_OF("knob", "G77", 3, 9) }, 1,
	    SMLM_RULE_REQUESTED_VALUE_REFUSED, SPI, RATE, 0, SMLM_NONE, NULL },
	{ { ASK_PART("knob", "G5") }, 1,
	    SMLM_RULE_REQUESTED_PAD_END_REFUSED, G5, SELECT, 0, SMLM_NONE,
	    "dial: knob = \"SPI\": G5 cannot be its pad: the board does not "
	    "admit the end that the pad is left at" },
	{ { ASK_PAIR("legs", "G3", "G5") }, 1,
	    SMLM_RULE_REQUESTED_PAD_END_REFUSED, G5, 1, 0, SMLM_NONE, NULL },
	{ { ASK_PAIR("legs", "G5", "G77") }, 1,
	    SMLM_RULE_REQUESTED_PAD_FINDS_NO_ENTRY, SMLM_NONE, 1, 0, SMLM_NONE,
	    NULL },
	{ { ASK_PART("knob", "G8") }, 1, SMLM_RULE_FIRMWARE_UNIT_REQUESTED, G8,
	    0, SMLM_HOLDER_FIRMWARE, SMLM_NONE,
	    "dial: knob = \"SPI\": G8 is in use by the firmware" },
	/* A line of the bus itself, and one pad twice, under its two names too. */
	{ { ASK_PART("knob", "G7") }, 1, SMLM_RULE_REQUESTED_PIN_IN_USE, G7, 0,
	    SMLM_HOLDER_THIS_APP, SPI, "dial: knob = \"SPI\": G7 shares a pin "
	    "with SPI, which this app itself uses (knob)" },
	{ { ASK_PAIR("legs", "G3", "G3") }, 1, SMLM_RULE_REQUESTED_PIN_IN_USE,
	    G3, 0, SMLM_HOLDER_THIS_APP, G3, "dial: legs = \"TWIN\": G3 is in "
	    "use by this app itself (legs)" },
	{ { ASK_PAIR("legs", "G6", "LED") }, 1, SMLM_RULE_REQUESTED_PIN_IN_USE,
	    LED, 0, SMLM_HOLDER_THIS_APP, G6, "dial: legs = \"TWIN\": LED is "
	    "the same pin as G6, which this app itself uses (legs)" },
	/* Two needs: each way about, and a pad that has no pin. */
	{ { ASK(OUT_ID, "led", "LED", RELEASE), ASK_PART("knob", "G6") }, 2,
	    SMLM_RULE_REQUESTED_PIN_IN_USE, G6, 0, SMLM_HOLDER_THIS_APP, LED,
	    NULL },
	{ { ASK_PART("knob", "G9"), ASK_INPUT("key", "G9") }, 2,
	    SMLM_RULE_REQUESTED_PIN_IN_USE, IN9, 0, SMLM_HOLDER_THIS_APP, G9,
	    "dial: key = \"G9\": G9 is in use by this app itself (knob)" },
	{ { ASK_PART("knob", "G3"), ASK_PART("dial", "G3") }, 2,
	    SMLM_RULE_REQUESTED_PIN_IN_USE, G3, 0, SMLM_HOLDER_THIS_APP, G3,
	    NULL },
	/*
	 * A pad that is read: one that is an output alone, two whose pulls lie
	 * below and above the driver's, one that the board does not have, and two
	 * that break a later rule than the pad behind them.
	 */
	{ { ASK_LINE("G6", "G3") }, 1,
	    SMLM_RULE_REQUESTED_PAD_FINDS_NO_INPUT, SMLM_NONE, 0, 0, SMLM_NONE,
	    "dial: echo: this board has no input pin G6. It has: G9 G3 G4" },
	{ { ASK_LINE("G4", "G6") }, 1, SMLM_RULE_REQUESTED_PAD_PULL_REFUSED,
	    IN4, 0, 0, SMLM_NONE, "dial: echo = \"ECHO\": G4 cannot be its pad: "
	    "the board does not admit the pull that the pad is read with" },
	{ { ASK_LINE("G9", "G6") }, 1, SMLM_RULE_REQUESTED_PAD_PULL_REFUSED,
	    IN9, 0, 0, SMLM_NONE, NULL },
	{ { ASK_LINE("G77", "G6") }, 1,
	    SMLM_RULE_REQUESTED_PAD_FINDS_NO_ENTRY, SMLM_NONE, 0, 0, SMLM_NONE,
	    NULL },
	{ { ASK_LINE("G6", "G5") }, 1, SMLM_RULE_REQUESTED_PAD_END_REFUSED, G5,
	    1, 0, SMLM_NONE, NULL },
	{ { ASK_PADS(LOOP_ID, "loop", "RING", "G4", "G6") }, 1,
	    SMLM_RULE_REQUESTED_PAD_FINDS_NO_INPUT, SMLM_NONE, 1, 0, SMLM_NONE,
	    NULL },
	/*
	 * None where one must be, and in a place where none may be: a name outside
	 * the grammar, a number, the one that says so to a driver among them, and a
	 * pad that another device has.
	 */
	{ { ASK_LINE("", "G6") }, 1, SMLM_RULE_REQUESTED_VALUE_REFUSED, ECHO, 0,
	    0, SMLM_NONE, NULL },
	{ { ASK_LINE("G3", " ") }, 1, SMLM_RULE_REQUESTED_VALUE_REFUSED, ECHO, 1,
	    0, SMLM_NONE, "dial: echo = \"ECHO\": the value of parameter 2 is not "
	    "one that ECHO admits" },
	{ { ASK_LINE_BY_NUMBER(0) }, 1, SMLM_RULE_REQUESTED_VALUE_REFUSED, ECHO,
	    1, 0, SMLM_NONE, NULL },
	{ { ASK_LINE_BY_NUMBER(SMLM_NONE) }, 1, SMLM_RULE_REQUESTED_VALUE_REFUSED,
	    ECHO, 1, 0, SMLM_NONE, NULL },
	{ { ASK_PART("knob", "G6"), ASK_LINE("G3", "G6") }, 2,
	    SMLM_RULE_REQUESTED_PIN_IN_USE, G6, 0, SMLM_HOLDER_THIS_APP, G6, NULL },
	/* Its input is another entry on the pin that the line has. */
	{ { ASK_LINE("G3", "G6"), ASK_INPUT("key", "G3") }, 2,
	    SMLM_RULE_REQUESTED_PIN_IN_USE, IN3, 0, SMLM_HOLDER_THIS_APP, G3,
	    NULL },
};

/* Each app, twice: the second refusal leaves the engine's tables as they were. */
static void
test_pads_refused(smlm_unit_t *unit)
{
	smlm_device_refusal_t r;
	const refused_t *c;
	uint8_t *before;
	host_t h;

	host_open(unit, &h);
	before = smlm_unit_alloc(h.tables);
	for (size_t i = 0; i < COUNT(refused_alone); i++) {
		c = &refused_alone[i];
		load(unit, &h, c->needs, c->count, &any, SMLM_ERR_CATALOG, &r);
		memcpy(before, h.normal, h.tables);
		load(unit, &h, c->needs, c->count, &any, SMLM_ERR_CATALOG, &r);
		SMLM_CHECK(unit, memcmp(before, h.normal, h.tables) == 0);
		SMLM_CHECK_EQ(unit, r.rule, c->rule);
		SMLM_CHECK_EQ(unit, r.need, c->count - 1);
		SMLM_CHECK_EQ(unit, r.entry, c->entry);
		SMLM_CHECK_EQ(unit, r.value, c->value);
		SMLM_CHECK_EQ(unit, r.holder, c->holder);
		SMLM_CHECK_EQ(unit, r.holder_entry, c->holder_entry);
		if (c->line != NULL)
			SMLM_CHECK(unit, strcmp(line_of(&r).text, c->line) == 0);
	}
	free(before);
	free(h.normal);
}

/* The name of a pad that the board lacks goes through the escape. */
static void
test_pad_outside_the_list(smlm_unit_t *unit)
{
	const smlm_sample_need_t knob = ASK_PART("knob", "G3");
	const smlm_sample_need_t odd = ASK_PART("knob", "G\\3");
	static const uint32_t listed[] = { SPI, G4 };
	const smlm_policy_t some = { .entries = listed,
	    .entry_count = COUNT(listed) };
	smlm_device_refusal_t r;
	host_t h;

	host_open(unit, &h);
	load(unit, &h, &knob, 1, &some, SMLM_ERR_CATALOG, &r);
	SMLM_CHECK(unit, r.rule == SMLM_RULE_REQUESTED_PAD_FINDS_NO_ENTRY &&
	    r.entry == G3);
	SMLM_CHECK(unit, strcmp(line_of(&r).text, "dial: knob: this firmware "
	    "does not let this app ask for G3") == 0);
	load(unit, &h, &odd, 1, &any, SMLM_ERR_CATALOG, &r);
	SMLM_CHECK(unit, strncmp(line_of(&r).text,
	    "dial: knob: this board has no output pin G\\x5c3.", 48) == 0);
	free(h.normal);
}

/*
 * The entry by which a driver reads its pad is one that the app may name; that of a
 * pad that is only driven is not looked for.  The driver is handed the place of the
 * pad as an output, and holds nothing of the input.
 */
static void
test_input_outside_the_list(smlm_unit_t *unit)
{
	const smlm_sample_need_t echo = ASK_LINE("G3", "G6");
	static const uint32_t listed[] = { ECHO, G3, G6, IN3 };
	smlm_policy_t some = { .entries = listed, .entry_count = 3 };
	smlm_device_refusal_t r;
	host_t h;

	host_open(unit, &h);
	load(unit, &h, &echo, 1, &some, SMLM_ERR_CATALOG, &r);
	SMLM_CHECK(unit, r.rule == SMLM_RULE_REQUESTED_PAD_FINDS_NO_INPUT &&
	    r.entry == IN3 && r.value == 0);
	SMLM_CHECK(unit, strcmp(line_of(&r).text, "dial: echo: this firmware "
	    "does not let this app ask for G3 as an input, which its device "
	    "reads") == 0);
	some.entry_count = 4;
	load(unit, &h, &echo, 1, &some, SMLM_OK, &r);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK(unit, states[ECHO + 1].configured == 1 &&
	    states[ECHO + 1].values[0] == G3 &&
	    states[ECHO + 1].values[1] == G6 && states[IN3 + 1].configured == 0);
	free(h.normal);
}

/*
 * A pad that a request leaves out is looked up nowhere: the policy names none.  No
 * one holds it: a device without its two pads, one without its second and a part on
 * the first entry of the table stand beside each other.  The driver is handed
 * SMLM_NONE in its place.
 */
static void
test_pad_left_out(smlm_unit_t *unit)
{
	const smlm_sample_need_t needs[] = { ASK_LINE("G3", ""),
	    ASK_PADS(LOOP_ID, "loop", "RING", "", "") };
	const smlm_sample_need_t part = ASK_PART("knob", "G6");
	static const uint32_t listed[] = { ECHO, RING, G3, IN3 };
	const smlm_policy_t some = { .entries = listed,
	    .entry_count = COUNT(listed) };
	smlm_device_refusal_t r;
	host_t h;

	host_open(unit, &h);
	load(unit, &h, needs, 2, &some, SMLM_OK, &r);
	load(unit, &h, &part, 1, &any, SMLM_OK, &r);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK(unit, states[ECHO + 1].configured == 1 &&
	    states[ECHO + 1].values[0] == G3 &&
	    states[ECHO + 1].values[1] == SMLM_NONE);
	SMLM_CHECK(unit, states[RING + 1].configured == 1 &&
	    states[RING + 1].values[0] == SMLM_NONE &&
	    states[RING + 1].values[1] == SMLM_NONE);
	free(h.normal);
}

/*
 * Two apps, one with a pin and one with a part whose pad is another: what they
 * hold is refused to a third, with the holder; the rest it has.  A driver is
 * handed the places of its pads among its values, and strings without a name.
 */
static void
test_pads_of_apps(smlm_unit_t *unit)
{
	const smlm_sample_need_t lamp = ASK(OUT_ID, "led", "LED", LOW);
	const smlm_sample_need_t knob = ASK_PART("knob", "G3");
	const struct {
		smlm_sample_need_t	need;
		uint32_t		app, entry, holder_entry;
		const char		*line;
	} refused[] = {
		{ ASK_PART("dial", "LED"), 0, LED, LED,
		    "dial: dial = \"SPI\": LED is in use by the app lamp "
		    "(led)" },
		{ ASK_PART("dial", "G6"), 0, G6, LED,
		    "dial: dial = \"SPI\": G6 is the same pin as LED, which "
		    "the app lamp uses (led)" },
		{ ASK_PART("dial", "G3"), 1, G3, G3, NULL },
		{ ASK_PAIR("legs", "G4", "G3"), 1, G3, G3, NULL },
		{ ASK(OUT_ID, "x", "G3", LOW), 1, G3, G3,
		    "dial: x = \"G3\": G3 is in use by the app lamp (knob)" } };
	const smlm_sample_need_t rest[] = { ASK_PART("dial", "G4"),
	    ASK_PAIR("legs", "G9", "G6") };
	smlm_device_refusal_t r;
	host_t h;

	host_open(unit, &h);
	load(unit, &h, &lamp, 1, &any, SMLM_OK, &r);
	load(unit, &h, &knob, 1, &any, SMLM_OK, &r);
	for (size_t i = 0; i < COUNT(refused); i++) {
		load(unit, &h, &refused[i].need, 1, &any, SMLM_ERR_CATALOG, &r);
		SMLM_CHECK(unit, r.rule == SMLM_RULE_REQUESTED_PIN_IN_USE &&
		    r.holder == SMLM_HOLDER_APP && r.holder_need == 0);
		SMLM_CHECK_EQ(unit, r.holder_app, refused[i].app);
		SMLM_CHECK_EQ(unit, r.entry, refused[i].entry);
		SMLM_CHECK_EQ(unit, r.holder_entry, refused[i].holder_entry);
		if (refused[i].line != NULL)
			SMLM_CHECK(unit, strcmp(line_of(&r).text,
			    refused[i].line) == 0);
	}
	load(unit, &h, rest, 2, &any, SMLM_ERR_CATALOG, &r);
	SMLM_CHECK_EQ(unit, r.entry, G6);
	/* What that one took first is free again. */
	load(unit, &h, rest, 1, &any, SMLM_OK, &r);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	for (uint32_t i = 0; i < 2; i++)
		SMLM_CHECK(unit, states[i].configured == 1 &&
		    states[i].values[TAG] == 2 &&
		    states[i].values[SELECT] == (i == 0 ? G3 : G4) &&
		    states[i].values[RATE] == 50 && states[i].values[NOTE] == 4 &&
		    memcmp(states[i].strings, "abnote", 7) == 0);
	smlm_reset_devices(h.e);
	/* The engine calls no function of a pad. */
	SMLM_CHECK(unit, states[G3 + 1].configured == 0 &&
	    states[G3 + 1].resets == 0 && states[G4 + 1].configured == 0 &&
	    states[LED + 1].configured == 1);
	free(h.normal);
}

/* -------------------------------------------------------------- the policy */

#define	BIND(name, pad)							\
	{ .field = (name), .device = SPI, .end = 1,			\
	    .parameters = (const int64_t[]){ 2, (pad), 50, 4 },		\
	    .parameter_count = PART_PARAMETERS,				\
	    .strings = (const uint8_t *)"cdtext" }
#define	BIND_PAIR(a, b)		BIND_PADS("legs", TWIN, a, b)
#define	BIND_LINE(a, b)		BIND_PADS("echo", ECHO, a, b)
#define	BIND_PADS(name, entry, a, b)					\
	{ .field = (name), .device = (entry), .end = 1,			\
	    .parameters = (const int64_t[]){ (a), (b) }, .parameter_count = 2 }

/* Bindings that no selection may have, with the first that breaks the rule. */
static void
test_pads_of_policy_refused(smlm_unit_t *unit)
{
	const struct {
		smlm_binding_t	bindings[2];
		uint32_t	count, rule, entry, holder_entry;
	} refused[] = {
		{ { BIND("knob", ENTRIES) }, 1, SMLM_RULE_BINDING_REFUSED, SPI,
		    SMLM_NONE },
		{ { BIND("knob", INT64_C(1) << 32) }, 1,
		    SMLM_RULE_BINDING_REFUSED, SPI, SMLM_NONE },
		{ { BIND("knob", -1) }, 1, SMLM_RULE_BINDING_REFUSED, SPI,
		    SMLM_NONE },
		{ { BIND("knob", IN9) }, 1, SMLM_RULE_BINDING_REFUSED, SPI,
		    SMLM_NONE },
		{ { BIND("knob", G5) }, 1, SMLM_RULE_BINDING_REFUSED, SPI,
		    SMLM_NONE },
		{ { BIND_LINE(G6, G3) }, 1, SMLM_RULE_BINDING_REFUSED, ECHO,
		    SMLM_NONE },
		{ { BIND_LINE(G4, G3) }, 1, SMLM_RULE_BINDING_REFUSED, ECHO,
		    SMLM_NONE },
		{ { BIND_LINE(G9, G3) }, 1, SMLM_RULE_BINDING_REFUSED, ECHO,
		    SMLM_NONE },
		/* No pad where one must be, and no other place that is none. */
		{ { BIND("knob", SMLM_NONE) }, 1, SMLM_RULE_BINDING_REFUSED, SPI,
		    SMLM_NONE },
		{ { BIND_LINE(SMLM_NONE, G3) }, 1, SMLM_RULE_BINDING_REFUSED, ECHO,
		    SMLM_NONE },
		{ { BIND_LINE(G3, -1) }, 1, SMLM_RULE_BINDING_REFUSED, ECHO,
		    SMLM_NONE },
		{ { BIND_LINE(G3, ENTRIES) }, 1, SMLM_RULE_BINDING_REFUSED, ECHO,
		    SMLM_NONE },
		{ { BIND("knob", G8) }, 1, SMLM_RULE_FIRMWARE_UNIT_BOUND, G8,
		    SMLM_NONE },
		{ { BIND("knob", G7) }, 1, SMLM_RULE_PIN_BOUND_TWICE, G7, SPI },
		{ { BIND_PAIR(G6, LED) }, 1, SMLM_RULE_PIN_BOUND_TWICE, LED, G6 },
		{ { BIND("knob", G3), BIND("dial", G3) }, 2,
		    SMLM_RULE_PIN_BOUND_TWICE, G3, G3 },
		{ { { .field = "led", .device = LED, .end = LOW },
		    BIND("knob", G6) }, 2, SMLM_RULE_PIN_BOUND_TWICE, G6, LED },
	};
	const smlm_sample_need_t needs[] = { ASK_PART("knob", "G4") };
	smlm_policy_t policy = any;
	smlm_device_refusal_t r;
	host_t h;

	host_open(unit, &h);
	for (size_t i = 0; i < COUNT(refused); i++) {
		policy.bindings = refused[i].bindings;
		policy.binding_count = refused[i].count;
		load(unit, &h, needs, 1, &policy, SMLM_ERR_CATALOG, &r);
		SMLM_CHECK_EQ(unit, r.rule, refused[i].rule);
		SMLM_CHECK_EQ(unit, r.need, refused[i].count - 1);
		SMLM_CHECK_EQ(unit, r.entry, refused[i].entry);
		SMLM_CHECK_EQ(unit, r.holder_entry, refused[i].holder_entry);
	}
	free(h.normal);
}

/*
 * Policy's binding states the pad by its place, whatever the image names, and
 * keeps it from the app's own requests and from every later app.
 */
static void
test_pads_of_policy(smlm_unit_t *unit)
{
	const smlm_sample_need_t needs[] = { ASK(OUT_ID, "led", "LED", LOW),
		ASK_PART("knob", "G77") };
	const smlm_sample_need_t late = ASK(OUT_ID, "led", "G6", LOW);
	const smlm_binding_t to_g6 = BIND("knob", G6), to_g3 = BIND("knob", G3);
	smlm_policy_t policy = { .bindings = &to_g6, .binding_count = 1,
	    .entry_count = SMLM_EVERY_ENTRY };
	smlm_device_refusal_t r;
	host_t h;

	host_open(unit, &h);
	load(unit, &h, needs, 2, &policy, SMLM_ERR_CATALOG, &r);
	SMLM_CHECK(unit, r.rule == SMLM_RULE_REQUESTED_PIN_IN_USE &&
	    r.entry == LED && r.holder == SMLM_HOLDER_THIS_APP &&
	    r.holder_need == SMLM_NONE && r.holder_entry == G6 &&
	    r.holder_field.bytes == 4 &&
	    memcmp(r.holder_field.untrusted, "knob", 4) == 0);
	policy.bindings = &to_g3;
	load(unit, &h, needs, 2, &policy, SMLM_OK, &r);
	load(unit, &h, &late, 1, &any, SMLM_ERR_CATALOG, &r);
	policy.bindings = &to_g3;
	load(unit, &h, &needs[1], 1, &policy, SMLM_ERR_CATALOG, &r);
	SMLM_CHECK(unit, r.rule == SMLM_RULE_PIN_BOUND_TWICE &&
	    r.entry == G3 && r.holder == SMLM_HOLDER_APP);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK(unit, states[0].values[SELECT] == G3 &&
	    memcmp(states[0].strings, "cdtext", 7) == 0);
	free(h.normal);
}

/* A binding of the policy reads a pad whose input no request may name. */
static void
test_pad_read_by_policy(smlm_unit_t *unit)
{
	const smlm_sample_need_t echo = ASK_LINE("G77", "G77");
	const smlm_binding_t to_g3 = BIND_LINE(G3, G4);
	const smlm_policy_t policy = { .bindings = &to_g3, .binding_count = 1 };
	smlm_device_refusal_t r;
	host_t h;

	host_open(unit, &h);
	load(unit, &h, &echo, 1, &policy, SMLM_OK, &r);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK(unit, states[ECHO + 1].values[0] == G3 &&
	    states[ECHO + 1].values[1] == G4);
	free(h.normal);
}

/*
 * A binding of the policy states no pad where the kind lets a line leave it out,
 * beside another device without one.
 */
static void
test_pad_left_out_by_policy(smlm_unit_t *unit)
{
	const smlm_sample_need_t needs[] = { ASK_LINE("G77", "G77"),
	    ASK_PADS(LOOP_ID, "loop", "RING", "", "") };
	const smlm_binding_t bindings[] = { BIND_LINE(G3, SMLM_NONE),
	    BIND_PADS("loop", RING, SMLM_NONE, SMLM_NONE) };
	const smlm_policy_t policy = { .bindings = bindings,
	    .binding_count = COUNT(bindings) };
	smlm_device_refusal_t r;
	host_t h;

	host_open(unit, &h);
	load(unit, &h, needs, 2, &policy, SMLM_OK, &r);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK(unit, states[ECHO + 1].values[0] == G3 &&
	    states[ECHO + 1].values[1] == SMLM_NONE &&
	    states[RING + 1].configured == 1 &&
	    states[RING + 1].values[0] == SMLM_NONE);
	free(h.normal);
}

/* -------------------------------------------------------------- the tables */

/* A row that no table of kinds or board may hold refuses the engine. */
static void
test_tables(smlm_unit_t *unit)
{
	enum { NO_KIND, KIND_OF_ANOTHER, NO_END, END_PAST, NARROW, NOT_A_PAD,
	    END_OF_A_NUMBER, ENTRY_NARROW, INPUT_OF_ANOTHER, INPUT_OF_NONE,
	    INPUT_OF_TWO, INPUT_WITHOUT_ROWS, INPUT_OF_A_STRING, PULL_PAST,
	    PULL_BEFORE, PULL_ALONE, INPUT_OF_A_NUMBER, PULL_OF_A_NUMBER,
	    OPTIONAL_NUMBER, OPTIONAL_PAST, WHOLE_OPTIONAL, WHOLE, WHOLE_READ,
	    CASES };
	smlm_parameter_t pad, pulls[2];
	smlm_range_t admits;
	smlm_kind_t own[KINDS];
	smlm_device_t device;
	smlm_board_t small = { .devices = &device, .units = units,
	    .device_count = 1, .unit_count = COUNT(units),
	    .pin_count = COUNT(pins) };
	const smlm_config_t cfg = { .apps = 1, .kinds = own,
	    .kind_count = KINDS, .board = &small };
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };

	for (uint32_t i = 0; i < CASES; i++) {
		memcpy(own, kinds, sizeof(own));
		pad = (smlm_parameter_t){ PAD(HIGH) };
		pad.pad = &own[OUT];
		pulls[0] = pulls[1] = input_parameters[0];
		own[IN].parameters = pulls;
		own[LINE] = own[LOOP] = own[OUT];
		own[LINE].identification[0]--;
		own[LOOP].identification[1]++;
		if (i >= INPUT_OF_ANOTHER && i != WHOLE) {
			pad.input = &own[IN];
			pad.pull = UP;
		}
		admits = (smlm_range_t){ 0, UINT32_MAX };
		own[PART] = own[OUT];
		own[PART].identification[0]++;
		own[PAIR].parameters = &pad;
		own[PAIR].parameter_count = 1;
		device = entries[TWIN];
		device.kind = &own[PAIR];
		device.admits = &admits;
		switch (i) {
		case NO_KIND: pad.pad = NULL; break;
		case KIND_OF_ANOTHER: pad.pad = &kinds[OUT]; break;
		case NO_END: pad.pad_end = 0; break;
		case END_PAST: pad.pad_end = OUT_ENDS + 1; break;
		case NARROW: pad.greatest = 7; admits.greatest = 7; break;
		case NOT_A_PAD: pad.sort = SMLM_SORT_NUMBER; break;
		case END_OF_A_NUMBER:
			pad.sort = SMLM_SORT_NUMBER;
			pad.pad = NULL;
			break;
		case ENTRY_NARROW: admits.least = 1; break;
		case INPUT_OF_ANOTHER: pad.input = &kinds[IN]; break;
		case INPUT_OF_NONE: pad.input = &own[OUT]; break;
		case INPUT_OF_TWO: own[IN].parameter_count = 2; break;
		case INPUT_WITHOUT_ROWS:
			/* A kind that is judged behind the one of the pad. */
			pad.input = &own[LINE];
			own[LINE].parameter_count = 1;
			break;
		case INPUT_OF_A_STRING:
			pulls[0].sort = SMLM_SORT_STRING;
			break;
		case PULL_PAST: pad.pull = UP + 1; break;
		case PULL_BEFORE:
			pulls[0].least = NONE;
			pad.pull = DOWN;
			break;
		case PULL_ALONE: pad.input = NULL; break;
		case OPTIONAL_NUMBER:
			pad = (smlm_parameter_t){ .greatest = UINT32_MAX,
			    .optional = 1 };
			break;
		case OPTIONAL_PAST: pad.optional = 2; break;
		case WHOLE_OPTIONAL: pad.optional = 1; break;
		case INPUT_OF_A_NUMBER:
		case PULL_OF_A_NUMBER:
			pad = (smlm_parameter_t){ .greatest = UINT32_MAX };
			if (i == INPUT_OF_A_NUMBER)
				pad.input = &own[IN];
			else
				pad.pull = UP;
			break;
		}
		SMLM_CHECK_EQ(unit, smlm_size_arenas(&arena, 1, &cfg),
		    i >= WHOLE_OPTIONAL ? SMLM_OK : SMLM_ERR_CONFIG);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_pads_refused),
	SMLM_UNIT_CASE(test_pad_outside_the_list),
	SMLM_UNIT_CASE(test_input_outside_the_list),
	SMLM_UNIT_CASE(test_pad_left_out),
	SMLM_UNIT_CASE(test_pads_of_apps),
	SMLM_UNIT_CASE(test_pads_of_policy_refused),
	SMLM_UNIT_CASE(test_pads_of_policy),
	SMLM_UNIT_CASE(test_pad_read_by_policy),
	SMLM_UNIT_CASE(test_pad_left_out_by_policy),
	SMLM_UNIT_CASE(test_tables),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
