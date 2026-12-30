/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * smlm run and smlm stop on a board that is loaded over its serial port, against
 * the firmware's own load mode behind two wires that lose, damage, cut and echo
 * (serial_desk.h).  Whatever the wires do, a command that says that the program
 * runs left the image whole in the slot, one that says that there is none left
 * none, and any other left the earlier program, the new one or none.
 */

#define	_XOPEN_SOURCE	700

#include <dirent.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "board_lines.h"
#include "fuzz_serial_board.h"
#include "heap_image.h"
#include "line_checks.h"
#include "loader_line.h"
#include "serial_desk.h"
#include "unit.h"

enum {
	SMALL = 1000,
	KB_10 = 10007,		/* no multiple of the write block */
	KB_100 = 100003,
	RANDOM_LOADS = 3000,
};

#define	FOUND	"Found: Some board, rev 2 running SMLMicro 0.1.0.\n"
#define	RUNS	"Running. It starts by itself whenever the board has power.\n"
#define	UNKNOWN	"What the board holds is not known until it reports: run "	\
		"this again.\n"

static uint8_t	image[BOARD_CAPACITY + 1];
static uint8_t	earlier[700];
static char	words[2048];

static void
lay(void)
{
	if (earlier[0] == 0) {
		for (size_t i = 0; i < sizeof(image); i++)
			image[i] = (uint8_t)(i * 31 + i / 256);
		for (size_t i = 0; i < sizeof(earlier); i++)
			earlier[i] = (uint8_t)(i * 17 + 5);
	}
	desk_lay(earlier, sizeof(earlier));
}

static board_end_t
run(size_t size)
{
	return (desk_command(image, size, NULL, words, sizeof(words)));
}

static board_end_t
stop(void)
{
	return (desk_command(NULL, 0, NULL, words, sizeof(words)));
}

static bool
says(const char *text)
{
	if (strcmp(words, text) == 0)
		return (true);
	fprintf(stderr, "said: %s", words);
	return (false);
}

/* Whether the slot is as the end of a load of size bytes says. */
static bool
ended_right(board_end_t end, size_t size)
{
	if (desk.board.broken != NULL)
		return (false);
	if (end == BOARD_RUNS)
		return (desk_holds(image, size));
	return (desk_holds(image, size) || desk_holds(NULL, 0) ||
	    desk_holds(earlier, sizeof(earlier)));
}

/* ---- the good way ----------------------------------------------------------- */

static void
test_load(smlm_unit_t *unit)
{
	static const size_t sizes[] = { 1, SMLM_SLOT_DATA_BYTES, SMALL, KB_10,
	    KB_100, BOARD_CAPACITY };

	for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
		lay();
		SMLM_CHECK_EQ(unit, run(sizes[i]), BOARD_RUNS);
		SMLM_CHECK(unit, ended_right(BOARD_RUNS, sizes[i]));
		SMLM_CHECK(unit, strcmp(desk.said, FOUND) == 0);
		SMLM_CHECK(unit, says(RUNS));
		SMLM_CHECK_EQ(unit, desk.loads, 1);
		SMLM_CHECK_EQ(unit, desk.tools, 0);
		SMLM_CHECK_EQ(unit, desk.astray, 0);
		printf("%zu bytes: %.2f s from the command to its end\n",
		    sizes[i], (double)(desk.now - 1000000) / 1e6);
		desk_clear();
	}
}

static void
test_stop(smlm_unit_t *unit)
{
	lay();
	SMLM_CHECK_EQ(unit, stop(), BOARD_CLEARED);
	SMLM_CHECK(unit, desk_holds(NULL, 0) && desk.board.broken == NULL);
	SMLM_CHECK(unit, says("Stopped. The board has no program and starts none "
	    "at power on.\n"));
	SMLM_CHECK_EQ(unit, stop(), BOARD_CLEARED);
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK(unit, ended_right(BOARD_RUNS, SMALL));
	desk_clear();
}

/* ---- finding the board --------------------------------------------------------- */

/* A port that does not say who the board is gets no byte. */
static void
test_silent_ports(smlm_unit_t *unit)
{
	lay();
	desk.ports[0] = DESK_SILENT;
	(void)run(SMALL);
	SMLM_CHECK_EQ(unit, desk.wrote[0], 0);
	desk.port_count = 2;
	desk.ports[1] = DESK_TEXT;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_NONE);
	SMLM_CHECK_EQ(unit, desk.wrote[0], 0);
	SMLM_CHECK_EQ(unit, desk.wrote[1], 0);
	SMLM_CHECK(unit, says("No board found.\n"
	    "The serial port /dev/cu.port0 is there, and nothing on it says "
	    "SMLMicro.\n"
	    "The serial port /dev/cu.port1 is there, and nothing on it says "
	    "SMLMicro.\n"
	    "Unplug the board, plug it in and run this again. If a serial "
	    "terminal is open, close it first. A new board needs SMLMicro "
	    "installed before its first program.\n"));
	SMLM_CHECK_EQ(unit, desk.tools, 0);
	desk_clear();
}

/* What a bridge kept from before its port was opened says nothing of now. */
static void
test_kept_words(smlm_unit_t *unit)
{
	lay();
	desk.ports[0] = DESK_KEPT;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_NONE);
	SMLM_CHECK_EQ(unit, desk.wrote[0], 0);
	/* Nor when it is read only after others had their turn. */
	desk.port_count = 4;
	desk.ports[0] = desk.ports[1] = desk.ports[2] = DESK_SILENT;
	desk.ports[3] = DESK_KEPT;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_NONE);
	SMLM_CHECK_EQ(unit, desk.wrote[3], 0);
	desk_clear();
}

static void
test_closed_ports(smlm_unit_t *unit)
{
	lay();
	desk.port_count = 3;
	desk.ports[0] = DESK_HELD;
	desk.ports[1] = DESK_FORBIDDEN;
	desk.ports[2] = DESK_RATELESS;
	SMLM_CHECK_EQ(unit, stop(), BOARD_NONE);
	SMLM_CHECK(unit, says("No board found.\n"
	    "The serial port /dev/cu.port0 is in use by another program, such as "
	    "a serial terminal. Close that program and run this again.\n"
	    "The serial port /dev/cu.port1 is open to the group dialout alone, "
	    "and your account is not in it. Add it, log in again and run this "
	    "again.\n"
	    "The serial port /dev/cu.port2 does not take 1000000 baud, the rate "
	    "of the board's console. Unplug the board, plug it in and run this "
	    "again. If the port says the same, this computer cannot use a board "
	    "on it.\n"));

	/* The board on the port beside it is found all the same. */
	lay();
	desk.port_count = 2;
	desk.ports[0] = DESK_RATELESS;
	desk.ports[1] = DESK_BOARD;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	desk_clear();
}

static void
test_board_count(smlm_unit_t *unit)
{
	/* None. */
	lay();
	desk.port_count = 0;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_NONE);
	SMLM_CHECK(unit, says("No board found. Plug one in with a cable that "
	    "carries data. If it does not run SMLMicro yet, hold BOOTSEL while "
	    "you plug it in. An nRF52840 Dongle whose light pulses red is in "
	    "its own loader: unplug it and plug it in.\n"));

	desk.port_count = 1;
	desk.rp2040s = 1;

	/* An RP2040 beside a port without a board is gone on with. */
	desk.ports[0] = DESK_SILENT;
	SMLM_CHECK_EQ(unit, stop(), BOARD_NO_PICOTOOL);
	SMLM_CHECK_EQ(unit, desk.tools, 1);
	SMLM_CHECK_EQ(unit, desk.wrote[0], 0);

	/* A board beside a silent port is loaded. */
	desk.rp2040s = 0;
	desk.port_count = 2;
	desk.ports[0] = DESK_BOARD;
	desk.ports[1] = DESK_SILENT;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK_EQ(unit, desk.wrote[1], 0);
	desk_clear();
}

#define	ON_PORT(number)							\
	"  /dev/cu.port" number ": Some board, rev 2 running SMLMicro 0.1.0\n"

