/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * fuzz_serial_board_seeds DIR: writes the seed corpus of fuzz_serial_board to
 * DIR: the port of a board that is loaded, stopped, refuses a frame, waits after
 * the watchdog and runs a program that stops, of the watch, and of one that is no
 * board.
 */

#include <stdio.h>
#include <string.h>

#include "fuzz_serial_board.h"
#include "smlm_slot.h"

/*
 * Lines with a check of zeros, which the target makes right.  A silence before each
 * opening line has smlm read it apart from what it dropped.
 */
#define	OPENING		"|\nloader 00000000 00000007 request 00000002 0.1 A board\n"
#define	WATCHED		"loader 00000000 00000000 watchdog 00000002 0.1 A board\n"
#define	EXPECTS(offset)	"expects 00000000 00000007 " offset "\n"
#define	RESULT		"\nresult 00000000 00000007 00000002 0.1 A board\n"
#define	IDENTITY	"\nsmlmicro 00000002 0.1 A board\n"
/* The digest of the target's image. */
#define	PRESENT								\
	"present "							\
	"7a12e561363385e9dfeeab326368731c030ed4b374e7f5897ac819159d2884c5\n"
#define	LOADED		OPENING EXPECTS("00000000") EXPECTS("00000180")	\
	EXPECTS("00000190")

/* The same of the watch, whose loader says a number of its own. */
#define	BUTTON		"|\nloader 00000000 0badcafe button 00000002 0.1 "		\
			SMLM_SLOT_RAM_BOARD "\n"
#define	WATCH_EXPECTS(offset)	"expects 00000000 0badcafe " offset "\n"
#define	WATCH_LOADED	WATCH_EXPECTS("00000000") WATCH_EXPECTS("00000180")	\
	WATCH_EXPECTS("00000190")
#define	WATCH_RESULT	"\nresult 00000000 0badcafe 00000002 0.1 "		\
			SMLM_SLOT_RAM_BOARD "\n"

/* A program that speaks, in a report behind its app's line, and between two. */
#define	SPEAKS								\
	"text 00000000 0000000000000000 00000000 =a \\\\ \\n\\x1b\n"		\
	"count 00000000 0000000000000001\n"

/* A character of two bytes, one that is not seen, a loss, and another start. */
#define	SPEAKS_ON							\
	"text 00000000 0000000000000005 00000001 +\\xc3\\xa9 "		\
	"\\xe2\\x80\\xae\\x00\n"						\
	"text 00000000 0000000000000002 00000000 =\n"

/* Writes the text, in which | is a silence. */
static int
write_seed(const char *dir, const char *name, int flags, const char *text)
{
	char path[1024];
	FILE *file;
	int bad;

	if (snprintf(path, sizeof(path), "%s/%s", dir, name) >=
	    (int)sizeof(path) || (file = fopen(path, "wb")) == NULL)
		return (1);
	bad = fputc(flags | SMLM_FUZZ_SERIAL_BOARD_REPAIR, file) == EOF;
	for (; *text != '\0'; text++)
		bad |= fputc(*text == '|' ? '\0' : *text, file) == EOF;
	return (fclose(file) != 0 || bad);
}

int
main(int argc, char **argv)
{
	int bad = 0;

	if (argc != 2) {
		fprintf(stderr, "usage: fuzz_serial_board_seeds DIR\n");
		return (2);
	}
	bad |= write_seed(argv[1], "run", 0, IDENTITY "none\nend\n" LOADED
	    RESULT PRESENT "app running 00011140\nend\n");
	bad |= write_seed(argv[1], "stay", SMLM_FUZZ_SERIAL_BOARD_STAY,
	    IDENTITY "none\nend\n" LOADED RESULT PRESENT "app running 00011140\nend\n"
	    IDENTITY PRESENT "app stopped 00011140\nend\n");
	bad |= write_seed(argv[1], "speaks", SMLM_FUZZ_SERIAL_BOARD_STAY,
	    IDENTITY SPEAKS "none\nend\n" LOADED RESULT PRESENT
	    "app running 00011140\n" SPEAKS
	    "process 00000000 00000000 live 00000000 00000000\nend\n" SPEAKS
	    SPEAKS_ON);
	bad |= write_seed(argv[1], "radio", SMLM_FUZZ_SERIAL_BOARD_RADIO,
	    IDENTITY "none\nsilent\nend\n" LOADED RESULT PRESENT
	    "app running 00011140\nsilent\nend\n" IDENTITY PRESENT
	    "app running 00011140\nstarted 3f2a 00000000\nadvertises\nend\n");
	bad |= write_seed(argv[1], "stop", SMLM_FUZZ_SERIAL_BOARD_STOP,
	    IDENTITY "foreign\nend\n" OPENING RESULT "none\nend\n");
	bad |= write_seed(argv[1], "refused", 0, IDENTITY OPENING
	    "refuses 00000000 00000007 memory\n" LOADED);
	bad |= write_seed(argv[1], "watchdog", 0, "\n" WATCHED LOADED WATCHED);
	bad |= write_seed(argv[1], "watch", SMLM_FUZZ_SERIAL_BOARD_WATCH |
	    SMLM_FUZZ_SERIAL_BOARD_STAY | SMLM_FUZZ_SERIAL_BOARD_RADIO,
	    BUTTON BUTTON WATCH_LOADED WATCH_RESULT PRESENT
	    "app running 00011140\nstarted 3f2a 00000000\nconnected\nend\n" BUTTON);
	bad |= write_seed(argv[1], "watch_stop", SMLM_FUZZ_SERIAL_BOARD_WATCH |
	    SMLM_FUZZ_SERIAL_BOARD_STOP, BUTTON BUTTON WATCH_RESULT "none\nend\n");
	bad |= write_seed(argv[1], "other", SMLM_FUZZ_SERIAL_BOARD_LOST,
	    "uart:~$ help\n");
	return (bad);
}
