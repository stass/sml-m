/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Which of several boards is meant (board_ask.h). */

#define	_XOPEN_SOURCE	700

#include <errno.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

#include "board_ask.h"

/* How long a signal can wait to be seen. */
#define	LOOK_MS		100

/* What a line of an answer says. */
#define	ANSWER_EMPTY	0
#define	ANSWER_WRONG	SIZE_MAX

/* What ends the reading of a line. */
typedef enum reading {
	READING_LINE,
	READING_NO_MORE,	/* the input's end, or the person's interrupt */
	READING_LEFT,		/* the watch said no */
} reading_t;

/*
 * Reads a line into text, without its end; of one that is longer than the room,
 * its first bytes.
 */
static reading_t
read_line(int from, char *text, size_t room, size_t *length,
    int (*interrupted)(void), board_watch_t *watch, void *watched)
{
	struct pollfd p = { .fd = from, .events = POLLIN };
	ssize_t count;
	int ready;
	char c;

	*length = 0;
	for (;;) {
		if (interrupted())
			return (READING_NO_MORE);
		ready = poll(&p, 1, LOOK_MS);
		if (ready == 0 && !watch(watched))
			return (READING_LEFT);
		if (ready == 0 || (ready == -1 && errno == EINTR))
			continue;
		count = read(from, &c, 1);
		if (count == -1 && (errno == EINTR || errno == EAGAIN))
			continue;
		if (count <= 0)
			return (READING_NO_MORE);
		if (c == '\n')
			return (READING_LINE);
		if (*length < room)
			text[(*length)++] = c;
	}
}

/* The number that the line is, of 1 to most, or what else it says. */
static size_t
answer_of(const char *text, size_t length, size_t most)
{
	size_t at = 0, number = 0;

	while (length > 0 && (text[length - 1] == ' ' ||
	    text[length - 1] == '\t'))
		length--;
	while (at < length && (text[at] == ' ' || text[at] == '\t'))
		at++;
	if (at == length)
		return (ANSWER_EMPTY);
	for (; at < length; at++) {
		if (text[at] < '0' || text[at] > '9')
			return (ANSWER_WRONG);
		number = number * 10 + (size_t)(text[at] - '0');
		if (number > most)
			return (ANSWER_WRONG);
	}
	return (number == 0 ? ANSWER_WRONG : number);
}

int
board_ask(int from, FILE *to, const board_outcome_t *o,
    int (*interrupted)(void), board_watch_t *watch, void *watched)
{
	char line[64];
	size_t length, answer;
	reading_t reading;

	if (!isatty(from) || !isatty(fileno(to)))
		return (BOARD_NOBODY_ASKED);
	(void)tcflush(from, TCIFLUSH);
	fprintf(to, "%zu boards found:\n", o->board_count);
	board_say_boards(to, o, true, false);
	fputs("Which one? Type its number, or only Return to change none: ", to);
	for (;;) {
		(void)fflush(to);
		reading = read_line(from, line, sizeof(line), &length,
		    interrupted, watch, watched);
		if (reading != READING_LINE) {
			/* The words that follow begin a line of their own. */
			fputc('\n', to);
			return (reading == READING_LEFT ? BOARD_LEFT_MEANWHILE :
			    BOARD_NONE_CHOSEN);
		}
		answer = answer_of(line, length, o->board_count);
		if (answer == ANSWER_EMPTY)
			return (BOARD_NONE_CHOSEN);
		if (answer != ANSWER_WRONG)
			return ((int)answer - 1);
		fprintf(to, "Type a number from 1 to %zu, or only Return to "
		    "change none: ", o->board_count);
	}
}