/* A board beside others, each way: the chosen one alone gets a byte. */
static void
test_several(smlm_unit_t *unit)
{
	lay();
	desk.port_count = 3;
	desk.ports[0] = DESK_ANOTHER;
	desk.ports[1] = DESK_BOARD;
	desk.ports[2] = DESK_HELD;
	desk.rp2040s = 1;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_SEVERAL);
	SMLM_CHECK(unit, says("3 boards found:\n"
	    "  USB place 3-0: a board that did not say what it runs\n"
	    ON_PORT("0") ON_PORT("1")
	    "Name the one you mean: --board and a part of its name, its port "
	    "or its USB place. Nothing was written.\n"));
	SMLM_CHECK_EQ(unit, desk.wrote[0] + desk.wrote[1] + desk.wrote[2], 0);
	SMLM_CHECK_EQ(unit, desk.tools, 0);

	desk.which = "SOME board";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_NOT_FIT);
	SMLM_CHECK(unit, says("2 boards fit \"SOME board\":\n"
	    ON_PORT("0") ON_PORT("1")
	    "Name one by more of its name, its port or its USB place. "
	    "Nothing was written.\n"));

	/* The port that is named may be one that did not open. */
	desk.which = "cu.port2";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_NOT_FIT);
	SMLM_CHECK(unit, says("No board fits \"cu.port2\".\n"
	    "The serial port /dev/cu.port2 is in use by another program, such as "
	    "a serial terminal. Close that program and run this again.\n"
	    "Nothing was written.\n"));

	desk.which = "/dev/cu.port1";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	desk.which = NULL;
	desk.answer = 2;
	SMLM_CHECK_EQ(unit, stop(), BOARD_CLEARED);
	SMLM_CHECK_EQ(unit, desk.wrote[0] + desk.wrote[2], 0);

	/* The RP2040 among them goes its own way. */
	desk.answer = 0;
	desk.wrote[1] = 0;
	SMLM_CHECK_EQ(unit, stop(), BOARD_NO_PICOTOOL);
	SMLM_CHECK_EQ(unit, desk.wrote[1], 0);
	desk_clear();
}

/* A port whose board another command has is not opened, and is told of. */
static void
test_taken(smlm_unit_t *unit)
{
	lay();
	desk.port_count = 2;
	desk.ports[0] = DESK_BOARD;
	desk.ports[1] = DESK_ANOTHER;
	desk.taken = "0-1.1";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_SEVERAL);
	SMLM_CHECK(unit, says("1 board found:\n" ON_PORT("0")
	    "Another command is using this board, which is left alone:\n"
	    "  /dev/cu.port1: a board\n"
	    "To reach it, end the command that is using it with Ctrl-C, and run "
	    "this again.\n"
	    "Name the one you mean: --board and a part of its name, its port "
	    "or its USB place. Nothing was written.\n"));
	SMLM_CHECK_EQ(unit, desk.opens, 1);

	desk.which = "/dev/cu.port1";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_IN_USE);
	SMLM_CHECK(unit, says("Another command is using the board, such as an smlm "
	    "run in another window:\n  /dev/cu.port1: a board\n"
	    "End it with Ctrl-C or wait for it, and run this again. Nothing was "
	    "written.\n"));
	SMLM_CHECK_EQ(unit, desk.opens, 1);

	/* The one that is named is opened, and no other. */
	desk.which = "cu.port0";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	desk.taken = NULL;
	desk.opens = 0;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK_EQ(unit, desk.opens, 1);
	SMLM_CHECK_EQ(unit, desk.wrote[1], 0);
	desk_clear();

	/* One command at a time looks for a watch, whatever else is held. */
	desk_lay_watch(NULL, 0, 0);
	desk.taken = BOARD_PLACE_OF_WATCH;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_IN_USE);
	SMLM_CHECK(unit, says("Another command is using a watch, such as an smlm "
	    "run in another window, and only one at a time can. End it with Ctrl-C "
	    "or wait for it, and run this again. Nothing was written.\n"));
	SMLM_CHECK(unit, desk.wrote[0] == 0 && desk.given_up_at == 0);
	desk_clear();
}

/* A port that leaves is found again at its place, beside one of its kind. */
static void
test_leaves_beside_another(smlm_unit_t *unit)
{
	lay();
	desk.leaves = true;
	desk.port_count = 2;
	desk.ports[0] = DESK_ANOTHER;
	desk.ports[1] = DESK_BOARD;
	desk.which = "0-1.1";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK_EQ(unit, desk.wrote[0], 0);
	SMLM_CHECK_EQ(unit, desk.returns, 2);
	desk_clear();

	/* Nothing goes to what is there once the boards were exchanged. */
	lay();
	desk.leaves = desk.exchanged = true;
	desk.port_count = 2;
	desk.ports[1] = DESK_ANOTHER;
	desk.answer = 0;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_CHANGED);
	SMLM_CHECK_EQ(unit, desk.wrote[0] + desk.wrote[1], 0);
	desk_clear();

	/* At another place it is not the board, however alone. */
	lay();
	desk.leaves = desk.moved = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_PORT_LOST);
	SMLM_CHECK(unit, desk_holds(earlier, sizeof(earlier)));
	desk_clear();

	/* Nor is one there whose loader has another name. */
	lay();
	desk.leaves = true;
	desk.board.port.identity = "smlmicro 00000002 0.1.0 Other board\n";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_OTHER_NAME);
	SMLM_CHECK(unit, desk_holds(earlier, sizeof(earlier)));
	desk_clear();
}

/* The bytes of a request, with the newline before it. */
static int
request_bytes(void)
{
	const smlm_loader_line_t line = { .kind = SMLM_SLOT_LOADER_LINE_REQUEST,
	    .number = 1 };
	uint8_t bytes[SMLM_SLOT_FRAME_LINE_BYTES];

	return (1 + (int)smlm_loader_line_write(&line, bytes, sizeof(bytes)));
}

/* The board on port 0 is heard as this one, and its loader says who it is. */
static void
lay_misheard(const char *identity, const char *which)
{
	lay();
	desk.identity = identity;
	desk.which = which;
	desk.port_count = 2;
	desk.ports[1] = DESK_SILENT;
}

/*
 * What the person chose by a name is changed only where the loader's line, which
 * has a check, has that name; the line heard before can be damaged.
 */
static void
test_misheard_name(smlm_unit_t *unit)
{
	static const char other[] = "smlmicro 00000002 0.1.0 Other board\n";
	static const char cut[] = "smlmicro 00000002 0.1.0 Som board, rev 2\n";
	static const char *const fitting[] = { "BOARD, rev", "cu.port0", "0-1.0",
	    NULL };

	/* The request alone went out, and nothing that changes the slot. */
	for (int stops = 0; stops < 2; stops++) {
		lay_misheard(other, "other");
		SMLM_CHECK_EQ(unit, stops ? stop() : run(SMALL),
		    BOARD_OTHER_NAME);
		SMLM_CHECK_EQ(unit, desk.wrote[0], request_bytes());
		SMLM_CHECK(unit, desk_holds(earlier, sizeof(earlier)));
		SMLM_CHECK(unit, says("The board's loader says that it is Some board, "
		    "rev 2, and that is not the name that it was chosen by. "
		    "Nothing was written. Run this again.\n"
		    "If the board's earlier program does not run, unplug the board "
		    "and plug it in.\n"));
		desk_clear();
	}

	/* A person at a terminal chose by the whole name in the list. */
	for (int lost = 0; lost < 2; lost++) {
		lay_misheard(lost ? cut : other, NULL);
		desk.ports[1] = DESK_ANOTHER;
		desk.answer = 0;
		SMLM_CHECK_EQ(unit, run(SMALL), BOARD_OTHER_NAME);
		SMLM_CHECK_EQ(unit, desk.wrote[0], request_bytes());
		SMLM_CHECK(unit, desk_holds(earlier, sizeof(earlier)));
		desk_clear();
	}

	/* A lost letter refuses no board that was named, or is the only one. */
	for (size_t i = 0; i < sizeof(fitting) / sizeof(fitting[0]); i++) {
		lay_misheard(cut, fitting[i]);
		SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
		SMLM_CHECK(unit, ended_right(BOARD_RUNS, SMALL));
		desk_clear();
	}

	/* A port that leaves can bring another board that the name fits as well. */
	lay();
	desk.leaves = true;
	desk.which = "board";
	desk.board.port.identity = other;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_OTHER_NAME);
	SMLM_CHECK(unit, desk_holds(earlier, sizeof(earlier)));
	desk_clear();
}

/* Refused before a byte is sent, with the earlier program running on. */
static void
test_unfit(smlm_unit_t *unit)
{
	lay();
	SMLM_CHECK_EQ(unit, run(BOARD_CAPACITY + 1), BOARD_TOO_LARGE);
	SMLM_CHECK(unit, says("The program has 262145 bytes, and this board holds "
	    "at most 262144. Nothing was written.\n"));
	desk.identity = "smlmicro 00000009 0.9 A \x1b[31mboard\n";
	desk.to_host.count = 0;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_NONE);
	desk.identity = "smlmicro 00000009 0.9 A board\n";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_OTHER_FORMAT);
	SMLM_CHECK(unit, says("The board runs SMLMicro 0.9 and this smlm builds "
	    "for 0.2. Install SMLMicro 0.2 on the board as you did the first "
	    "time, or use smlm 0.9.\n"));
	SMLM_CHECK_EQ(unit, desk.wrote[0], 0);

	/* The loader's own line says it, where the first one was damaged. */
	desk.identity = NULL;
	desk.board.port.identity = "smlmicro 00000009 0.9 A board\n";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_OTHER_FORMAT);
	SMLM_CHECK_EQ(unit, desk.loads, 1);
	SMLM_CHECK(unit, desk_holds(earlier, sizeof(earlier)));
	desk_clear();
}

