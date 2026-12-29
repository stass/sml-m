/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What smlm hears from a board on a serial port, fuzzed (fuzz_serial_board.h). */

#define	_XOPEN_SOURCE	700

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "fuzz_serial_board.h"
#include "line_checks.h"
#include "shown_words.h"

#define REQUIRE(cond) do {						\
	if (!(cond)) {							\
		fprintf(stderr, "fuzz_serial_board: not so: %s\n",	\
		    #cond);						\
		abort();						\
	}								\
} while (0)

/* The longest that a command may take, in milliseconds. */
#define	LONGEST_MS	900000

/* More than smlm's longest words take, in bytes. */
#define	WORDS_ROOM	8192

/*
 * The computer: size bytes at bytes, of which the first given were taken, and
 * what the port gave of them, without the silences, in said.
 */
typedef struct port_input {
	const uint8_t	*bytes;
	size_t		 size;
	size_t		 given;
	uint8_t		*said;
	size_t		 said_count;
	bool		 lost_after;
	bool		 is_lost;
	int64_t		 now;
	bool		 wrote;
	bool		 is_watch;
	watch_end_t	 helper_end;
} port_input_t;

static const serial_bridge_t	bridge = { .capacity = 4096 };

/* Whether a line that begins so has been given whole, behind a newline. */
static bool
was_given(const port_input_t *in, const char *begins)
{
	const size_t length = strlen(begins);
	const uint8_t *at = in->said;
	const uint8_t *const end = in->said + in->said_count;

	while ((at = memchr(at, '\n', (size_t)(end - at))) != NULL) {
		at++;
		if ((size_t)(end - at) > length &&
		    memcmp(at, begins, length) == 0 &&
		    memchr(at, '\n', (size_t)(end - at)) != NULL)
			return (true);
	}
	return (false);
}

static bool
list_devices(void *context, usb_devices_t *out)
{
	(void)context;
	out->count = 0;
	return (true);
}

static bool
list_ports(void *context, serial_ports_t *out)
{
	const port_input_t *const in = context;

	out->count = in->is_lost || in->is_watch ? 0 : 1;
	out->items[0] = (serial_port_t){ .attachment = 1, .bridge = &bridge,
	    .path_untrusted = "/dev/port" };
	return (true);
}

static int
open_port(void *context, const serial_port_t *port, board_port_t *out)
{
	(void)context;
	(void)port;
	*out = (board_port_t){ .error = 0 };
	return (3);
}

static int
read_port(void *context, int port, uint8_t *bytes, size_t room, int wait_ms)
{
	port_input_t *const in = context;
	size_t count = 0;

	REQUIRE(port == 3 && wait_ms >= 0);
	REQUIRE(in->now < LONGEST_MS);
	/* This port kept nothing from before it was opened. */
	if (wait_ms == 0)
		return (0);
	while (count < room && in->given < in->size &&
	    in->bytes[in->given] != 0)
		bytes[count++] = in->bytes[in->given++];
	if (count != 0) {
		memcpy(in->said + in->said_count, bytes, count);
		in->said_count += count;
		in->now++;
		return ((int)count);
	}
	if (in->given < in->size) {
		in->given++;
	} else if (in->lost_after) {
		in->is_lost = true;
		return (BOARD_CONSOLE_LOST);
	}
	in->now += wait_ms;
	return (0);
}

static bool
write_port(void *context, int port, const uint8_t *bytes, size_t count)
{
	port_input_t *const in = context;

	REQUIRE(port == 3 && count > 0 && bytes[count - 1] == '\n');
	REQUIRE(was_given(in, "smlmicro ") || was_given(in, "loader ") ||
	    was_given(in, "result "));
	in->wrote = true;
	return (true);
}

static void
close_port(void *context, int port)
{
	(void)context;
	REQUIRE(port == 3);
}

static int
open_watch(void *context)
{
	(void)context;
	return (3);
}

static watch_end_t
watch_end(void *context)
{
	const port_input_t *const in = context;

	return (in->helper_end);
}

static uint32_t
draw(void *context)
{
	(void)context;
	return (SMLM_FUZZ_SERIAL_BOARD_NUMBER);
}

static int64_t
now_ms(void *context)
{
	const port_input_t *const in = context;

	return (in->now);
}

static void
sleep_ms(void *context, int ms)
{
	port_input_t *const in = context;

	in->now += ms;
}

static bool
interrupted(void *context)
{
	(void)context;
	return (false);
}

static bool
is_read(void *context)
{
	(void)context;
	return (true);
}

/* A file for words, in memory: no input waits for a file system. */
static FILE *
words_open(void)
{
	return (fmemopen(NULL, WORDS_ROOM, "w+"));
}

/*
 * Words of a person's terminal are whole and hold nothing that it obeys.  Returns their
 * lines.
 */
static size_t
check_words(FILE *f)
{
	char words[WORDS_ROOM];
	size_t count;

	REQUIRE(fflush(f) == 0 && !ferror(f));
	rewind(f);
	count = fread(words, 1, sizeof(words), f);
	count = strnlen(words, count);
	REQUIRE(words_are_shown(words, count));
	fclose(f);
	return (words_lines(words, count));
}

