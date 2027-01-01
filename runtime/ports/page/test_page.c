/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The board that a page draws, driven as a page drives it, on programs written by hand
 * and a clock that the test sets: a program that waits, one that never does, the bench
 * and what a hand sets on it, the frames of a strip, what the board refuses, the lines
 * that a program says, the clock's promises, and smlm's words on a fault and on a
 * refusal.
 */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "assembly.h"
#include "container_samples.h"
#include "forbidden_samples.h"
#include "page.h"
#include "pulses.h"
#include "smlm_image.h"
#include "smlm_isa.h"
#include "smlm_kind_Analog_input.h"
#include "smlm_kind_ColorLed_strip.h"
#include "smlm_kind_Pin_input.h"
#include "smlm_kind_Pin_output.h"
#include "smlm_kind_Pulse_line.h"
#include "smlm_kind_Pwm_output.h"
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

/* The need of a device of the kind, a SMLM_KINDS_KIND_ constant, by its request. */
static smlm_sample_need_t
need_of(uint32_t kind, const char *field, const char *asked, uint32_t end)
{
	smlm_sample_need_t need = { .field = field, .asked = asked, .end = end };

	memcpy(need.kind, smlm_kinds_table[kind].identification,
	    sizeof(need.kind));
	return (need);
}

/* The image of the code, one process that asks for the needs and has heap bytes. */
static void
image_with(smlm_unit_t *unit, smlm_asm_t *code, const smlm_sample_need_t needs[],
    uint32_t count, uint32_t heap, image_t *out)
{
	const smlm_class_t class = { .stack_bytes = SLOTS * sizeof(uint32_t),
	    .heap_space_bytes = heap, .scratch_bytes = 128, SMLM_STARTS(1),
	    .needs = count };

	out->size = smlm_sample_speaking_app(code->bytes, smlm_asm_finish(code),
	    table, sizeof(table), &class, 1, needs, RING, out->bytes);
	SMLM_CHECK(unit, out->size != 0);
}

/* The same with the pin alone. */
static void
image_of(smlm_unit_t *unit, smlm_asm_t *code, const char *pin, uint32_t heap,
    image_t *out)
{
	const smlm_sample_need_t need = need_of(SMLM_KINDS_KIND_Pin_output, "led",
	    pin, SMLM_KINDS_END_Pin_output_release);

	image_with(unit, code, &need, 1, heap, out);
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

/*
 * The pin follows a button with the pull, which is asked every WAIT_US.  Beside the two
 * the program holds a knob and two PWM outputs.
 */
static void
follower(smlm_unit_t *unit, int64_t pull, image_t *out)
{
	smlm_sample_need_t needs[] = {
		need_of(SMLM_KINDS_KIND_Pin_output, "led", "GP15",
		    SMLM_KINDS_END_Pin_output_release),
		need_of(SMLM_KINDS_KIND_Pin_input, "button", "GP14",
		    SMLM_KINDS_END_Pin_input_release),
		need_of(SMLM_KINDS_KIND_Analog_input, "knob", "A1",
		    SMLM_KINDS_END_Analog_input_release),
		need_of(SMLM_KINDS_KIND_Pwm_output, "servo", "GP9",
		    SMLM_KINDS_END_Pwm_output_release),
	};
	smlm_asm_t p = { .size = 0 };
	smlm_label_t again;

	needs[1].values = &pull;
	needs[1].value_count = 1;
	/* The words of the devices are the first slots, so the others lie above. */
	again = smlm_asm_here(&p);
	smlm_op_device(&p, VIA, 1, 1, SMLM_KINDS_OPERATION_Pin_input_read);
	smlm_op_device(&p, VIA, LED, 0, SMLM_KINDS_OPERATION_Pin_output_set);
	smlm_op_li(&p, TEXT, WAIT_US);
	smlm_op_li(&p, TEXT + 1, 0);
	smlm_op_due(&p, TEXT, TEXT);
	smlm_op_sleep(&p, TEXT);
	smlm_op_jmp(&p, again);
	image_with(unit, &p, needs, 4, 512, out);
}

enum { LEDS = 8, POLL_US = 50 };

static void
set_first(smlm_asm_t *p, uint32_t color)
{
	smlm_op_li(p, TEXT, 0);
	smlm_op_li(p, TEXT + 1, color);
	smlm_op_device(p, TEXT, 0, 0, SMLM_KINDS_OPERATION_ColorLed_strip_set);
}

/* The image of the code, one process that has a strip of LEDS on GP15. */
static void
image_of_strip(smlm_unit_t *unit, smlm_asm_t *code, uint32_t end, image_t *out)
{
	const int64_t values[SMLM_KINDS_PARAMETERS_ColorLed_strip] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = LEDS,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] =
		    SMLM_KINDS_WORD_ColorLed_strip_order_default,
	};
	smlm_sample_need_t need = need_of(SMLM_KINDS_KIND_ColorLed_strip, "strip",
	    "GP15", end);

	need.values = values;
	need.value_count = SMLM_KINDS_PARAMETERS_ColorLed_strip;
	image_with(unit, code, &need, 1, 512, out);
}