/* ---- wires that fail --------------------------------------------------------------- */

/*
 * One run of bytes lost on either wire, from each byte on in turn, costs a try
 * and not the load.
 */
static void
test_cut_everywhere(smlm_unit_t *unit)
{
	static const size_t lost[] = { 1, 40 };
	size_t loads = 0;

	for (int host = 0; host < 2; host++)
		for (size_t n = 0; n < sizeof(lost) / sizeof(lost[0]); n++)
			for (size_t at = 0;; at++) {
				desk_wire_t *const wire = host ? &desk.to_host :
				    &desk.to_board;
				board_end_t end;

				lay();
				wire->lose_at = at;
				wire->lose_count = lost[n];
				end = run(SMALL);
				SMLM_CHECK_EQ(unit, end, BOARD_RUNS);
				SMLM_CHECK(unit, ended_right(end, SMALL));
				desk_clear();
				loads++;
				if (wire->carried <= at)
					break;
			}
	printf("%zu loads with a cut, each ended with the program\n", loads);
}

/* A reset by hand, a loss of power and the cable, at each byte in turn. */
static void
test_events_everywhere(smlm_unit_t *unit)
{
	static const desk_event_t events[] = { DESK_RESET, DESK_POWER,
	    DESK_UNPLUG };
	size_t loads = 0;

	for (size_t e = 0; e < sizeof(events) / sizeof(events[0]); e++)
		for (size_t at = 0;; at++) {
			board_end_t end;

			lay();
			desk.event = events[e];
			desk.event_at = at;
			end = run(SMALL);
			SMLM_CHECK(unit, ended_right(end, SMALL));
			/* With the last byte of the result, it is done. */
			if (desk.happened && events[e] == DESK_UNPLUG)
				SMLM_CHECK(unit, end == BOARD_PORT_LOST ||
				    end == BOARD_NONE || (end == BOARD_RUNS &&
				    desk.to_host.count == 0));
			else
				SMLM_CHECK_EQ(unit, end, BOARD_RUNS);
			desk_clear();
			loads++;
			if (!desk.happened)
				break;
		}
	printf("%zu loads with a reset, a loss of power or no cable\n", loads);
}

/* Each operation on the memory in turn fails, half done. */
static void
test_memory_fails(smlm_unit_t *unit)
{
	for (uint32_t at = 1;; at++) {
		lay();
		desk.board.fail_at = at;
		desk.board.fails = BOARD_HALF;
		SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
		SMLM_CHECK(unit, ended_right(BOARD_RUNS, SMALL));
		desk_clear();
		if (!desk.board.failed)
			break;
	}

	/* From the first on, or from the header's write on, they all fail. */
	lay();
	desk.board.fail_at = 1;
	desk.board.fails = BOARD_NOTHING;
	desk.board.keeps_failing = true;
	SMLM_CHECK_EQ(unit, stop(), BOARD_WRITE_FAILED);
	SMLM_CHECK(unit, says("The board could not write its memory. The write did "
	    "not finish. The program may still start at power on. Run smlm stop "
	    "again.\n"));
	desk_clear();
	lay();
	desk.board.fail_at = 5;
	desk.board.fails = BOARD_NOTHING;
	desk.board.keeps_failing = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_WRITE_FAILED);
	SMLM_CHECK(unit, says("The board could not write its memory. The write did "
	    "not finish. " UNKNOWN));
	SMLM_CHECK(unit, desk_holds(NULL, 0));
	desk_clear();
}

/*
 * Bytes lost and damaged at random, up to a rate at which many a load fails.
 * Every end is right, and with few losses every load is done.  A report's lines
 * but the first have no check, so a damaged one can say that the board holds
 * something else, or is of another format; none can say that a program runs or
 * is gone.
 */
static void
test_random_losses(smlm_unit_t *unit)
{
	static const uint32_t rates[] = { 20, 100, 500, 2000 };

	for (size_t r = 0; r < sizeof(rates) / sizeof(rates[0]); r++) {
		size_t done = 0;

		for (uint32_t i = 0; i < RANDOM_LOADS / 4; i++) {
			const size_t size = 1 + i * 37 % 5000;
			board_end_t end;

			lay();
			desk.random = 1 + i * 2654435761u;
			desk.loss = rates[r];
			end = i % 5 == 4 ? stop() : run(size);
			SMLM_CHECK(unit, end == BOARD_CLEARED ?
			    desk_holds(NULL, 0) : ended_right(end, size));
			SMLM_CHECK(unit, desk.board.broken == NULL);
			if (end == BOARD_RUNS || end == BOARD_CLEARED)
				done++;
			else
				SMLM_CHECK(unit, end == BOARD_NO_ANSWER ||
				    end == BOARD_WRITE_FAILED ||
				    end == BOARD_SILENT ||
				    end == BOARD_OTHER_PROGRAM ||
				    end == BOARD_OTHER_FORMAT ||
				    end == BOARD_NONE);
			desk_clear();
		}
		printf("%u of a million bytes lost: %zu of %d commands done, the "
		    "others said so\n", rates[r], done, RANDOM_LOADS / 4);
		SMLM_CHECK(unit, r != 0 || done == RANDOM_LOADS / 4);
	}
}

/* The board's lines come back to it, or smlm's to smlm. */
static void
test_echo(smlm_unit_t *unit)
{
	static const desk_echo_t echoes[] = { DESK_ECHO_BOARD, DESK_ECHO_SMLM };

	for (size_t i = 0; i < sizeof(echoes) / sizeof(echoes[0]); i++) {
		lay();
		desk.echo = echoes[i];
		SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
		SMLM_CHECK(unit, ended_right(BOARD_RUNS, SMALL));
		SMLM_CHECK_EQ(unit, desk.loads, 1);
		SMLM_CHECK_EQ(unit, stop(), BOARD_CLEARED);
		desk_clear();
	}
}

/*
 * What a command that ended amid a frame left in the board's reader does not
 * take the next command's request with it.
 */
static void
test_half_a_line(smlm_unit_t *unit)
{
	static const char half[] = "data 1234";
	int port;
	board_port_t opened;
	serial_ports_t ports;

	lay();
	SMLM_CHECK(unit, desk_host.ports(NULL, &ports));
	port = desk_host.open_port(NULL, &ports.items[0], &opened);
	desk_host.keep(NULL, ports.items[0].place);
	desk_host.sleep_ms(NULL, 100);
	(void)desk_host.read_port(NULL, port, (uint8_t *)words, 1, 100);
	SMLM_CHECK(unit, desk_host.write_port(NULL, port, (const uint8_t *)half,
	    sizeof(half) - 1));
	desk_host.close_port(NULL, port);
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK(unit, desk.board.headers == 1);
	/* The first request was heard: no time went by for another. */
	SMLM_CHECK(unit, desk.now < 1000000 + 2500000);
	desk_clear();
}

/* ---- a program that lies ------------------------------------------------------------ */

/* Writes the line with its check behind what is there. */
static void
forge(char *text, size_t room, smlm_loader_line_t line)
{
	const size_t used = strlen(text);
	const size_t length = smlm_loader_line_write(&line,
	    (uint8_t *)text + used, room - used - 1);

	text[used + length] = '\0';
}

/* Whole lines of a loader of another command, right checks and all. */
static void
test_forged_lines(smlm_unit_t *unit)
{
	static char text[1024];
	smlm_loader_line_t line = { .kind = SMLM_SLOT_LOADER_LINE_OPENING,
	    .number = 0x11111111, .brought_by = SMLM_SLOT_BROUGHT_BY_REQUEST };

	SMLM_CHECK(unit, smlm_loader_line_name_board(&line, BOARD_IDENTITY));
	text[0] = '\0';
	forge(text, sizeof(text), line);
	for (uint32_t offset = 0; offset <= SMALL; offset += 384)
		forge(text, sizeof(text), (smlm_loader_line_t){
		    .kind = SMLM_SLOT_LOADER_LINE_EXPECTS,
		    .number = 0x11111111, .offset = offset });
	forge(text, sizeof(text), (smlm_loader_line_t){
	    .kind = SMLM_SLOT_LOADER_LINE_REFUSES, .number = 0x11111111,
	    .rule = SMLM_SLOT_REFUSAL_MEMORY });
	lay();
	desk.prints = text;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK_EQ(unit, desk.astray, 0);
	SMLM_CHECK(unit, ended_right(BOARD_RUNS, SMALL));
	desk_clear();
}

