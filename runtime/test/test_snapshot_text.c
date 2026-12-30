/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The reader of a snapshot (tools/smlm-inspect/snapshot_text.h) on the sample of
 * its fuzz target: its text, line for line; and what it says of one that is cut,
 * damaged, of another instruction set or format, or of records in no order.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fuzz_snapshot.h"
#include "smlm_image.h"
#include "smlmicro.h"
#include "snapshot.h"
#include "source_map.h"
#include "unit.h"

#define	APP_1	SMLM_SNAPSHOT_ENGINE_SIZE
#define	WAITS	(APP_1 + SMLM_SNAPSHOT_APP_SIZE)
#define	AGAIN	(WAITS + SMLM_SNAPSHOT_PROCESS_SIZE)
#define	APP_2	(AGAIN + SMLM_SNAPSHOT_PROCESS_SIZE)
#define	ENDED	(APP_2 + SMLM_SNAPSHOT_APP_SIZE)
#define	WHOLE	(ENDED + SMLM_SNAPSHOT_PROCESS_SIZE)

typedef struct {
	uint8_t	input[SMLM_FUZZ_SNAPSHOT_MAX_INPUT];
	uint8_t	*bytes;
} sample_t;

static void
sample(smlm_unit_t *unit, sample_t *s)
{
	SMLM_CHECK(unit, smlm_fuzz_snapshot_sample(s->input) ==
	    SMLM_FUZZ_SNAPSHOT_HEAD + WHOLE);
	s->bytes = s->input + SMLM_FUZZ_SNAPSHOT_HEAD;
}

/* Stores value in the four bytes at at of the record of size bytes at record. */
static void
change(sample_t *s, size_t record, size_t size, size_t at, uint32_t value)
{
	smlm_snapshot_put_le(s->bytes + record + at, value, 4);
	smlm_snapshot_put_le(s->bytes + record + size - 4,
	    smlm_snapshot_sum(s->bytes + record, size - 4), 4);
}

/* The text of the size bytes at bytes, which the caller frees, and what is told. */
static char *
text_of(const uint8_t *bytes, size_t size, snapshot_told_t *told)
{
	const snapshot_image_t image = smlm_fuzz_snapshot_image();
	size_t length;
	char *text;
	FILE *to = open_memstream(&text, &length);

	*told = snapshot_text(to, bytes, size, &image, 1);
	fclose(to);
	return (text);
}

static bool
says(const uint8_t *bytes, size_t size, snapshot_told_t want, const char *what)
{
	snapshot_told_t told;
	char *text = text_of(bytes, size, &told);
	const bool found = strstr(text, what) != NULL;

	free(text);
	return (found && told == want);
}

static void
test_text(smlm_unit_t *unit)
{
	static const char want[] =
	    "snapshot at 2.500 s on the engine's clock: 2 apps\n"
	    "app 1: running, 2 processes\n"
	    "  runs app\\x1b.img\n"
	    "  process 0, class 0: waits for a message, 0.250 s more\n"
	    "    at nth, list.sml:7\n"
	    "    called from lo\\\\op, app.sml:12\n"
	    "    called from lo\\\\op, app.sml:12\n"
	    "    called from main, app.sml:30\n"
	    "    5 callers in all: the innermost 8 are shown, a run of "
	    "equal ones as one\n"
	    "    stack 18 of 64 words and the running function's own, "
	    "heap 30 of 128 words after 1 collection\n"
	    "    mailbox: 0 messages in 0 of 16 words, 2 registrations of "
	    "which 1 fired, the oldest for 0.004 s\n"
	    "  process 1, class 1: is to start again, 0.001 s more\n"
	    "    started again 1 time\n"
	    "    2 processes of this place ended by a fault\n"
	    "    app.sml:12: the process 1 stopped: it divided by zero "
	    "(DivideByZero), in nth, list.sml:7, reached from lo\\\\op.\n"
	    "    called from lo\\\\op, app.sml:12\n"
	    "app 2: stopped, 1 process, with cleanup still to do\n"
	    "  runs code of 41 bytes, which is none of the images given\n"
	    "  process 0, class 3: no process runs in its place\n"
	    "    the last process here came to its end\n"
	    "    it left 3 items in its mailbox\n"
	    "of a fault the innermost 4 callers are kept, a run of equal "
	    "ones as one\n";
	snapshot_told_t told;
	sample_t s;
	char *text;

	sample(unit, &s);
	text = text_of(s.bytes, WHOLE, &told);
	SMLM_CHECK_EQ(unit, told, SNAPSHOT_TOLD);
	if (strcmp(text, want) != 0)
		smlm_unit_fail(unit, __FILE__, __LINE__, text);
	free(text);
	SMLM_CHECK(unit, smlm_fuzz_snapshot(s.input,
	    SMLM_FUZZ_SNAPSHOT_HEAD + WHOLE));
}