static void
wait_and_show_blue(smlm_asm_t *p)
{
	wait_after(p);
	set_first(p, 0x0009);
	smlm_op_device(p, TEXT, 0, 0, SMLM_KINDS_OPERATION_ColorLed_strip_show);
}

/*
 * Waits, shows blue on the first LED of a strip, and green there as soon as the driver
 * takes it, for which it asks every POLL_US; then it waits for ever.
 */
static void
painter(smlm_unit_t *unit, uint32_t end, image_t *out)
{
	smlm_asm_t p = { .size = 0 };
	smlm_label_t again, taken;

	wait_and_show_blue(&p);
	again = smlm_asm_here(&p);
	smlm_op_li(&p, WAIT, POLL_US);
	smlm_op_li(&p, WAIT + 1, 0);
	smlm_op_due(&p, WAIT, WAIT);
	smlm_op_sleep(&p, WAIT);
	set_first(&p, 0x0900);
	smlm_op_jnz(&p, TEXT, again);
	smlm_op_device(&p, TEXT, 0, 0, SMLM_KINDS_OPERATION_ColorLed_strip_show);
	taken = smlm_asm_here(&p);
	wait_after(&p);
	smlm_op_jmp(&p, taken);
	image_of_strip(unit, &p, end, out);
}

/* Waits, shows blue on the first LED, and ends by a fault. */
static void
flash(smlm_unit_t *unit, uint32_t end, image_t *out)
{
	smlm_asm_t p = { .size = 0 };
	const smlm_label_t again = smlm_asm_here(&p);

	wait_and_show_blue(&p);
	smlm_op_li(&p, LEVEL, 0);
	smlm_op_div(&p, LEVEL, LEVEL);
	smlm_op_jmp(&p, again);
	image_of_strip(unit, &p, end, out);
}

/* A line of timed pulses at the contact, of four letters, and with no trigger. */
static smlm_sample_need_t
line_at(const char *field, const char *contact)
{
	static const int64_t names[SMLM_KINDS_PARAMETERS_Pulse_line] = {
		[SMLM_KINDS_PARAMETER_Pulse_line_line] = SMLM_SAMPLE_STRING(4),
		[SMLM_KINDS_PARAMETER_Pulse_line_trigger] = SMLM_SAMPLE_STRING(0),
	};
	smlm_sample_need_t need = need_of(SMLM_KINDS_KIND_Pulse_line, field, "PULSES",
	    SMLM_KINDS_END_Pulse_line_finish);

	need.values = names;
	need.value_count = SMLM_KINDS_PARAMETERS_Pulse_line;
	need.strings = (const uint8_t *)contact;
	need.strings_bytes = 4;
	return (need);
}

/* Starts a turn on each of two lines, of which one waits for the other, and waits. */
static void
two_turns(smlm_unit_t *unit, image_t *out)
{
	const smlm_sample_need_t needs[] = { line_at("one", "GP17"),
	    line_at("other", "GP16") };
	smlm_asm_t p = { .size = 0 };
	smlm_label_t again;

	/* The words of the devices are the first slots, so the others lie above. */
	for (uint32_t line = 0; line < 2; line++) {
		smlm_op_li(&p, TEXT, 2000);
		smlm_op_li(&p, TEXT + 1, 84);
		smlm_op_device(&p, TEXT, line, line,
		    SMLM_KINDS_OPERATION_Pulse_line_exchange);
	}
	again = smlm_asm_here(&p);
	wait_after(&p);
	smlm_op_jmp(&p, again);
	image_with(unit, &p, needs, 2, 512, out);
}