/* A report by the program that there is none stops nothing. */
static void
test_forged_report(smlm_unit_t *unit)
{
	lay();
	desk.prints = "\n" BOARD_IDENTITY "none\nend\n";
	SMLM_CHECK_EQ(unit, stop(), BOARD_CLEARED);
	SMLM_CHECK(unit, desk_holds(NULL, 0));
	desk_clear();
}

/*
 * A program that speaks, in the report and at once behind it: the program is loaded
 * once and runs, and a line of its text, here one of a report's, says nothing.
 */
static void
test_program_speaks(smlm_unit_t *unit)
{
	char report[] = "app running 00000000\n"
	    "text 00000000 0000000000000000 00000000 =none\\nend\n"
	    "text 00000000 0000000000000001 00000000 +app damaged\n"
	    "count 00000000 0000000000000002\n";
	char behind[] = "text 00000000 0000000000000002 00000000 =none\n"
	    "count 00000000 0000000000000009\n";

	repair_checked_lines((uint8_t *)report, strlen(report));
	repair_checked_lines((uint8_t *)behind, strlen(behind));
	lay();
	desk.app = report;
	desk.prints = behind;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK_EQ(unit, desk.loads, 1);
	SMLM_CHECK(unit, ended_right(BOARD_RUNS, SMALL));
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK_EQ(unit, stop(), BOARD_CLEARED);
	desk_clear();
}

/* ---- a board that fails -------------------------------------------------------------- */

/* The program hangs the firmware as it starts: it is not loaded again. */
static void
test_failing_program(smlm_unit_t *unit)
{
	lay();
	SMLM_CHECK_EQ(unit, stop(), BOARD_CLEARED);
	desk.fails = true;
	desk.loads = 0;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_BACK_IN_LOADER);
	SMLM_CHECK_EQ(unit, desk.loads, 2);
	SMLM_CHECK(unit, says("The program was written, and SMLMicro itself failed "
	    "when the board started: please report it. The board started again "
	    "by itself and did not start the program. To try it again, type the "
	    "same command again.\n"));
	/* The board that waits is found, and stopped or loaded as usual. */
	SMLM_CHECK_EQ(unit, stop(), BOARD_CLEARED);
	SMLM_CHECK(unit, strcmp(desk.said, "Found: Some board, rev 2 with "
	    "SMLMicro 0.1.0, which failed there and started again without a "
	    "program: please report it.\n") == 0);
	desk_clear();

	/* The same with the first tries lost. */
	for (size_t lost = 10; lost < 90; lost += 25) {
		lay();
		desk.board.slot[0] = 0;		/* no program to hang on yet */
		desk.fails = true;
		desk.to_board.lose_at = 0;
		desk.to_board.lose_count = lost;
		SMLM_CHECK_EQ(unit, run(SMALL), BOARD_BACK_IN_LOADER);
		desk_clear();
	}
}

/* An RP2040 that is unplugged amid its write, beside a silent port. */
static void
test_unplugged_words(smlm_unit_t *unit)
{
	const board_outcome_t outcome = { .end = BOARD_GONE,
	    .changed = true, .port_count = 1 };
	FILE *const f = fmemopen(NULL, sizeof(words), "w+");

	SMLM_CHECK(unit, f != NULL);
	board_say(f, &outcome, "0.2");
	rewind(f);
	words[fread(words, 1, sizeof(words) - 1, f)] = '\0';
	fclose(f);
	SMLM_CHECK(unit, says("The board was unplugged, or did not come back to its "
	    "socket. " UNKNOWN));
}

static void
test_no_answer(smlm_unit_t *unit)
{
	lay();
	desk.deaf = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_NO_ANSWER);
	SMLM_CHECK(unit, says("The board does not answer. Unplug it, plug it in "
	    "and run this again. If that does not help, install SMLMicro on it "
	    "again. Nothing was written.\n"
	    "If the board's earlier program does not run, unplug the board and "
	    "plug it in.\n"));
	SMLM_CHECK(unit, desk_holds(earlier, sizeof(earlier)));
	desk_clear();
}

static void
test_cable_words(smlm_unit_t *unit)
{
	lay();
	desk.event = DESK_UNPLUG;
	desk.event_at = 2000;
	SMLM_CHECK_EQ(unit, run(KB_10), BOARD_PORT_LOST);
	SMLM_CHECK(unit, says("The connection to the board was lost. Check the "
	    "cable, plug the board in and run this again. " UNKNOWN));
	SMLM_CHECK(unit, desk_holds(NULL, 0));
	desk_clear();
}

/* At any time: nothing is sent after it. */
static void
test_interrupted(smlm_unit_t *unit)
{
	for (int64_t at = 1000000;; at += 7000) {
		lay();
		desk.interrupt_at = at;
		if (run(SMALL) == BOARD_RUNS)
			break;
		SMLM_CHECK_EQ(unit, desk.outcome.end, BOARD_INTERRUPTED);
		SMLM_CHECK(unit, !desk.sent_late);
		SMLM_CHECK(unit, desk.outcome.changed ||
		    desk_holds(earlier, sizeof(earlier)));
		desk_clear();
	}
	desk_clear();
}

/* ---- while a project's program runs ----------------------------------------------------- */

static const project_t	project = { .file_untrusted = "blink.toml",
	.name_untrusted = "blink" };

static void
test_stay(smlm_unit_t *unit)
{
	/* The cable comes out for good. */
	lay();
	desk.event = DESK_UNPLUG;
	desk.event_at = 4500;
	SMLM_CHECK_EQ(unit, desk_command(image, SMALL, &project, words,
	    sizeof(words)), BOARD_UNPLUGGED);
	SMLM_CHECK(unit, says("The board was unplugged. The program starts again "
	    "when the board has power.\n"));
	SMLM_CHECK(unit, desk_holds(image, SMALL));
	desk_clear();

	/* It comes back at once, and then the person ends the command. */
	lay();
	desk.event = DESK_UNPLUG;
	desk.event_at = 4500;
	desk.back_at = 1000000;
	desk.interrupt_at = 1000000 + 20000000;
	SMLM_CHECK_EQ(unit, desk_command(image, SMALL, &project, words,
	    sizeof(words)), BOARD_LEFT);
	SMLM_CHECK(unit, says("\nThe program runs on. To stop it: smlm stop\n"));
	SMLM_CHECK(unit, desk.happened && !desk.sent_late);
	desk_clear();

	/* The firmware fails under the program, and its watchdog brings the loader. */
	lay();
	desk.event = DESK_HANG;
	desk.event_at = 4500;
	SMLM_CHECK_EQ(unit, desk_command(image, SMALL, &project, words,
	    sizeof(words)), BOARD_FELL_BACK);
	SMLM_CHECK(unit, says("SMLMicro itself failed on the board: please report "
	    "it. The board started again by itself and did not start the "
	    "program. To start it, type the same command again.\n"));
	desk_clear();
}

/* ---- the radio of a program that asks for it ---------------------------------------------- */

#define	NOT_STARTED	"The board's radio did not start, so no phone finds "	\
		"the board. The board gives no reason. Unplug it, plug it in "	\
		"and run this again.\n"
#define	NOT_SAID	"The board has not said what became of its radio.\n"
#define	FINDS		"A phone finds the board as \"Color lamp\".\n"
#define	ADVERTISES	"started 3f2a 00000000\nadvertises\n"
#define	STOPPED		"app stopped 00000000\nprocess 00000000 00000000 stopped "	\
		"00000000 00000000\nreturned\n"

static const char *const	starts[] = { "silent\n",
	"started 3f2a 00000000\noutstanding\n", ADVERTISES, NULL };
static const char *const	never[] = { "silent\n", NULL };

/* A desk whose board says these of its radio, for a program that asks for it. */
static void
lay_radio(const char *const radio[], bool leaves)
{
	lay();
	desk.radio = radio;
	desk.leaves = leaves;
	desk.bluetooth = (bluetooth_image_t){ .asks = true,
	    .name_untrusted = "Color lamp" };
}

/* Whether the last words, behind those of the command's end, are these. */
static bool
says_last(const char *text)
{
	if (strcmp(desk.last, text) == 0)
		return (true);
	fprintf(stderr, "said last: %s", desk.last);
	return (false);
}

