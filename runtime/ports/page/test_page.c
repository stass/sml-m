/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The board that a page draws, driven as a page drives it, on programs written by
 * hand and a clock that the test sets: a light's share of the time, a program that
 * waits, one that never does, what the board refuses, the lines that a program says,
 * the clock's promises, and smlm's words on a fault and on a refusal.
 */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "assembly.h"
#include "container_samples.h"
#include "forbidden_samples.h"
#include "light.h"
#include "page.h"
#include "smlm_image.h"
#include "smlm_isa.h"
#include "smlm_kind_Pin_output.h"
#include "smlm_kinds.h"
#include "smlm_slot.h"
#include "smlmicro.h"
#include "unit.h"
#include "verdict_words.h"

enum {
	LED,			/* the word of the program's one device */
	LEVEL,
	WAIT,			/* a time of two words */
	TEXT = WAIT + 2,	/* a string of three */
	VIA = TEXT + 3,
	SLOTS,
};

enum {
	PIN = 15,
	CHANCE = 1,
	GRANT = 2000,
	WAIT_US = 20000,
	/* A wait is over once the clock has passed its time. */
	WAITED_US = WAIT_US + 1,
	MANY = 200,		/* grants */
	/* More than the board has for a program and less than an image can ask for. */
	TOO_MUCH_HEAP = 200000,
	RING = SMLM_IMAGE_LEAST_TEXT_RING_BYTES,
};

/* The clock that the page would have. */
static double now;

double
smlm_page_clock(void)
{
	return (now);
}

typedef struct {
	uint8_t	bytes[SMLM_SAMPLE_MAX];
	size_t	size;
} image_t;

/* One function at 0, and its last slot. */
static const uint8_t table[] = { 0, 0, 0, SLOTS - 1 };

/* The image of the code, one process that asks for the pin and has heap bytes. */
static void
image_of(smlm_unit_t *unit, smlm_asm_t *code, const char *pin, uint32_t heap,
    image_t *out)
{
	smlm_sample_need_t need = { .field = "led", .asked = pin,
	    .end = SMLM_KINDS_END_Pin_output_release };
	const smlm_class_t class = { .stack_bytes = SLOTS * sizeof(uint32_t),
	    .heap_space_bytes = heap, .scratch_bytes = 128, SMLM_STARTS(1),
	    .needs = 1 };

	memcpy(need.kind,
	    smlm_kinds_table[SMLM_KINDS_KIND_Pin_output].identification,
	    sizeof(need.kind));
	out->size = smlm_sample_speaking_app(code->bytes, smlm_asm_finish(code),
	    table, sizeof(table), &class, 1, &need, RING, out->bytes);
	SMLM_CHECK(unit, out->size != 0);
}

static void
set_pin(smlm_asm_t *p, uint32_t high)
{
	smlm_op_li(p, LEVEL, high);
	smlm_op_device(p, LEVEL, LED, 0, SMLM_KINDS_OPERATION_Pin_output_set);
}

static void
wait_after(smlm_asm_t *p)
{
	smlm_op_li(p, WAIT, WAIT_US);
	smlm_op_li(p, WAIT + 1, 0);
	smlm_op_due(p, WAIT, WAIT);
	smlm_op_sleep(p, WAIT);
}

/* High, a wait, low, a wait, for ever. */
static void
blinker(smlm_unit_t *unit, const char *pin, uint32_t heap, image_t *out)
{
	smlm_asm_t p = { .size = 0 };
	const smlm_label_t again = smlm_asm_here(&p);

	set_pin(&p, 1);
	wait_after(&p);
	set_pin(&p, 0);
	wait_after(&p);
	smlm_op_jmp(&p, again);
	image_of(unit, &p, pin, heap, out);
}

/* High, and then nothing but turns. */
static void
spinner(smlm_unit_t *unit, image_t *out)
{
	smlm_asm_t p = { .size = 0 };
	smlm_label_t again;

	set_pin(&p, 1);
	again = smlm_asm_here(&p);
	smlm_op_li(&p, LEVEL, 0);
	smlm_op_jmp(&p, again);
	image_of(unit, &p, "GP15", 512, out);
}

/* Says "ab" times times, waits, says it once more and waits for ever. */
static void
speaker(smlm_unit_t *unit, uint32_t times, image_t *out)
{
	smlm_asm_t p = { .size = 0 };
	smlm_label_t again;

	smlm_op_li(&p, TEXT, 16);
	smlm_op_build(&p, TEXT, 0);
	smlm_op_li(&p, VIA, 'a' << 8 | 'b');
	smlm_op_put(&p, VIA, 15);
	smlm_op_seal(&p, TEXT);
	for (uint32_t i = 0; i < times; i++)
		smlm_op_log(&p, TEXT);
	wait_after(&p);
	smlm_op_log(&p, TEXT);
	again = smlm_asm_here(&p);
	wait_after(&p);
	smlm_op_jmp(&p, again);
	image_of(unit, &p, "GP15", 512, out);
}