/*
 * Every cut of the file and every change of one bit is told of, and what is
 * whole beside it is shown.
 */
static void
test_damage(smlm_unit_t *unit)
{
	snapshot_told_t told;
	sample_t s;

	sample(unit, &s);
	for (size_t cut = 0; cut < WHOLE; cut++) {
		uint8_t *exact = smlm_unit_alloc(cut + (cut == 0));

		memcpy(exact, s.bytes, cut);
		free(text_of(exact, cut, &told));
		SMLM_CHECK_EQ(unit, told, cut < APP_1 ? SNAPSHOT_NONE :
		    SNAPSHOT_TOLD_IN_PART);
		free(exact);
	}
	for (size_t bit = 0; bit < 8 * WHOLE; bit++) {
		s.bytes[bit / 8] ^= (uint8_t)(1u << bit % 8);
		free(text_of(s.bytes, WHOLE, &told));
		SMLM_CHECK_EQ(unit, told, SNAPSHOT_TOLD_IN_PART);
		s.bytes[bit / 8] ^= (uint8_t)(1u << bit % 8);
	}
	s.bytes[WAITS + 40] ^= 1;
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD_IN_PART,
	    "bytes 76 to 239 are damaged and not shown\n"
	    "  process 0 is missing\n  process 1, class 1: is to start"));
	s.bytes[WAITS + 40] ^= 1;
	s.bytes[APP_1] ^= 1;
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD_IN_PART,
	    "app 1: its own record is missing\n  process 0, class 0: waits for "
	    "a message, 0.250 s more\n    at code offset 21\n"
	    "    called from code offset 12\n"));
	s.bytes[APP_1] ^= 1;
	s.bytes[0] ^= 1;
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD_IN_PART,
	    "waits in operation 98 until tick 2750000\n"));
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD_IN_PART,
	    "the first record of the snapshot is missing"));
	/* A byte lost, as over a serial line, costs one record. */
	s.bytes[0] ^= 1;
	memmove(s.bytes + AGAIN + 9, s.bytes + AGAIN + 10, WHOLE - AGAIN - 10);
	SMLM_CHECK(unit, says(s.bytes, WHOLE - 1, SNAPSHOT_TOLD_IN_PART,
	    "  process 1 is missing\napp 2: stopped"));
}

/* What the buffer did not hold is told, and is no damage. */
static void
test_left_out(smlm_unit_t *unit)
{
	sample_t s;

	sample(unit, &s);
	change(&s, 0, SMLM_SNAPSHOT_ENGINE_SIZE,
	    SMLM_SNAPSHOT_ENGINE_BYTES_OFFSET, AGAIN);
	SMLM_CHECK(unit, says(s.bytes, AGAIN, SNAPSHOT_TOLD,
	    "  process 1 is missing\napp 2 is missing\n"
	    "the buffer held 240 of the 604 bytes: the rest was left out\n"));
	/* Bytes of an older snapshot behind it are none of its own. */
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD,
	    "364 bytes behind the snapshot are not read\n"));
}