static void
test_radio_of_image(smlm_unit_t *unit)
{
	static const char *const mute[] = { "started 3f2a 00000000\n", NULL };
	static const struct {
		const char *const	*radio;
		const char		*last;
	} radios[] = {
		{ starts, FINDS },
		{ never, NOT_STARTED },
		{ mute, "The board's radio started, but the board does not "
		    "advertise, so no phone finds it. Unplug it, plug it in and "
		    "run this again.\n" },
		{ NULL, NOT_SAID },
	};

	for (int i = 0; i < 8; i++) {
		lay_radio(radios[i / 2].radio, i % 2 != 0);
		SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
		SMLM_CHECK(unit, says(RUNS) && says_last(radios[i / 2].last));
		/* The whole command, of which the wait for the radio is 7 s. */
		SMLM_CHECK(unit, desk.now < 1000000 + 15 * 1000000);
		desk_clear();
	}
	/* A program that asks for no radio. */
	lay_radio(starts, true);
	desk.bluetooth.asks = false;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK(unit, says(RUNS) && says_last(""));
	desk_clear();
}

/*
 * What the radio costs a command, by the desk's clock and the openings of the
 * port: nothing where the program asks for none, whatever the board says of its
 * own, and the end is known no later where it asks.
 */
static void
test_radio_costs(smlm_unit_t *unit)
{
	static const size_t sizes[] = { 268, 664, 964, 1884 };
	int64_t began, over_at;
	int opens;

	for (int i = 0; i < 8; i++) {
		lay_radio(starts, i % 2 != 0);
		desk.bluetooth.asks = false;
		began = desk.now;
		SMLM_CHECK_EQ(unit, run(sizes[i / 2]), BOARD_RUNS);
		SMLM_CHECK_EQ(unit, desk.now, desk.over_at);
		over_at = desk.over_at;
		opens = desk.opens;
		/* Each reset of a port that leaves with its board is an opening. */
		SMLM_CHECK_EQ(unit, opens, i % 2 != 0 ? 3 : 1);
		printf("%zu bytes: %.2f s, %d openings", sizes[i / 2],
		    (double)(over_at - began) / 1000000, opens);
		desk_clear();

		lay_radio(starts, i % 2 != 0);
		SMLM_CHECK_EQ(unit, run(sizes[i / 2]), BOARD_RUNS);
		SMLM_CHECK_EQ(unit, desk.over_at, over_at);
		printf("; with a radio %.2f s, %d openings\n",
		    (double)(desk.now - began) / 1000000, desk.opens);
		desk_clear();
	}
}

/*
 * A program that ended before the radio started, on a board that serves on; and
 * what the board's next start says of it changes nothing of how it ended.
 */
static void
test_radio_of_ended(smlm_unit_t *unit)
{
	static const char *const connects[] = { "silent\n",
	    "started 3f2a 00000000\nconnected\noutstanding\n", NULL };

	for (int i = 0; i < 4; i++) {
		lay_radio(connects, i / 2 != 0);
		desk.app = STOPPED;
		desk.bluetooth.name_untrusted[0] = '\0';
		SMLM_CHECK_EQ(unit, desk_command(image, SMALL, i % 2 != 0 ?
		    &project : NULL, words, sizeof(words)),
		    BOARD_PROGRAM_ENDED);
		SMLM_CHECK(unit, says("The program came to its end. The board is "
		    "ready.\n"));
		SMLM_CHECK(unit, says_last("A phone is still connected to the "
		    "board, whose name is \"SMLMicro-3F2A\", and what it writes "
		    "reaches no program.\nThe radio has not yet taken the last "
		    "change of what the board advertises.\n"));
		desk_clear();
	}
	lay_radio(starts, false);
	desk.app = STOPPED;
	desk.app_later = "app running 00000000\n";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_PROGRAM_ENDED);
	SMLM_CHECK(unit, says("The program came to its end. The board is "
	    "ready.\n") && says_last(FINDS));
	desk_clear();
}

/* How often the text stands in what the desk's person was told. */
static int
times_said(const char *text)
{
	const char *at = desk.said;
	int count = 0;

	while ((at = strstr(at, text)) != NULL) {
		at += strlen(text);
		count++;
	}
	return (count);
}

/*
 * A program that runs and is stayed with: one word of its radio, and a fault that
 * was told before it is not told again.
 */
static void
test_radio_while_running(smlm_unit_t *unit)
{
	for (int i = 0; i < 4; i++) {
		lay_radio(i / 2 == 0 ? starts : never, i % 2 != 0);
		desk.app = "app running 00000000\n"
		    "process 00000000 00000000 live 00000001 00000001\n"
		    "faulted divide_by_zero 00000010\n";
		desk.interrupt_at = 30 * 1000000;
		SMLM_CHECK_EQ(unit, desk_command(image, SMALL, &project, words,
		    sizeof(words)), BOARD_LEFT);
		SMLM_CHECK(unit, says("\nThe program runs on. To stop it: smlm "
		    "stop\n") && says_last(""));
		SMLM_CHECK_EQ(unit, times_said("DivideByZero"), 1);
		SMLM_CHECK_EQ(unit, times_said(FINDS), i / 2 == 0);
		SMLM_CHECK_EQ(unit, times_said(NOT_STARTED), i / 2 != 0);
		desk_clear();
	}
}

/*
 * Nothing is said of a board that gave less while the program runs, and a figure of no
 * load is not believed.
 */
static void
test_given_heap(smlm_unit_t *unit)
{
	static const shared_heap_t heap = { .usual_bytes = 88480,
	    .least_bytes = 8192, .sharing = 1, .processes = 1 };

	lay_radio(starts, false);
	desk.heap = heap;
	desk.app = "app running 00011140\n";
	desk.interrupt_at = 30 * 1000000;
	SMLM_CHECK_EQ(unit, desk_command(image, SMALL, &project, words,
	    sizeof(words)), BOARD_LEFT);
	SMLM_CHECK_EQ(unit, times_said("68 KB"), 0);
	desk_clear();

	lay_radio(starts, false);
	desk.heap = heap;
	desk.app = "app running 00011142\n";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_SILENT);
	desk_clear();

	/* The look at the radio reads on by itself. */
	lay_radio(starts, false);
	desk.heap = heap;
	desk.app = "app running 00011140\n";
	desk.app_later = "app running 00011142\n";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK(unit, says_last(NOT_SAID));
	desk_clear();
}

/* A program that ends while its radio is waited for: that is said first. */
static void
test_radio_of_ending(smlm_unit_t *unit)
{
	for (int leaves = 0; leaves < 2; leaves++) {
		lay_radio(starts, leaves != 0);
		desk.app = "app running 00000000\n";
		desk.app_later = STOPPED;
		SMLM_CHECK_EQ(unit, desk_command(image, SMALL, &project, words,
		    sizeof(words)), BOARD_PROGRAM_ENDED);
		SMLM_CHECK_EQ(unit, times_said("A phone"), 0);
		SMLM_CHECK(unit, says_last("A phone still finds the board as "
		    "\"Color lamp\", and what it writes reaches no program.\n"));
		desk_clear();
	}
}

/* The person ends the command, or reads no more, while it waits for the radio. */
static void
test_radio_interrupted(smlm_unit_t *unit)
{
	int64_t ran;

	lay_radio(never, true);
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	ran = desk.now;
	desk_clear();
	for (int reads = 0; reads < 2; reads++) {
		lay_radio(never, true);
		*(reads ? &desk.interrupt_at : &desk.unread_at) =
		    ran - 2 * 1000000;
		SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
		SMLM_CHECK(unit, desk.now < ran - 2 * 1000000 + 200000);
		SMLM_CHECK(unit, says(RUNS) && says_last(""));
		desk_clear();
	}
}

/*
 * Each byte in turn is lost on the way of a board that says a change once, and
 * each is the last before the cable comes out for good: nothing false is said.
 */
static void
test_radio_cut(smlm_unit_t *unit)
{
	size_t finds = 0, unsaid = 0, total = 1;

	for (size_t at = 0; at < total; at++) {
		lay_radio(starts, true);
		desk.to_host.lose_at = at;
		desk.to_host.lose_count = 1;
		if (run(SMALL) == BOARD_RUNS) {
			SMLM_CHECK(unit, says_last(FINDS));
			finds++;
		}
		total = desk.to_host.carried;
		desk_clear();
	}
	SMLM_CHECK(unit, finds > total / 2);
	total = 1;
	for (size_t at = 0; at < total; at++) {
		lay_radio(never, at % 2 != 0);
		desk.event = DESK_UNPLUG;
		desk.event_at = at;
		/* In its last moments the report was the last there is. */
		if (run(SMALL) == BOARD_RUNS && desk.unplugged &&
		    desk.now - desk.happened_at > 200000) {
			SMLM_CHECK(unit, says_last(NOT_SAID));
			unsaid++;
		}
		total = desk.happened ? at + 2 : at;
		desk_clear();
	}
	SMLM_CHECK(unit, unsaid > 0);
}

/* ---- what the program says ------------------------------------------------ */

static project_class_t	speakers[] = {
	{ .slots = 1, .name_untrusted = "main" },
	{ .slots = 2, .name_untrusted = "worker" },
};
static const project_t	speaking = { .file_untrusted = "blink.toml",
	.name_untrusted = "blink", .classes = speakers, .class_count = 2 };