/* Says "ab" once and divides by zero. */
static void
divider(smlm_unit_t *unit, image_t *out)
{
	smlm_asm_t p = { .size = 0 };
	const smlm_label_t again = smlm_asm_here(&p);

	smlm_op_li(&p, TEXT, 16);
	smlm_op_build(&p, TEXT, 0);
	smlm_op_li(&p, VIA, 'a' << 8 | 'b');
	smlm_op_put(&p, VIA, 15);
	smlm_op_seal(&p, TEXT);
	smlm_op_log(&p, TEXT);
	smlm_op_li(&p, LEVEL, 0);
	smlm_op_div(&p, LEVEL, LEVEL);
	smlm_op_jmp(&p, again);
	image_of(unit, &p, "GP15", 512, out);
}

/* The start's image and project file, whose text is project unless that is null. */
static smlm_page_start_t
start_project(const image_t *image, const char *project)
{
	uint8_t *room = smlm_page_room_for((uint32_t)image->size);

	now = 0;
	if (room == NULL)
		return (SMLM_PAGE_START_NO_PROGRAM);
	memcpy(room, image->bytes, image->size);
	if (project != NULL) {
		room = smlm_page_project_room_for((uint32_t)strlen(project));
		if (room == NULL)
			return (SMLM_PAGE_START_NO_PROGRAM);
		memcpy(room, project, strlen(project));
	}
	return (smlm_page_start(CHANCE));
}

/* Starts the image as a page does; the clock is at 0. */
static smlm_page_start_t
start(const image_t *image)
{
	return (start_project(image, NULL));
}

/* Whether the board's words begin with want, or are none where that is empty. */
static bool
words_begin(const char *want)
{
	const uint32_t count = smlm_page_words();
	const size_t length = strlen(want);

	if (length == 0 ? count == 0 : count >= length &&
	    memcmp(smlm_page_words_address(), want, length) == 0)
		return (true);
	fprintf(stderr, "said: %.*s\n", (int)count,
	    (const char *)smlm_page_words_address());
	return (false);
}

/* Runs until the program waits or has had MANY grants; the last reason. */
static uint32_t
run_out(void)
{
	uint32_t reason = SMLM_RUN_GRANT;

	for (uint32_t i = 0; i < MANY && reason == SMLM_RUN_GRANT; i++)
		reason = smlm_page_run(GRANT);
	return (reason);
}

static void
test_light(smlm_unit_t *unit)
{
	smlm_page_light_t light = { .began = 0 };

	SMLM_CHECK(unit, smlm_page_light_share(&light, 0) == 0);
	smlm_page_light_set(&light, true, 0);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 0) == 1);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 100) == 1);
	/* High for 25 of 100, in two parts, and set twice to what it is. */
	smlm_page_light_set(&light, true, 110);
	smlm_page_light_set(&light, false, 120);
	smlm_page_light_set(&light, false, 130);
	smlm_page_light_set(&light, true, 195);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 200) == 0.25);
	/* What was before the span counts no more, but for the level. */
	smlm_page_light_set(&light, false, 250);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 300) == 0.5);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 400) == 0);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 400) == 0);
}

static void
test_blinks(smlm_unit_t *unit)
{
	image_t image;

	blinker(unit, "GP15", 512, &image);
	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
	SMLM_CHECK_EQ(unit, smlm_page_level(PIN), SMLM_PAGE_LEVEL_RELEASED);
	SMLM_CHECK(unit, smlm_page_wake_time() == 0);
	for (uint32_t i = 0; i < 6; i++) {
		SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
		SMLM_CHECK_EQ(unit, smlm_page_level(PIN),
		    i % 2 == 0 ? SMLM_PAGE_LEVEL_HIGH : SMLM_PAGE_LEVEL_LOW);
		SMLM_CHECK_EQ(unit, smlm_page_level(PIN + 1),
		    SMLM_PAGE_LEVEL_RELEASED);
		SMLM_CHECK_EQ(unit, (int64_t)(smlm_page_wake_time() - now),
		    WAITED_US);
		now = smlm_page_wake_time();
		SMLM_CHECK(unit, smlm_page_brightness(PIN) == (i % 2 == 0));
	}
	smlm_page_stop();
	SMLM_CHECK_EQ(unit, smlm_page_level(PIN), SMLM_PAGE_LEVEL_RELEASED);
}