static void
found(void *context, const smlm_slot_identity_t *identity, bool failed)
{
	FILE *const f = words_open();

	(void)context;
	REQUIRE(f != NULL);
	board_say_found(f, identity, failed);
	(void)check_words(f);
}

static void
runs(void *context, const board_program_t *program)
{
	const port_input_t *const in = context;
	FILE *const f = words_open();

	REQUIRE(f != NULL && was_given(in, "result "));
	board_say_running(f, program);
	(void)check_words(f);
}

/*
 * A text is of the command's own start, and is one line, with one more for a loss and
 * one for another start.
 */
static void
says(void *context, const board_program_t *program, const smlm_slot_said_t *said,
    text_news_t news)
{
	const port_input_t *const in = context;
	const bool text = said->kind == SMLM_SLOT_LINE_KIND_TEXT;
	FILE *const f = words_open();

	REQUIRE(f != NULL && in->wrote && was_given(in, "result ") &&
	    was_given(in, "present "));
	board_say_said(f, program, said, news);
	REQUIRE(check_words(f) == (size_t)text + news.again + (news.lost != 0));
}

static void
fares(void *context, const board_program_t *program,
    const smlm_slot_report_t *was, const smlm_slot_report_t *report)
{
	(void)context;
	(void)program;
	(void)was;
	(void)report;
}

static void
radio(void *context, const board_program_t *program,
    const smlm_slot_radio_t *heard, bool ended)
{
	FILE *const f = words_open();

	(void)context;
	REQUIRE(f != NULL && program->bluetooth.asks);
	bluetooth_say(f, &program->bluetooth, heard, ended);
	(void)check_words(f);
}

static void
ended(void *context, const board_outcome_t *outcome)
{
	FILE *const f = words_open();

	(void)context;
	REQUIRE(f != NULL);
	board_say(f, outcome, "0.1");
	(void)check_words(f);
}

/* No other command has a board here. */
static int
hold(void *context, const char *place)
{
	(void)context;
	(void)place;
	return (0);
}

static void
keep(void *context, const char *place)
{
	(void)context;
	(void)place;
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	static const uint8_t image[SMLM_FUZZ_SERIAL_BOARD_IMAGE];
	static const project_t project = { .file_untrusted = "a.toml" };
	const uint8_t flags = size == 0 ? 0 : data[0];
	const board_program_t program = { .image = image,
	    .size = sizeof(image), .project = (flags &
	    SMLM_FUZZ_SERIAL_BOARD_STAY) != 0 ? &project : NULL,
	    .bluetooth = { .asks = (flags & SMLM_FUZZ_SERIAL_BOARD_RADIO) != 0,
	    .name_untrusted = "A \x1b[2J lamp" },
	    .faults = { .heap = { .usual_bytes = 88480, .least_bytes = 8192,
	    .sharing = 1, .processes = 1 } } };
	board_outcome_t *const outcome = malloc(sizeof(*outcome));
	uint8_t *const bytes = malloc(size + 1);
	uint8_t *const said = malloc(size + 1);
	port_input_t in = { .bytes = bytes, .size = size == 0 ? 0 : size - 1,
	    .said = said };
	const board_host_t host = { .context = &in, .directory = "/nonexistent",
	    .list = list_devices, .hold = hold, .keep = keep,
	    .ports = list_ports, .open_port = open_port,
	    .read_port = read_port, .write_port = write_port,
	    .close_port = close_port, .open_watch = open_watch,
	    .watch_end = watch_end, .draw = draw, .now_ms = now_ms,
	    .sleep_ms = sleep_ms, .interrupted = interrupted,
	    .is_read = is_read, .found = found, .runs = runs,
	    .says = says, .fares = fares,
	    .radio = radio, .ended = ended };

	REQUIRE(outcome != NULL && bytes != NULL && said != NULL);
	if (size > 1)
		memcpy(bytes, data + 1, in.size);
	if ((flags & SMLM_FUZZ_SERIAL_BOARD_REPAIR) != 0)
		repair_checked_lines(bytes, in.size);
	/* Nothing but its console's end ends the stay. */
	in.lost_after = (flags & (SMLM_FUZZ_SERIAL_BOARD_LOST |
	    SMLM_FUZZ_SERIAL_BOARD_STAY)) != 0;
	in.is_watch = (flags & SMLM_FUZZ_SERIAL_BOARD_WATCH) != 0;
	/* Any status that the helper may end with, by the input's length. */
	in.helper_end = size % 6 == 0 ? WATCH_END_FAILED :
	    (watch_end_t)(WATCH_END_REFUSED + size % 6 - 1);
	board_write_slot(&host, (flags & SMLM_FUZZ_SERIAL_BOARD_STOP) != 0 ?
	    NULL : &program, in.is_watch ? "bangle" : NULL, outcome);
	if (outcome->end == BOARD_RUNS || outcome->end == BOARD_CLEARED)
		REQUIRE(in.wrote && was_given(&in, "result "));
	free(said);
	free(bytes);
	free(outcome);
	return (0);
}