/* A desk whose program says so many texts, every_us apart. */
static void
lay_speaker(uint64_t count, int64_t every_us, bool leaves)
{
	static heap_image_t classes;

	lay();
	desk.leaves = leaves;
	desk.speech.count = count;
	desk.speech.every_us = every_us;
	desk.classes = heap_image_lay(&classes, 0, 0, (const heap_class_t[]){
	    { 1, 1024 }, { 2, 1024 } }, 2);
	heap_image_start(&classes, 0, 1);
	heap_image_start(&classes, 1, 2);
}

/* What the desk's person was told of the texts; next is the last start's. */
typedef struct account {
	int64_t		shown;
	int64_t		missing;
	int64_t		next;
	int		starts;
} account_t;

/* False where a text stands under another name or number than it was said with. */
static bool
account_of(account_t *a)
{
	int64_t number;
	char name[16];
	int ends;

	*a = (account_t){ .starts = 1 };
	for (const char *at = desk.said; *at != '\0'; at = strchr(at, '\n') + 1) {
		ends = 0;
		if (strncmp(at, "The program started again.\n", 27) == 0) {
			a->starts++;
			a->next = 0;
		} else if (sscanf(at, "%" SCNd64 " line%*[s] that the program said "
		    "are missing here.%n", &number, &ends) == 1 && ends != 0) {
			a->next += number;
			a->missing += number;
		} else if (strncmp(at, "1 line that the program said is missing "
		    "here.\n", 46) == 0) {
			a->next++;
			a->missing++;
		} else if (sscanf(at, "%15[^:]: line %" SCNd64, name,
		    &number) == 2) {
			if (number != a->next || strcmp(name, number % 2 == 0 ?
			    "main" : "worker 1") != 0)
				return (false);
			a->next = number + 1;
			a->shown++;
		}
	}
	return (true);
}

static board_end_t
listen_to_it(void)
{
	return (desk_command(image, SMALL, &speaking, words, sizeof(words)));
}

/*
 * Every text once, in its order and under its name, behind the word that the program
 * runs, whatever the command looks for meanwhile; and the person's end is no end of
 * the program.
 */
static void
test_texts(smlm_unit_t *unit)
{
	account_t a;

	for (int i = 0; i < 4; i++) {
		lay_speaker(40, 150000, i % 2 != 0);
		if (i / 2 != 0) {
			desk.radio = starts;
			desk.bluetooth = (bluetooth_image_t){ .asks = true };
		}
		desk.interrupt_at = 20 * 1000000;
		SMLM_CHECK_EQ(unit, listen_to_it(), BOARD_LEFT);
		SMLM_CHECK(unit, account_of(&a) && a.starts == 1);
		SMLM_CHECK_EQ(unit, a.shown, 40);
		SMLM_CHECK_EQ(unit, a.missing, 0);
		SMLM_CHECK(unit, strstr(desk.said, "running SMLMicro 0.1.0.\n"
		    "Running. It starts by itself whenever the board has power.\n"
		    "Ctrl-C ends this command and leaves the program running.\n"
		    "main: line 0\nworker 1: line 1\n") != NULL);
		SMLM_CHECK_EQ(unit, times_said("Running."), 1);
		SMLM_CHECK_EQ(unit, times_said("A phone finds"), i / 2);
		SMLM_CHECK(unit, says("\nThe program runs on. To stop it: smlm "
		    "stop\n"));
		desk_clear();
	}
	/* An image without a project: what came until it was seen to run. */
	lay_speaker(40, 10000, false);
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK(unit, strstr(desk.said, "Running. It starts by itself whenever "
	    "the board has power.\nprocess 0: line 0\n") != NULL);
	SMLM_CHECK(unit, says(""));
	desk_clear();
}

/*
 * The same program is there already and speaks while the first request goes astray: what
 * it says before this command's start is not this program's.
 */
static void
test_texts_of_earlier(smlm_unit_t *unit)
{
	account_t a;

	for (int leaves = 0; leaves < 2; leaves++) {
		lay_speaker(1000, 90000, leaves != 0);
		desk.interrupt_at = 9 * 1000000;
		SMLM_CHECK_EQ(unit, listen_to_it(), BOARD_LEFT);
		desk.interrupt_at = desk.now + 20 * 1000000;
		desk.to_board.lose_at = desk.to_board.carried + 4;
		desk.to_board.lose_count = 1;
		SMLM_CHECK_EQ(unit, listen_to_it(), BOARD_LEFT);
		SMLM_CHECK(unit, account_of(&a) && a.starts == 1);
		SMLM_CHECK_EQ(unit, a.missing, 0);
		SMLM_CHECK(unit, a.shown > 40);
		SMLM_CHECK(unit, desk_holds(image, SMALL));
		desk_clear();
	}
}

/*
 * A program that says more than its queue holds while nobody listens: the port is
 * opened anew for a radio that stays silent, and what is missing for that is said.
 */
static void
test_texts_lost(smlm_unit_t *unit)
{
	account_t a;

	/* A UART that drops a run of bytes in the middle of what is said. */
	for (size_t at = 0; at < 2000; at += 7) {
		lay_speaker(40, 150000, false);
		desk.interrupt_at = 15 * 1000000;
		desk.to_host.lose_at = 300 + at;
		desk.to_host.lose_count = 1 + at % 90;
		if (listen_to_it() == BOARD_LEFT) {
			SMLM_CHECK(unit, account_of(&a) && a.starts == 1);
			SMLM_CHECK_EQ(unit, a.shown + a.missing, 40);
			SMLM_CHECK(unit, a.missing < 12);
		}
		desk_clear();
	}
	lay_speaker(400, 40000, true);
	desk.radio = never;
	desk.bluetooth = (bluetooth_image_t){ .asks = true };
	desk.interrupt_at = 30 * 1000000;
	SMLM_CHECK_EQ(unit, listen_to_it(), BOARD_LEFT);
	SMLM_CHECK(unit, account_of(&a) && a.starts == 1);
	SMLM_CHECK_EQ(unit, a.shown + a.missing, 400);
	SMLM_CHECK_EQ(unit, times_said(NOT_STARTED), 1);
	desk_clear();
}

/*
 * A board that is reset, or loses power, at any byte of what it says: another start is
 * said, and no text is shown under a number that it did not have.
 */
static void
test_texts_after_reset(smlm_unit_t *unit)
{
	account_t a;
	int again = 0;

	for (size_t at = 0; at < 2400; at += 11) {
		lay_speaker(30, 200000, at % 2 != 0);
		desk.event = at % 3 != 0 ? DESK_RESET : DESK_POWER;
		desk.event_at = 2200 + at;
		desk.interrupt_at = 40 * 1000000;
		if (listen_to_it() == BOARD_LEFT) {
			SMLM_CHECK(unit, account_of(&a) && a.starts <= 2);
			SMLM_CHECK_EQ(unit, a.next, 30);
			again += a.starts == 2;
		}
		desk_clear();
	}
	SMLM_CHECK(unit, again > 100);
}

/*
 * A report that says that the program has ended ends the command, behind the texts that
 * it carries; and one that ended before smlm heard of it is not said to run.
 */
static void
test_texts_of_ended(smlm_unit_t *unit)
{
	account_t a;

	for (int later = 0; later < 2; later++) {
		lay_speaker(5, 1000, false);
		desk.radio = starts;		/* its change is the program's end */
		desk.app = later ? "app running 00000000\n" : STOPPED;
		desk.app_later = STOPPED;
		SMLM_CHECK_EQ(unit, listen_to_it(), BOARD_PROGRAM_ENDED);
		SMLM_CHECK(unit, account_of(&a) && a.starts == 1);
		SMLM_CHECK_EQ(unit, a.shown, later ? 5 : 1);
		SMLM_CHECK_EQ(unit, times_said("Running."), later);
		SMLM_CHECK(unit, says("The program came to its end. The board is "
		    "ready.\n"));
		desk_clear();
	}
}

/* ---- the reader ----------------------------------------------------------------------------- */

/* A stream that begins in the middle of a line, and lines past the room. */
static void
test_reader(smlm_unit_t *unit)
{
	static const char stream[] = "smlmicro 00000002 0.1 Half a line\n"
	    "smlmicro 00000002 0.1 A board\n";
	board_lines_t lines;
	board_said_t said;
	int taken = 0;

	board_lines_begin(&lines);
	for (size_t i = 0; i < sizeof(stream) - 1; i++)
		if (board_lines_take(&lines, (uint8_t)stream[i], &said)) {
			SMLM_CHECK(unit, said.names_board && said.kind == 0);
			SMLM_CHECK(unit, strcmp(said.identity.board.untrusted,
			    "A board") == 0);
			taken++;
		}
	SMLM_CHECK_EQ(unit, taken, 1);
	for (size_t i = 0; i < 1000; i++)
		SMLM_CHECK(unit, !board_lines_take(&lines, 'a', &said));
	for (size_t i = 0; i < 31; i++)
		SMLM_CHECK(unit, !board_lines_take(&lines,
		    (uint8_t)stream[34 + i % 30], &said));
}