/*
 * A program that never waits comes back at the end of each grant, having spent it, and
 * is stopped between two.
 */
static void
test_never_waits(smlm_unit_t *unit)
{
	image_t image;

	spinner(unit, &image);
	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
	for (uint32_t i = 0; i < MANY; i++) {
		SMLM_CHECK_EQ(unit, smlm_page_run(GRANT), SMLM_RUN_GRANT);
		SMLM_CHECK(unit, smlm_page_wake_time() == 0);
	}
	SMLM_CHECK_EQ(unit, smlm_page_run(0), SMLM_RUN_GRANT);
	SMLM_CHECK_EQ(unit, smlm_page_level(PIN), SMLM_PAGE_LEVEL_HIGH);
	smlm_page_stop();
	SMLM_CHECK_EQ(unit, smlm_page_level(PIN), SMLM_PAGE_LEVEL_RELEASED);
	SMLM_CHECK_EQ(unit, smlm_page_run(GRANT), 0);
	SMLM_CHECK(unit, isinf(smlm_page_wake_time()));
	now = 100;
	SMLM_CHECK(unit, smlm_page_brightness(PIN) == 0);
}

/* The largest image has room and one byte more has none. */
static void
test_room(smlm_unit_t *unit)
{
	const uint32_t most = SMLM_SLOT_RP2040_CAPACITY;
	uint8_t *room = smlm_page_room_for(most);

	SMLM_CHECK(unit, room != NULL);
	memset(room, 0xff, most);
	SMLM_CHECK_EQ(unit, smlm_page_start(CHANCE), SMLM_PAGE_START_REFUSED);
	SMLM_CHECK(unit, smlm_page_room_for(most + 1) == NULL);
	SMLM_CHECK_EQ(unit, smlm_page_start(CHANCE), SMLM_PAGE_START_NO_PROGRAM);
	SMLM_CHECK(unit, smlm_page_room_for(UINT32_MAX) == NULL);
	SMLM_CHECK(unit, smlm_page_room_for(0) == NULL);
	SMLM_CHECK_EQ(unit, smlm_page_start(CHANCE), SMLM_PAGE_START_NO_PROGRAM);
}

/* Words in memory, of which the last byte stays zero. */
typedef struct words {
	char	text[256];
	size_t	count;
} words_t;

static void
take_words(void *context, const char *bytes, size_t count)
{
	words_t *words = context;

	if (count < sizeof(words->text) - words->count) {
		memcpy(&words->text[words->count], bytes, count);
		words->count += count;
	}
}

static void
refuse(void *ctx, const smlm_forbidden_t *sample)
{
	smlm_unit_t *unit = ctx;
	uint8_t *room = smlm_page_room_for((uint32_t)sample->size);
	words_t wanted = { .count = 0 };
	uint32_t count;

	/* No bytes are no program. */
	SMLM_CHECK(unit, (room == NULL) == (sample->size == 0));
	if (room == NULL)
		return;
	memcpy(room, sample->bytes, sample->size);
	SMLM_CHECK_EQ(unit, smlm_page_start(CHANCE), SMLM_PAGE_START_REFUSED);
	SMLM_CHECK_EQ(unit, smlm_page_run(GRANT), 0);
	verdict_say((sink_t){ .take = take_words, .context = &wanted },
	    &sample->verdict);
	take_words(&wanted, "\n", 1);
	count = smlm_page_words();
	if (sample->role == SMLM_ISA_ROLE_APP && (count != wanted.count ||
	    memcmp(smlm_page_words_address(), wanted.text, count) != 0))
		smlm_unit_fail(unit, __FILE__, __LINE__, sample->name);
	/* They are said once. */
	SMLM_CHECK_EQ(unit, smlm_page_words(), 0);
}

/* Every forbidden sample is refused, and one for an app by the rule that it breaks. */
static void
test_forbidden(smlm_unit_t *unit)
{
	now = 0;
	SMLM_CHECK(unit, smlm_each_forbidden(refuse, unit) > 100);
}

/* No image with one byte changed is taken, and none ends anything but itself. */
static void
test_damaged(smlm_unit_t *unit)
{
	image_t image;

	blinker(unit, "GP15", 512, &image);
	for (size_t i = 0; i < image.size; i++) {
		image.bytes[i] ^= 0x41;
		SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_REFUSED);
		image.bytes[i] ^= 0x41;
	}
	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
}