/*
 * Starts the image as a page does, with what the board is told of its project file: the
 * text project, unless that is null, and the libraries; the clock is at 0.
 */
static smlm_page_start_t
start_told(const image_t *image, const char *project, uint32_t libraries)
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
	return (smlm_page_start(CHANCE, libraries));
}

static smlm_page_start_t
start_project(const image_t *image, const char *project)
{
	return (start_told(image, project, 0));
}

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
	SMLM_CHECK_EQ(unit, smlm_page_start(CHANCE, 0), SMLM_PAGE_START_REFUSED);
	SMLM_CHECK(unit, smlm_page_room_for(most + 1) == NULL);
	SMLM_CHECK_EQ(unit, smlm_page_start(CHANCE, 0), SMLM_PAGE_START_NO_PROGRAM);
	SMLM_CHECK(unit, smlm_page_room_for(UINT32_MAX) == NULL);
	SMLM_CHECK(unit, smlm_page_room_for(0) == NULL);
	SMLM_CHECK_EQ(unit, smlm_page_start(CHANCE, 0), SMLM_PAGE_START_NO_PROGRAM);
}

/*
 * Whoever asks for room writes there, and the engine reads its image there: so the
 * program has ended by then, whether there is room or none.
 */
static void
test_room_of_a_program(smlm_unit_t *unit)
{
	static const uint32_t asked[] = { 1, SMLM_SLOT_RP2040_CAPACITY,
	    SMLM_SLOT_RP2040_CAPACITY + 1, 0 };
	image_t image;

	blinker(unit, "GP15", 512, &image);
	for (size_t i = 0; i < sizeof(asked) / sizeof(asked[0]); i++) {
		SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
		SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
		(void)smlm_page_room_for(asked[i]);
		SMLM_CHECK_EQ(unit, smlm_page_run(GRANT), 0);
	}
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
	SMLM_CHECK_EQ(unit, smlm_page_start(CHANCE, 0), SMLM_PAGE_START_REFUSED);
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
		SMLM_CHECK_EQ(unit, smlm_page_start(CHANCE, 0), SMLM_PAGE_START_STARTED);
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

/* The bench has what the program holds, under its names, and none behind a stop. */
static void
test_bench(smlm_unit_t *unit)
{
	static const struct {
		const char		*field, *contact;
		uint32_t		 pin;
		smlm_page_part_t	 part, under_tone;
	} held[] = {
		{ "led", "GP15", 15, SMLM_PAGE_PART_LIGHT, SMLM_PAGE_PART_LIGHT },
		{ "button", "GP14", 14, SMLM_PAGE_PART_BUTTON,
		    SMLM_PAGE_PART_BUTTON },
		{ "knob", "A1", 27, SMLM_PAGE_PART_POTENTIOMETER,
		    SMLM_PAGE_PART_POTENTIOMETER },
		{ "servo", "GP9", 9, SMLM_PAGE_PART_LIGHT, SMLM_PAGE_PART_BUZZER },
	};
	enum { HELD = sizeof(held) / sizeof(held[0]) };
	image_t image;

	follower(unit, SMLM_KINDS_WORD_Pin_input_pull_up, &image);
	for (uint32_t tone = 0; tone <= 1; tone++) {
		SMLM_CHECK_EQ(unit, start_told(&image, NULL,
		    tone << SMLM_PAGE_LIBRARY_TONE), SMLM_PAGE_START_STARTED);
		SMLM_CHECK_EQ(unit, smlm_page_devices(), HELD);
		for (uint32_t i = 0; i < HELD; i++) {
			SMLM_CHECK_EQ(unit, smlm_page_device_part(i),
			    tone != 0 ? held[i].under_tone : held[i].part);
			SMLM_CHECK_EQ(unit, smlm_page_device_pin(i), held[i].pin);
			SMLM_CHECK(unit, strcmp(smlm_page_device_contact(i),
			    held[i].contact) == 0);
			SMLM_CHECK_EQ(unit, smlm_page_device_field_bytes(i),
			    (int64_t)strlen(held[i].field));
			SMLM_CHECK(unit, memcmp(smlm_page_device_field(i),
			    held[i].field, strlen(held[i].field)) == 0);
		}
	}
	smlm_page_stop();
	SMLM_CHECK_EQ(unit, smlm_page_devices(), 0);
}

/* A program finds a button's level as the pull and the hand have it. */
static void
test_button(smlm_unit_t *unit)
{
	static const struct {
		int64_t			pull;
		smlm_page_level_t	up, down;
	} pulls[] = {
		{ SMLM_KINDS_WORD_Pin_input_pull_up, SMLM_PAGE_LEVEL_HIGH,
		    SMLM_PAGE_LEVEL_LOW },
		{ SMLM_KINDS_WORD_Pin_input_pull_down, SMLM_PAGE_LEVEL_LOW,
		    SMLM_PAGE_LEVEL_HIGH },
		{ SMLM_KINDS_WORD_Pin_input_pull_none, SMLM_PAGE_LEVEL_LOW,
		    SMLM_PAGE_LEVEL_HIGH },
	};
	image_t image;

	for (size_t i = 0; i < sizeof(pulls) / sizeof(pulls[0]); i++) {
		follower(unit, pulls[i].pull, &image);
		SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
		for (int32_t down = 0; down <= 1; down++) {
			SMLM_CHECK(unit, smlm_page_set(1, SMLM_PAGE_TAKES_PRESSED,
			    down));
			SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
			SMLM_CHECK_EQ(unit, smlm_page_level(PIN),
			    down != 0 ? pulls[i].down : pulls[i].up);
			now = smlm_page_wake_time();
		}
		/* A hand that held it is gone with the program. */
		SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
		SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
		SMLM_CHECK_EQ(unit, smlm_page_level(PIN), pulls[i].up);
	}
}

/*
 * A press that a program was to be told of, and that came behind its last run, is not
 * told to the one that holds the pin after it.
 */
static void
test_press_before_a_stop(smlm_unit_t *unit)
{
	image_t image;

	follower(unit, SMLM_KINDS_WORD_Pin_input_pull_up, &image);
	for (uint32_t starts = 0; starts < 2; starts++) {
		SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
		SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
		SMLM_CHECK_EQ(unit, smlm_page_level(PIN), SMLM_PAGE_LEVEL_HIGH);
		SMLM_CHECK_EQ(unit, (int64_t)smlm_page_wake_time(), WAITED_US);
		SMLM_CHECK(unit, smlm_page_set(1, SMLM_PAGE_TAKES_PRESSED, 1));
		SMLM_CHECK(unit, smlm_page_wake_time() == 0);
		smlm_page_stop();
	}
}

/* Runs whatever has something to do until the time. */
static void
run_until(double time)
{
	while (smlm_page_wake_time() <= time) {
		if (smlm_page_wake_time() > now)
			now = smlm_page_wake_time();
		(void)smlm_page_run(GRANT);
	}
	now = time;
}

/* How long a frame is out: its bits, 1.25 us each, and the latch time. */
enum { GREEN = 1, BLUE = 2, FRAME_US = LEDS * 24 * 5 / 4 + 300 };

/* Whether the first LED has these two colors, and all else is dark. */
static bool
strip_shows(uint8_t green, uint8_t blue)
{
	const uint8_t *const colors = smlm_page_device_colors(0);

	for (uint32_t i = 0; i < 3 * LEDS; i++)
		if (colors[i] != (i == GREEN ? green : i == BLUE ? blue : 0))
			return (false);
	return (true);
}

/* Starts the painter, whatever was before it, and follows what its strip shows. */
static void
follow_painter(smlm_unit_t *unit, const image_t *image)
{
	SMLM_CHECK_EQ(unit, start(image), SMLM_PAGE_START_STARTED);
	SMLM_CHECK_EQ(unit, smlm_page_device_part(0), SMLM_PAGE_PART_STRIP);
	SMLM_CHECK_EQ(unit, smlm_page_device_leds(0), LEDS);
	SMLM_CHECK(unit, strip_shows(0, 0));
	run_until(WAITED_US + FRAME_US - 1);
	SMLM_CHECK(unit, strip_shows(0, 0));
	run_until(WAITED_US + FRAME_US);
	SMLM_CHECK(unit, strip_shows(0, 9));
	run_until(WAITED_US + 2 * FRAME_US + 2 * POLL_US);
	SMLM_CHECK(unit, strip_shows(9, 0));
}

/*
 * A strip shows a frame once it is out, and the driver takes no other before, so the
 * second is shown as well.  A program that comes after finds a dark strip.
 */
static void
test_strip(smlm_unit_t *unit)
{
	image_t image;

	painter(unit, SMLM_KINDS_END_ColorLed_strip_off, &image);
	follow_painter(unit, &image);
	follow_painter(unit, &image);
}

/*
 * A stop leaves the generator free under either end policy, in the driver's first frame
 * and in one of the program's.
 */
static void
test_stop_in_a_frame(smlm_unit_t *unit)
{
	static const uint32_t ends[] = { SMLM_KINDS_END_ColorLed_strip_off,
	    SMLM_KINDS_END_ColorLed_strip_hold };
	static const double stops[] = { 0, WAITED_US + 1 };
	image_t image;

	for (size_t i = 0; i < 4; i++) {
		painter(unit, ends[i / 2], &image);
		SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
		run_until(stops[i % 2]);
		SMLM_CHECK_EQ(unit, smlm_page_level(PIN), SMLM_PAGE_LEVEL_LOW);
		smlm_page_stop();
		SMLM_CHECK_EQ(unit, smlm_page_level(PIN), SMLM_PAGE_LEVEL_RELEASED);
		SMLM_CHECK_EQ(unit, smlm_page_device_leds(0), 0);
		SMLM_CHECK(unit, smlm_page_device_colors(0) == NULL);
		/* One dark frame, the driver's own, and nothing left of a reset. */
		SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
		run_until(0);
		SMLM_CHECK_EQ(unit, (int64_t)smlm_page_wake_time(), FRAME_US);
		run_until(FRAME_US);
		SMLM_CHECK_EQ(unit, (int64_t)smlm_page_wake_time(), WAITED_US);
		follow_painter(unit, &image);
	}
}

/*
 * The end of a frame wakes a board whose program has ended: the strip is made dark behind
 * the program's frame and its pin released, or it keeps its colors, by the end policy.
 */
static void
test_strip_after_its_program(smlm_unit_t *unit)
{
	image_t image;

	flash(unit, SMLM_KINDS_END_ColorLed_strip_off, &image);
	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
	run_until(WAITED_US);
	SMLM_CHECK_EQ(unit, (int64_t)smlm_page_wake_time(), WAITED_US + FRAME_US);
	run_until(WAITED_US + FRAME_US);
	SMLM_CHECK(unit, strip_shows(0, 9));
	SMLM_CHECK_EQ(unit, (int64_t)smlm_page_wake_time(), WAITED_US + 2 * FRAME_US);
	run_until(WAITED_US + 2 * FRAME_US);
	SMLM_CHECK(unit, strip_shows(0, 0));
	SMLM_CHECK_EQ(unit, smlm_page_level(PIN), SMLM_PAGE_LEVEL_RELEASED);
	SMLM_CHECK(unit, isinf(smlm_page_wake_time()));

	flash(unit, SMLM_KINDS_END_ColorLed_strip_hold, &image);
	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
	run_until(WAITED_US + 2 * FRAME_US);
	SMLM_CHECK(unit, strip_shows(0, 9));
	SMLM_CHECK(unit, isinf(smlm_page_wake_time()));
}

/*
 * A program that is stopped in a turn leaves none to the next, whose own turns end as if
 * it were the first.  The clock stands still, so that no run ends the turn that was left.
 */
static void
test_stop_in_a_turn(smlm_unit_t *unit)
{
	uint64_t second;
	image_t image;

	two_turns(unit, &image);
	for (uint32_t starts = 0; starts < 2; starts++) {
		SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
		SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
		SMLM_CHECK(unit, smlm_page_pulses_due() == 65535);
		smlm_page_stop();
		SMLM_CHECK(unit, smlm_page_pulses_due() == SMLM_NEVER);
	}
	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
	SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
	now = 65535;
	SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
	second = smlm_page_pulses_due();
	SMLM_CHECK(unit, second == 2 * 65535);
	now = (double)second;
	SMLM_CHECK_EQ(unit, run_out(), SMLM_RUN_IDLE);
	SMLM_CHECK(unit, smlm_page_pulses_due() == SMLM_NEVER);
	smlm_page_stop();
}

/* A part takes what is its own, in its range, and nothing else. */
static void
test_takes(smlm_unit_t *unit)
{
	image_t image;

	follower(unit, SMLM_KINDS_WORD_Pin_input_pull_up, &image);
	SMLM_CHECK_EQ(unit, start(&image), SMLM_PAGE_START_STARTED);
	SMLM_CHECK(unit, smlm_page_set(2, SMLM_PAGE_TAKES_TURN, 0));
	SMLM_CHECK(unit, smlm_page_set(2, SMLM_PAGE_TAKES_TURN, UINT16_MAX));
	SMLM_CHECK(unit, !smlm_page_set(2, SMLM_PAGE_TAKES_TURN, UINT16_MAX + 1));
	SMLM_CHECK(unit, !smlm_page_set(2, SMLM_PAGE_TAKES_TURN, -1));
	SMLM_CHECK(unit, !smlm_page_set(2, SMLM_PAGE_TAKES_PRESSED, 1));
	SMLM_CHECK(unit, !smlm_page_set(1, SMLM_PAGE_TAKES_PRESSED, 2));
	SMLM_CHECK(unit, !smlm_page_set(0, SMLM_PAGE_TAKES_PRESSED, 1));
	SMLM_CHECK(unit, !smlm_page_set(1, 0, 0));
	SMLM_CHECK(unit, !smlm_page_set(1, UINT8_MAX + 1 + SMLM_PAGE_TAKES_PRESSED,
	    1));
	SMLM_CHECK(unit, !smlm_page_set(4, SMLM_PAGE_TAKES_PRESSED, 1));
	SMLM_CHECK(unit, !smlm_page_set(UINT32_MAX, SMLM_PAGE_TAKES_TURN, 1));
}

/* Any call with nothing started, and with any number. */
static void
test_any_order(smlm_unit_t *unit)
{
	smlm_page_stop();
	smlm_page_stop();
	SMLM_CHECK_EQ(unit, smlm_page_start(CHANCE, 0), SMLM_PAGE_START_NO_PROGRAM);
	SMLM_CHECK_EQ(unit, smlm_page_run(UINT32_MAX), 0);
	SMLM_CHECK_EQ(unit, smlm_page_next_line(), SMLM_PAGE_NO_LINE);
	SMLM_CHECK_EQ(unit, smlm_page_level(UINT32_MAX), SMLM_PAGE_LEVEL_RELEASED);
	SMLM_CHECK(unit, smlm_page_brightness(UINT32_MAX) == 0);
	SMLM_CHECK(unit, smlm_page_pitch(UINT32_MAX) == 0);
	SMLM_CHECK(unit, !smlm_page_set(0, SMLM_PAGE_TAKES_PRESSED, 1));
	SMLM_CHECK_EQ(unit, smlm_page_devices(), 0);
	SMLM_CHECK_EQ(unit, smlm_page_device_part(0), SMLM_PAGE_PART_NONE);
	SMLM_CHECK_EQ(unit, smlm_page_device_pin(0), SMLM_PAGE_NO_PIN);
	SMLM_CHECK_EQ(unit, smlm_page_device_contact(UINT32_MAX)[0], '\0');
	SMLM_CHECK_EQ(unit, smlm_page_device_field_bytes(0), 0);
	SMLM_CHECK(unit, smlm_page_device_field(0) != NULL);
	SMLM_CHECK_EQ(unit, smlm_page_device_leds(0), 0);
	SMLM_CHECK(unit, smlm_page_device_colors(UINT32_MAX) == NULL);
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_any_order),
		SMLM_UNIT_CASE(test_blinks),
		SMLM_UNIT_CASE(test_bench),
		SMLM_UNIT_CASE(test_button),
		SMLM_UNIT_CASE(test_press_before_a_stop),
		SMLM_UNIT_CASE(test_strip),
		SMLM_UNIT_CASE(test_stop_in_a_frame),
		SMLM_UNIT_CASE(test_strip_after_its_program),
		SMLM_UNIT_CASE(test_takes),
		SMLM_UNIT_CASE(test_never_waits),
		SMLM_UNIT_CASE(test_room),
		SMLM_UNIT_CASE(test_room_of_a_program),
		SMLM_UNIT_CASE(test_forbidden),
		SMLM_UNIT_CASE(test_damaged),
		SMLM_UNIT_CASE(test_not_on_board),
		SMLM_UNIT_CASE(test_lines),
		SMLM_UNIT_CASE(test_clock),
		SMLM_UNIT_CASE(test_later_start),
		SMLM_UNIT_CASE(test_fault_words),
		SMLM_UNIT_CASE(test_refusal_words),
		/* The last: its seeded fault leaves what the next program would meet. */
		SMLM_UNIT_CASE(test_stop_in_a_turn),
	};

	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