static void
test_findings_replay(smlm_unit_t *unit)
{
	const struct dirent *entry;
	static uint8_t bytes[65536];
	char path[1024];
	size_t count;
	FILE *f;
	DIR *const d = opendir(SMLM_FUZZ_SERIAL_BOARD_FINDINGS);

	SMLM_CHECK(unit, d != NULL);
	while ((entry = readdir(d)) != NULL) {
		if (entry->d_name[0] == '.')
			continue;
		(void)snprintf(path, sizeof(path), "%s/%s",
		    SMLM_FUZZ_SERIAL_BOARD_FINDINGS, entry->d_name);
		f = fopen(path, "rb");
		SMLM_CHECK(unit, f != NULL);
		count = fread(bytes, 1, sizeof(bytes), f);
		(void)fclose(f);
		(void)LLVMFuzzerTestOneInput(bytes, count);
	}
	(void)closedir(d);
}

/* A board that is its own port, which goes at each reset and comes back. */
static void
test_port_leaves(smlm_unit_t *unit)
{
	static const desk_event_t events[] = { DESK_NOTHING, DESK_RESET,
	    DESK_POWER, DESK_HANG };
	size_t loads = 0, lost = 0;

	lay();
	desk.leaves = true;
	SMLM_CHECK_EQ(unit, run(KB_10), BOARD_RUNS);
	SMLM_CHECK(unit, ended_right(BOARD_RUNS, KB_10));
	SMLM_CHECK(unit, says(RUNS));
	SMLM_CHECK_EQ(unit, desk.loads, 1);
	SMLM_CHECK_EQ(unit, desk.returns, 2);
	SMLM_CHECK_EQ(unit, stop(), BOARD_CLEARED);
	SMLM_CHECK(unit, desk_holds(NULL, 0) && desk.board.broken == NULL);
	desk_clear();
	for (size_t e = 0; e < sizeof(events) / sizeof(events[0]); e++)
		for (size_t at = 0;; at += 7) {
			board_end_t end;

			lay();
			desk.leaves = true;
			desk.event = events[e];
			desk.event_at = at;
			end = run(SMALL);
			/* It may go before it was heard, and is then not there. */
			if (desk.wrote[0] == 0)
				SMLM_CHECK_EQ(unit, end, BOARD_NONE);
			/* Or before the request: any board can be there then. */
			else if (desk.loads == 0 && end == BOARD_PORT_LOST)
				lost++;
			else if (events[e] != DESK_HANG || end !=
			    BOARD_BACK_IN_LOADER)	/* the program's start */
				SMLM_CHECK_EQ(unit, end, BOARD_RUNS);
			SMLM_CHECK(unit, ended_right(end, SMALL));
			/* A board that hangs hears the frame that was on its way. */
			SMLM_CHECK(unit, desk.astray == 0 ||
			    events[e] == DESK_HANG);
			desk_clear();
			loads++;
			if (!desk.happened)
				break;
		}
	printf("%zu loads with a reset, a loss of power or a hang, %zu lost "
	    "before the request\n", loads, lost);
	SMLM_CHECK(unit, lost < loads / 20);

	/* A program that hangs the firmware is not loaded again. */
	lay();
	desk.leaves = true;
	SMLM_CHECK_EQ(unit, stop(), BOARD_CLEARED);
	desk.fails = true;
	desk.loads = 0;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_BACK_IN_LOADER);
	SMLM_CHECK_EQ(unit, desk.loads, 2);
	desk_clear();
}

/* What comes back is no board of ours, or nothing does. */
static void
test_port_returns_as_another(smlm_unit_t *unit)
{
	lay();
	desk.leaves = desk.swapped = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_NO_ANSWER);
	SMLM_CHECK(unit, desk.returns != 0);
	SMLM_CHECK_EQ(unit, desk.wrote_unheard, 0);
	SMLM_CHECK(unit, desk_holds(earlier, sizeof(earlier)));
	desk_clear();

	/* Another board of SMLMicro's says its name, and is asked nothing. */
	lay();
	desk.leaves = desk.renamed = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_OTHER_NAME);
	SMLM_CHECK_EQ(unit, desk.wrote_unheard, 0);
	desk_clear();

	lay();
	desk.leaves = true;
	desk.event = DESK_UNPLUG;
	desk.event_at = 400;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_PORT_LOST);
	SMLM_CHECK(unit, ended_right(BOARD_PORT_LOST, SMALL));
	desk_clear();
}

/* ---- the watch ----------------------------------------------------------------- */

#define	WATCH_FOUND	"Found: Bangle.js 2 running SMLMicro 0.1.0.\n"
#define	WATCH_RUNS	"Running. It runs until the watch restarts, which its "	\
			"button does, held for longer than the buzz.\n"
#define	WATCH_HOLD	"Run this again, and when it looks for the watch, hold "	\
			"its button for 3 seconds, until it buzzes, and let go.\n"
#define	WATCH_GONE	"The watch stopped answering. If it is only out of "	\
			"reach, what it runs goes on. If it restarted, it runs "	\
			"its own program again, and if nobody held its button, "	\
			"SMLMicro may have failed on it. " WATCH_HOLD

/*
 * A load and a stop of the watch: under the number that its loader says, without a
 * request, and with the button held before the command or while it looks.
 */
static void
test_watch_load(smlm_unit_t *unit)
{
	static const size_t sizes[] = { SMALL, KB_10, SMLM_SLOT_BANGLEJS2_CAPACITY };
	static const int presses[] = { 0, 30000 };
	board_end_t end;

	for (size_t i = 0; i < 6; i++) {
		lay();
		desk_clear();
		desk_lay_watch(NULL, 0, presses[i % 2]);
		end = run(sizes[i / 2]);
		SMLM_CHECK_EQ(unit, desk.astray, 0);
		SMLM_CHECK_EQ(unit, end, BOARD_RUNS);
		SMLM_CHECK(unit, says(WATCH_RUNS) &&
		    strcmp(desk.said, WATCH_FOUND) == 0);
		SMLM_CHECK(unit, desk_holds(image, sizes[i / 2]));
		SMLM_CHECK_EQ(unit, desk.drawn, 0);
		desk_clear();
	}
	desk_lay_watch(NULL, 0, 0);
	SMLM_CHECK_EQ(unit, stop(), BOARD_CLEARED);
	SMLM_CHECK(unit, says("Stopped. The watch runs its own program again.\n"));
	desk_clear();
}

/* It is looked for only by a part of its name that no attached board has. */
static void
test_watch_named(smlm_unit_t *unit)
{
	static const char *const others[] = { NULL, "", "bangles", "0-1.0",
	    "/dev/cu.port0", "tty" };

	for (size_t i = 0; i < sizeof(others) / sizeof(others[0]); i++) {
		desk_lay_watch(NULL, 0, 0);
		desk.which = others[i];
		SMLM_CHECK(unit, run(SMALL) != BOARD_RUNS);
		SMLM_CHECK(unit, desk.opens == 0 && desk.given_up_at == 0);
		desk_clear();
	}
	/* The attached board, whose name has the part as well. */
	lay();
	desk.identity = desk.board.port.identity =
	    "smlmicro 00000002 0.1.0 Bangle.js 2 alike\n";
	desk.which = "bangle";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK(unit, says(RUNS));
	desk_clear();
	/* Another watch of SMLMicro's than the one that was asked for. */
	desk_lay_watch(NULL, 0, 0);
	desk.identity = "smlmicro 00000002 0.1.0 Some watch\n";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_OTHER_NAME);
	SMLM_CHECK_EQ(unit, desk.wrote[0], 0);
	desk_clear();
}