/* What the board has not: a contact of that name, and that much memory. */
static void
test_not_on_board(smlm_unit_t *unit)
{
	image_t image;

	blinker(unit, "GP23", 512, &image);
	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_NO_DEVICE);
	SMLM_CHECK_EQ(unit, smlm_page_run(GRANT), 0);
	blinker(unit, "GP15", TOO_MUCH_HEAP, &image);
	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_NO_MEMORY);
	SMLM_CHECK_EQ(unit, smlm_page_run(GRANT), 0);
	blinker(unit, "LED", 512, &image);
	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
}

static void
test_lines(smlm_unit_t *unit)
{
	uint32_t kept = 0;
	image_t image;

	speaker(unit, 2, &image);
	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
	SMLM_CHECK_EQ(unit, smlm_page_next_line(), SMLM_PAGE_NO_LINE);
	SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
	for (uint32_t i = 0; i < 2; i++) {
		SMLM_CHECK_EQ(unit, smlm_page_next_line(), 2);
		SMLM_CHECK(unit, memcmp(smlm_page_line_address(), "ab", 2) == 0);
		SMLM_CHECK_EQ(unit, smlm_page_lines_lost(), 0);
		SMLM_CHECK(unit, !smlm_page_line_cut());
	}
	SMLM_CHECK_EQ(unit, smlm_page_next_line(), SMLM_PAGE_NO_LINE);
	SMLM_CHECK_EQ(unit, smlm_page_lines_lost(), 0);

	/* More than the queue keeps: each is told of, as a line or as lost. */
	speaker(unit, 60, &image);
	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
	SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
	while (smlm_page_next_line() != SMLM_PAGE_NO_LINE)
		kept++;
	SMLM_CHECK(unit, kept > 0 && kept < 60);
	SMLM_CHECK_EQ(unit, smlm_page_lines_lost(), 60 - kept);
	now = smlm_page_wake_time();
	SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
	SMLM_CHECK_EQ(unit, smlm_page_next_line(), 2);
	SMLM_CHECK_EQ(unit, smlm_page_lines_lost(), 0);
}

/* A clock that goes back, or says what is no time, stands where it was. */
static void
test_clock(smlm_unit_t *unit)
{
	static const double wrong[] = { 10, -1, NAN, INFINITY, -INFINITY, 0x1p60 };
	image_t image;

	blinker(unit, "GP15", 512, &image);
	for (size_t i = 0; i < sizeof(wrong) / sizeof(wrong[0]); i++) {
		SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
		SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
		SMLM_CHECK_EQ(unit, smlm_page_level(PIN), SMLM_PAGE_LEVEL_HIGH);
		now = WAITED_US;
		SMLM_CHECK(unit, smlm_page_brightness(PIN) == 1);
		now = wrong[i];
		SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
		SMLM_CHECK_EQ(unit, smlm_page_level(PIN), SMLM_PAGE_LEVEL_LOW);
		SMLM_CHECK_EQ(unit, (int64_t)smlm_page_wake_time(),
		    2 * WAITED_US);
	}
}

/*
 * A program's time begins at its start, wherever the clock is then, and whatever was
 * read of it before.
 */
static void
test_later_start(smlm_unit_t *unit)
{
	static const double starts[] = { 60e6, 0, 1e15 };
	uint8_t *room;
	image_t image;

	blinker(unit, "GP15", 512, &image);
	for (size_t i = 0; i < sizeof(starts) / sizeof(starts[0]); i++) {
		room = smlm_page_room_for((uint32_t)image.size);
		memcpy(room, image.bytes, image.size);
		SMLM_CHECK(unit, smlm_page_brightness(PIN) == 0);
		now = starts[i];
		SMLM_CHECK_EQ(unit, smlm_page_start(CHANCE), SMLM_PAGE_START_STARTED);
		SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
		SMLM_CHECK_EQ(unit, (int64_t)(smlm_page_wake_time() - now),
		    WAITED_US);
		now += 16000;
		SMLM_CHECK(unit, smlm_page_brightness(PIN) == 1);
	}
}

/* A fault is told once, behind what the program said, and by the project's names. */
static void
test_fault_words(smlm_unit_t *unit)
{
	image_t image;

	divider(unit, &image);
	SMLM_CHECK_EQ(unit, start_project(&image, "a.toml\n"
	    "need 2 Pin.output led GP15\nclass 4 1 ma\xe2\x80\xaein\x1b\n"),
	    SMLM_PAGE_START_STARTED);
	SMLM_CHECK(unit, words_begin(""));
	(void)run_out();
	SMLM_CHECK(unit, words_begin(""));
	SMLM_CHECK_EQ(unit, smlm_page_next_line(), 2);
	SMLM_CHECK_EQ(unit, smlm_page_next_line(), SMLM_PAGE_NO_LINE);
	SMLM_CHECK(unit, words_begin("The process ma\\xe2\\x80\\xaein\\x1b stopped: "
	    "it divided by zero (DivideByZero), at code offset "));
	SMLM_CHECK(unit, words_begin(""));

	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
	(void)run_out();
	while (smlm_page_next_line() != SMLM_PAGE_NO_LINE)
		continue;
	SMLM_CHECK(unit, words_begin("The process 0 stopped: "));

	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
	(void)run_out();
	smlm_page_stop();
	SMLM_CHECK(unit, words_begin(""));
}

