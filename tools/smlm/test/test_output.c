/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Words on a stream that takes nothing for a while (output.h), over a pipe. */

#define	_XOPEN_SOURCE	700

#include <fcntl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "output.h"
#include "unit.h"

enum {
	/* More than any system's pipe holds. */
	WORDS_BYTES = 400000,
	/* The ask of the stand-in below with which it does its part. */
	ASK = 3,
};

/*
 * The other side of the pipe, which does its part whenever output_write() asks whether
 * the person interrupted: nothing at first, and then it reads all that is there.
 */
typedef struct reader {
	int	from;
	int	asks;
	int	wakes_at;	/* after so many asks; never with 0 */
	int	interrupts_at;	/* the same */
	bool	leaves;		/* it closes the pipe in place of reading */
	size_t	got;
	bool	wrong;		/* another byte than was written */
} reader_t;

static reader_t	reader;
static char	text[WORDS_BYTES];

static void
read_all(void)
{
	char bytes[4096];
	ssize_t count;

	while ((count = read(reader.from, bytes, sizeof(bytes))) > 0) {
		reader.wrong = reader.wrong || reader.got + (size_t)count >
		    sizeof(text) || memcmp(bytes, text + reader.got,
		    (size_t)count) != 0;
		reader.got += (size_t)count;
	}
}

static int
asked(void)
{
	reader.asks++;
	if (reader.wakes_at != 0 && reader.asks >= reader.wakes_at &&
	    reader.from != -1) {
		if (reader.leaves) {
			(void)close(reader.from);
			reader.from = -1;
		} else {
			read_all();
		}
	}
	return (reader.interrupts_at != 0 && reader.asks >= reader.interrupts_at);
}

/*
 * Lays the pipe out, full of the text's first bytes, *filled of them; the side to write
 * to, or -1.
 */
static int
lay(size_t *filled)
{
	int ends[2];
	ssize_t wrote;

	for (size_t i = 0; i < sizeof(text); i++)
		text[i] = (char)('a' + i % 23);
	(void)signal(SIGPIPE, SIG_IGN);
	if (pipe(ends) == -1 || fcntl(ends[0], F_SETFL, O_NONBLOCK) == -1)
		return (-1);
	reader = (reader_t){ .from = ends[0] };
	*filled = 0;
	if (fcntl(ends[1], F_SETFL, O_NONBLOCK) == -1)
		return (-1);
	while ((wrote = write(ends[1], text + *filled, 512)) > 0)
		*filled += (size_t)wrote;
	return (fcntl(ends[1], F_SETFL, 0) == -1 ? -1 : ends[1]);
}

static void
clear(int to)
{
	(void)close(to);
	if (reader.from != -1)
		(void)close(reader.from);
}

/*
 * The writer waits for a reader that is behind, drops nothing, and has the time of its
 * wait left out of the clock.
 */
static void
test_waits(smlm_unit_t *unit)
{
	output_t output = { 0 };
	size_t filled;
	const int to = lay(&filled);
	const int64_t began = output_now_ms(&output);

	SMLM_CHECK(unit, to != -1);
	reader.wakes_at = ASK;
	output_write(&output, to, text + filled, sizeof(text) - filled, asked);
	read_all();
	SMLM_CHECK(unit, reader.got == sizeof(text) && !reader.wrong);
	SMLM_CHECK(unit, output.held_ms >= 100);
	SMLM_CHECK(unit, output_now_ms(&output) - began < 100);
	clear(to);
}

/* An interrupt ends the wait, and what the stream takes at once is still written. */
static void
test_interrupted(smlm_unit_t *unit)
{
	output_t output = { 0 };
	size_t filled;
	const int to = lay(&filled);

	SMLM_CHECK(unit, to != -1);
	reader.interrupts_at = ASK;
	output_write(&output, to, text + filled, 1000, asked);
	SMLM_CHECK_EQ(unit, reader.asks, ASK);
	read_all();
	SMLM_CHECK(unit, reader.got == filled && !reader.wrong);
	output_write(&output, to, text + filled, 1000, asked);
	read_all();
	SMLM_CHECK(unit, reader.got == filled + 1000 && !reader.wrong);
	clear(to);
}

/* Nobody reads any more: the words are dropped, and nothing waits. */
static void
test_reader_leaves(smlm_unit_t *unit)
{
	output_t output = { 0 };
	size_t filled;
	const int to = lay(&filled);

	SMLM_CHECK(unit, to != -1);
	reader.leaves = true;
	reader.wakes_at = ASK;
	output_write(&output, to, text, sizeof(text), asked);
	SMLM_CHECK(unit, reader.asks <= ASK + 1);
	output_write(&output, to, text, 1, asked);
	clear(to);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_waits),
	SMLM_UNIT_CASE(test_interrupted),
	SMLM_UNIT_CASE(test_reader_leaves),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