/* Each way in which the watch is not reached, with nothing written. */
static void
test_watch_unreached(smlm_unit_t *unit)
{
	static const struct {
		watch_end_t	why;
		board_end_t	end;
		const char	*words;
	} ends[] = {
		{ WATCH_END_REFUSED, BOARD_WATCH_REFUSED,
		    "macOS does not let this program use Bluetooth. Allow it for the "
		    "application that runs your terminal, in System Settings under "
		    "Privacy & Security, Bluetooth, and run this again. Nothing was "
		    "written.\n" },
		{ WATCH_END_OFF, BOARD_WATCH_OFF,
		    "Bluetooth is switched off on this computer, or it has none. "
		    "Switch it on and run this again. Nothing was written.\n" },
		{ WATCH_END_SEVERAL, BOARD_WATCH_SEVERAL,
		    "More than one watch waits for a program, and smlm cannot tell "
		    "which is meant. Leave the others alone for 120 seconds, until "
		    "they wait no longer. Nothing was written. " WATCH_HOLD },
		{ WATCH_END_FAILED, BOARD_WATCH_FAILED,
		    "smlm-bluetooth, the program that reaches the watch, failed. "
		    "Nothing was written. " WATCH_HOLD },
	};

	for (size_t i = 0; i < sizeof(ends) / sizeof(ends[0]); i++) {
		desk_lay_watch(NULL, 0, 0);
		desk.helper_end = ends[i].why;
		SMLM_CHECK_EQ(unit, run(SMALL), ends[i].end);
		SMLM_CHECK(unit, says(ends[i].words) && desk.wrote[0] == 0);
		desk_clear();
	}
	/* Nobody holds the button. */
	desk_lay_watch(NULL, 0, -1);
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_WATCH_NONE);
	SMLM_CHECK(unit, says("No watch was found that waits for a program. "
	    "Nothing was written. " WATCH_HOLD));
	desk_clear();
	desk_lay_watch(NULL, 0, 0);
	desk.no_helper = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_WATCH_NO_HELPER);
	SMLM_CHECK(unit, strstr(words, " Nothing was written.\n") != NULL);
	desk_clear();
	/* The person ends the search. */
	desk_lay_watch(NULL, 0, -1);
	desk.interrupt_at = desk.now + 10000000;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_INTERRUPTED);
	SMLM_CHECK(unit, says("Interrupted. Nothing was written.\n"));
	desk_clear();
}

/*
 * The link ends, or the watch restarts, at every step of a load.  A link that ends
 * costs another try alone; a restart ends the load start, and the command, unless
 * the whole program had come.
 */
static void
test_watch_cut_everywhere(smlm_unit_t *unit)
{
	board_end_t end;
	int gone = 0;

	for (size_t at = 0; at < 2600; at += 7) {
		desk_lay_watch(NULL, 0, 0);
		desk.event = DESK_UNPLUG;
		desk.event_at = at;
		SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
		SMLM_CHECK(unit, desk_holds(image, SMALL) && desk.astray == 0);
		desk_clear();
		desk_lay_watch(NULL, 0, 0);
		desk.event = DESK_POWER;
		desk.event_at = at;
		end = run(SMALL);
		SMLM_CHECK(unit, end == BOARD_RUNS || end == BOARD_WATCH_GONE);
		if (end == BOARD_WATCH_GONE) {
			gone++;
			SMLM_CHECK(unit, strstr(words, "The watch stopped "
			    "answering. ") == words);
		}
		desk_clear();
	}
	SMLM_CHECK(unit, gone > 0);
}

/* A program on which the firmware fails: its next start serves no console. */
static void
test_watch_failing(smlm_unit_t *unit)
{
	desk_lay_watch(NULL, 0, 0);
	desk.fails = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_WATCH_GONE);
	SMLM_CHECK(unit, says(WATCH_GONE));
	SMLM_CHECK_EQ(unit, desk.loads, 1);
	desk_clear();
}

/* A report without a number says nothing of a command that has none yet. */
static void
test_watch_forged(smlm_unit_t *unit)
{
	desk_lay_watch(image, SMALL, -1);
	desk.forged = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_NO_ANSWER);
	SMLM_CHECK_EQ(unit, desk.wrote[0], 0);
	desk_clear();
}

/* smlm stays with a project's program, on the one link. */
static void
test_watch_stay(smlm_unit_t *unit)
{
	static const char *const connected[] = {
	    "started 3f2a 00000000\nconnected\n", NULL };
	board_end_t end;

	desk_lay_watch(NULL, 0, 0);
	desk.radio = connected;
	desk.bluetooth = (bluetooth_image_t){ .asks = true };
	desk.interrupt_at = desk.now + 60000000;
	SMLM_CHECK_EQ(unit, desk_command(image, SMALL, &project, words,
	    sizeof(words)), BOARD_LEFT);
	SMLM_CHECK(unit, says("\nThe program runs on, until the watch restarts.\n"
	    "A phone finds the watch from now on, as \"SMLMicro-3F2A\".\n"));
	SMLM_CHECK(unit, strcmp(desk.said, WATCH_FOUND WATCH_RUNS
	    "Ctrl-C ends this command and leaves the program running.\n") == 0);
	desk_clear();
	/* The button opens another load start meanwhile. */
	desk_lay_watch(NULL, 0, 0);
	desk.press_again_at = desk.now + 40000000;
	SMLM_CHECK_EQ(unit, desk_command(image, SMALL, &project, words,
	    sizeof(words)), BOARD_FELL_BACK);
	SMLM_CHECK(unit, says("The program was ended with the watch's button, and "
	    "the watch waits for another one: run this again.\n"));
	desk_clear();
	/* It is carried away, or loses power; and Bluetooth is switched off here. */
	for (int i = 0; i < 3; i++) {
		desk_lay_watch(NULL, 0, 0);
		desk.away_at = i == 0 ? desk.now + 40000000 : 0;
		desk.power_at = i == 1 ? desk.now + 40000000 : 0;
		desk.off_at = i == 2 ? desk.now + 40000000 : 0;
		end = desk_command(image, SMALL, &project, words, sizeof(words));
		SMLM_CHECK_EQ(unit, end, i == 2 ? BOARD_WATCH_OFF :
		    BOARD_WATCH_GONE);
		SMLM_CHECK(unit, says(i == 2 ? "Bluetooth is switched off on this "
		    "computer, or it has none. Switch it on and run this again. A "
		    "program that the watch had taken whole runs on until the watch "
		    "restarts.\n" : WATCH_GONE));
		desk_clear();
	}
}

static const smlm_unit_case_t	cases[] = {
	SMLM_UNIT_CASE(test_load),
	SMLM_UNIT_CASE(test_stop),
	SMLM_UNIT_CASE(test_silent_ports),
	SMLM_UNIT_CASE(test_kept_words),
	SMLM_UNIT_CASE(test_closed_ports),
	SMLM_UNIT_CASE(test_board_count),
	SMLM_UNIT_CASE(test_several),
	SMLM_UNIT_CASE(test_taken),
	SMLM_UNIT_CASE(test_leaves_beside_another),
	SMLM_UNIT_CASE(test_misheard_name),
	SMLM_UNIT_CASE(test_unfit),
	SMLM_UNIT_CASE(test_cut_everywhere),
	SMLM_UNIT_CASE(test_events_everywhere),
	SMLM_UNIT_CASE(test_memory_fails),
	SMLM_UNIT_CASE(test_random_losses),
	SMLM_UNIT_CASE(test_echo),
	SMLM_UNIT_CASE(test_half_a_line),
	SMLM_UNIT_CASE(test_forged_lines),
	SMLM_UNIT_CASE(test_forged_report),
	SMLM_UNIT_CASE(test_program_speaks),
	SMLM_UNIT_CASE(test_failing_program),
	SMLM_UNIT_CASE(test_unplugged_words),
	SMLM_UNIT_CASE(test_no_answer),
	SMLM_UNIT_CASE(test_cable_words),
	SMLM_UNIT_CASE(test_interrupted),
	SMLM_UNIT_CASE(test_stay),
	SMLM_UNIT_CASE(test_texts),
	SMLM_UNIT_CASE(test_texts_of_earlier),
	SMLM_UNIT_CASE(test_texts_lost),
	SMLM_UNIT_CASE(test_texts_after_reset),
	SMLM_UNIT_CASE(test_texts_of_ended),
	SMLM_UNIT_CASE(test_radio_of_image),
	SMLM_UNIT_CASE(test_radio_costs),
	SMLM_UNIT_CASE(test_radio_of_ended),
	SMLM_UNIT_CASE(test_radio_while_running),
	SMLM_UNIT_CASE(test_radio_of_ending),
	SMLM_UNIT_CASE(test_given_heap),
	SMLM_UNIT_CASE(test_radio_interrupted),
	SMLM_UNIT_CASE(test_radio_cut),
	SMLM_UNIT_CASE(test_reader),
	SMLM_UNIT_CASE(test_findings_replay),
	SMLM_UNIT_CASE(test_port_leaves),
	SMLM_UNIT_CASE(test_port_returns_as_another),
	SMLM_UNIT_CASE(test_watch_load),
	SMLM_UNIT_CASE(test_watch_named),
	SMLM_UNIT_CASE(test_watch_unreached),
	SMLM_UNIT_CASE(test_watch_cut_everywhere),
	SMLM_UNIT_CASE(test_watch_failing),
	SMLM_UNIT_CASE(test_watch_forged),
	SMLM_UNIT_CASE(test_watch_stay),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