/* A refusal is told at the project file's line, and without one by its number. */
static void
test_refusal_words(smlm_unit_t *unit)
{
	static const char by_number[] = "The board refused the program: "
	    "request_finds_no_entry, need 0. It has: GP0 ";
	static char many[8192 + 2];
	uint32_t count;
	image_t image;
	char *end;

	blinker(unit, "GP23", 512, &image);
	SMLM_CHECK_EQ(unit, start_project(&image, "a\x1b.toml\n"
	    "need 2 Pin.output l\x7f" "d GP23\nclass 4 1 main\n"),
	    SMLM_PAGE_START_NO_DEVICE);
	SMLM_CHECK(unit, words_begin("a\\x1b.toml:2: l\\x7f" "d = \"GP23\": this board "
	    "has no output pin GP23. It has: GP0 "));
	SMLM_CHECK(unit, words_begin(""));
	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_NO_DEVICE);
	SMLM_CHECK(unit, words_begin(by_number));

	/* What is no project file, and one of more needs than there is room for. */
	SMLM_CHECK_EQ(unit, start_project(&image, "need 2"), SMLM_PAGE_START_NO_DEVICE);
	SMLM_CHECK(unit, words_begin(by_number));
	end = many + snprintf(many, sizeof(many), "a.toml\n");
	for (uint32_t i = 0; i < 129; i++)
		end += snprintf(end, 40, "need 2 Pin.output led GP23\n");
	SMLM_CHECK_EQ(unit, start_project(&image, many), SMLM_PAGE_START_NO_DEVICE);
	SMLM_CHECK(unit, words_begin(by_number));

	/* A name that takes more than the words have room for. */
	end = many + snprintf(many, sizeof(many), "a.toml\nneed 2 Pin.output ");
	memset(end, 1, 4000);
	(void)snprintf(end + 4000, 10, " GP23\n");
	SMLM_CHECK_EQ(unit, start_project(&image, many), SMLM_PAGE_START_NO_DEVICE);
	count = smlm_page_words();
	SMLM_CHECK(unit, count > 8 && count <= 8192 + 4 &&
	    memcmp(smlm_page_words_address() + count - 8, "\\x01...\n", 8) == 0);

	SMLM_CHECK(unit, smlm_page_project_room_for(8192) != NULL);
	SMLM_CHECK(unit, smlm_page_project_room_for(8193) == NULL);
	SMLM_CHECK(unit, smlm_page_project_room_for(UINT32_MAX) == NULL);
	SMLM_CHECK(unit, smlm_page_project_room_for(0) == NULL);
}

/* Any call with nothing started, and with any number. */
static void
test_any_order(smlm_unit_t *unit)
{
	smlm_page_stop();
	smlm_page_stop();
	SMLM_CHECK_EQ(unit, smlm_page_start(CHANCE), SMLM_PAGE_START_NO_PROGRAM);
	SMLM_CHECK_EQ(unit, smlm_page_run(UINT32_MAX), 0);
	SMLM_CHECK_EQ(unit, smlm_page_next_line(), SMLM_PAGE_NO_LINE);
	SMLM_CHECK_EQ(unit, smlm_page_level(UINT32_MAX), SMLM_PAGE_LEVEL_RELEASED);
	SMLM_CHECK(unit, smlm_page_brightness(UINT32_MAX) == 0);
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_any_order),
		SMLM_UNIT_CASE(test_light),
		SMLM_UNIT_CASE(test_blinks),
		SMLM_UNIT_CASE(test_never_waits),
		SMLM_UNIT_CASE(test_room),
		SMLM_UNIT_CASE(test_forbidden),
		SMLM_UNIT_CASE(test_damaged),
		SMLM_UNIT_CASE(test_not_on_board),
		SMLM_UNIT_CASE(test_lines),
		SMLM_UNIT_CASE(test_clock),
		SMLM_UNIT_CASE(test_later_start),
		SMLM_UNIT_CASE(test_fault_words),
		SMLM_UNIT_CASE(test_refusal_words),
	};

	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