/* Numbers that have no meaning, each with a checksum that holds. */
static void
test_unknown(smlm_unit_t *unit)
{
	const uint32_t most = UINT32_MAX;
	sample_t s;

	sample(unit, &s);
	change(&s, WAITS, SMLM_SNAPSHOT_PROCESS_SIZE,
	    SMLM_SNAPSHOT_PROCESS_PLACE_OFFSET, 40);
	change(&s, AGAIN, SMLM_SNAPSHOT_PROCESS_SIZE,
	    SMLM_SNAPSHOT_PROCESS_FAULT_OFFSET, 256 + 2);
	change(&s, APP_2, SMLM_SNAPSHOT_APP_SIZE,
	    SMLM_SNAPSHOT_APP_STATE_OFFSET, 77);
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD,
	    "    at code offset 40\n"));
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD,
	    "it ended by the fault number 258"));
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD,
	    "app 2: in a state that this tool has no name for (77)"));
	change(&s, WAITS, SMLM_SNAPSHOT_PROCESS_SIZE,
	    SMLM_SNAPSHOT_PROCESS_OPERATION_OFFSET, 256 + 0x62);
	change(&s, AGAIN, SMLM_SNAPSHOT_PROCESS_SIZE,
	    SMLM_SNAPSHOT_PROCESS_PROCESS_OFFSET, most);
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD_IN_PART,
	    "waits in operation 354, 0.250 s more\n"));
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD_IN_PART,
	    "  process 1 to 4294967294 are missing\n"));
	change(&s, 0, SMLM_SNAPSHOT_ENGINE_SIZE,
	    SMLM_SNAPSHOT_ENGINE_TICK_HZ_OFFSET, 0);
	change(&s, 0, SMLM_SNAPSHOT_ENGINE_SIZE,
	    SMLM_SNAPSHOT_ENGINE_BYTES_OFFSET, most);
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD_IN_PART,
	    "snapshot at 2500000 ticks on"));
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD_IN_PART,
	    "the snapshot has 4294966691 bytes more than are here\n"));

	/* Another instruction set gives no name; another format is not read. */
	sample(unit, &s);
	change(&s, 0, SMLM_SNAPSHOT_ENGINE_SIZE,
	    SMLM_SNAPSHOT_ENGINE_INSTRUCTIONS_OFFSET,
	    SMLM_IMAGE_MINOR_VERSION + 1);
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD,
	    "waits in operation 98, 0.250 s more\n"));
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD,
	    "it ended by the fault number 2"));
	change(&s, 0, SMLM_SNAPSHOT_ENGINE_SIZE,
	    SMLM_SNAPSHOT_ENGINE_FORMAT_OFFSET, SMLM_SNAPSHOT_FORMAT + 1);
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_OF_ANOTHER_FORMAT, ""));
	/* So is one whose first record has another size, and so no checksum here. */
	memset(s.bytes + 8, 0x11, WHOLE - 8);
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_OF_ANOTHER_FORMAT, ""));

	/* A fault that another end has followed is counted. */
	sample(unit, &s);
	change(&s, ENDED, SMLM_SNAPSHOT_PROCESS_SIZE,
	    SMLM_SNAPSHOT_PROCESS_FAULTS_OFFSET, 1);
	SMLM_CHECK(unit, says(s.bytes, WHOLE, SNAPSHOT_TOLD,
	    "    1 process of this place ended by a fault\n"
	    "    the last process here came to its end\n"));
}

/*
 * An image whose every place is built in at the one before: a place shows so many
 * calls and no more.  And two images of one code: both are named.
 */
static void
test_images(smlm_unit_t *unit)
{
	enum { PLACES = 1000, HEAD = 5, WORDS = HEAD + 6 * PLACES + 1 };
	snapshot_image_t images[2] = { smlm_fuzz_snapshot_image(),
	    smlm_fuzz_snapshot_image() };
	uint8_t *debug = smlm_unit_alloc(4 * WORDS + 1);
	const uint32_t head[HEAD] = { 1, PLACES, 1, 0, PLACES - 1 };
	size_t length;
	sample_t s;
	char *text;
	FILE *to;

	memset(debug, 0, 4 * WORDS);
	for (size_t i = 0; i < HEAD; i++)
		smlm_snapshot_put_le(debug + 4 * i, head[i], 4);
	for (size_t i = 0; i < PLACES; i++) {
		smlm_snapshot_put_le(debug + 4 * (HEAD + 6 * i + 1),
		    SMLM_IMAGE_DEBUG_SOURCE_PROGRAM, 4);
		smlm_snapshot_put_le(debug + 4 * (HEAD + 6 * i + 5), i, 4);
	}
	smlm_snapshot_put_le(debug + 4 * (WORDS - 1), 1, 4);
	debug[4 * WORDS] = 'x';
	SMLM_CHECK(unit, source_map_read(&images[0].source.lines, debug,
	    4 * WORDS + 1));
	sample(unit, &s);
	to = open_memstream(&text, &length);
	SMLM_CHECK_EQ(unit, snapshot_text(to, s.bytes, WHOLE, images, 2),
	    SNAPSHOT_TOLD);
	fclose(to);
	SMLM_CHECK(unit, length < 6000 && strstr(text,
	    "    called from more places than are shown\n") != NULL);
	SMLM_CHECK(unit, strstr(text, "  runs app\\x1b.img\n  or app\\x1b.img, "
	    "which has the same code; the lines are those of the first\n") !=
	    NULL);
	free(text);
	free(debug);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_text),
	SMLM_UNIT_CASE(test_damage),
	SMLM_UNIT_CASE(test_left_out),
	SMLM_UNIT_CASE(test_unknown),
	SMLM_UNIT_CASE(test_images),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
