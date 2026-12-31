/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What smlm says of the loader in the ESP32-S3's ROM (rom_board.h). */

#include <inttypes.h>

#include "rom_board.h"
#include "section_file.h"

/* What the board holds, as far as the command came, and what to do. */
static void
say_holds(FILE *to, const board_outcome_t *o)
{
	switch (o->holds) {
	case BOARD_HOLDS_EARLIER:
		fputs("Nothing was written.\n", to);
		return;
	case BOARD_HOLDS_EARLIER_OR_NONE:
		fputs("The board holds the program that it had, or none. Run this "
		    "again.\n", to);
		return;
	case BOARD_HOLDS_NONE:
		fputs(o->stop ? "The board holds no program.\n" :
		    "The board holds no program. Run this again.\n", to);
		return;
	case BOARD_HOLDS_NEW_OR_NONE:
		fputs("The board holds this program, or none. Run this again.\n",
		    to);
		return;
	case BOARD_HOLDS_NEW:
		fputs("The program was written.\n", to);
		return;
	}
}

/* The same of an installation, which leaves its chip in the loader where it failed. */
static void
say_installed(FILE *to, const board_outcome_t *o)
{
	if (o->end == BOARD_INSTALLED)
		fputs(o->in_loader ?
		    "SML/M is installed. The board was not seen to start it: press "
		    "RESET once, or switch the board off and on.\n" :
		    "SML/M is installed, and the board runs it. It has no program "
		    "yet.\n", to);
	else if (o->changed || o->firmware == BOARD_FIRMWARE_CUT)
		fputs("SML/M is not installed: the board may hold only a part of it. Do "
		    "not use the board, nor press RESET or switch it off: run this again "
		    "until it says that SML/M is installed.\n", to);
	else
		fputs("Nothing was erased.\n", to);
}

/* The ends whose words hold nothing of the board's. */
static const struct {
	board_end_t	 end;
	const char	*words;
} plain[] = {
	{ BOARD_INSTALLED, "" },
	{ BOARD_NO_ANSWER, "The board's loader does not answer. Enter it by hand "
	    "and run this again: " ROM_BOARD_BY_HAND ". " },
	{ BOARD_PORT_LOST, "The connection to the board was lost. Check the cable "
	    "and plug the board in. " },
	{ BOARD_RESTRICTED, "This chip's fuses restrict its loader, so smlm cannot "
	    "load it. " },
	{ BOARD_SEALED, "This chip takes signed or encrypted firmware alone, so "
	    "smlm does not load it. " },
	{ BOARD_UNREAD, "The board's loader stopped answering, or refused. " },
	{ BOARD_EMPTY_LOADER, "There is no SML/M on this board. Install the one "
	    "for the board first. " },
	{ BOARD_INTERRUPTED, "Interrupted. " },
	{ BOARD_START_UNSEEN, "The board was not seen to start it. Press RESET, or "
	    "switch the board off and on, to be sure. " },
	{ BOARD_STAYED_IN_LOADER, "The board is still in its loader. Press RESET "
	    "once, or switch the board off and on, to start the program. " },
	{ BOARD_LOST, "The connection to the board was lost, so smlm no longer hears "
	    "the program. To hear it, run this again. " },
};

static void
put(FILE *to, const char *text)
{
	put_untrusted(to, untrusted_string(text));
}

/* The words for the end, without what the board holds; false for a common one. */
static bool
say_why(FILE *to, const board_outcome_t *o)
{
	for (size_t i = 0; i < sizeof(plain) / sizeof(plain[0]); i++)
		if (plain[i].end == o->end) {
			fputs(plain[i].words, to);
			return (true);
		}
	if (o->end == BOARD_UNOPENED) {
		board_say_port(to, &o->ports[o->port_count - 1]);
	} else if (o->end == BOARD_OTHER_CHIP && o->chip_number == 0) {
		fputs("The chip on this port did not say which it is, and smlm does "
		    "not load it. ", to);
	} else if (o->end == BOARD_OTHER_CHIP) {
		fprintf(to, "The chip on this port is no ESP32-S3: it is number %"
		    PRIu32 " of Espressif's chips, and smlm does not load it. ",
		    o->chip_number);
	} else if (o->end == BOARD_UNKNOWN) {
		fputs("This smlm does not know the board ", to);
		put(to, o->identity.board.untrusted);
		fputs(". Use the smlm of the SML/M on it, which is ", to);
		put(to, o->identity.version.untrusted);
		fputs(". ", to);
	} else if (o->end == BOARD_WRITE_FAILED) {
		fputs(o->memory_failed ?
		    "The board's flash does not hold what was written to it. " :
		    "The board's loader stopped answering, refused, or took too "
		    "long. ", to);
	} else {
		return (false);
	}
	return (true);
}

/* What a board that may still be in its loader needs for its start. */
static void
say_start(FILE *to, const board_outcome_t *o)
{
	if (o->firmware == BOARD_FIRMWARE_CUT)
		fputs("What is on it may be a part of SML/M. Run smlm install, and do "
		    "not press RESET or switch the board off before that.\n", to);
	else if (o->firmware == BOARD_FIRMWARE_UNSEEN)
		fputs("If the board does not run, press RESET or switch it off and "
		    "on. But if an installation of SML/M on it was cut, run smlm "
		    "install again instead.\n", to);
	else if (o->end != BOARD_STAYED_IN_LOADER && o->end != BOARD_START_UNSEEN)
		fputs("If the board does not run, press RESET or switch it off "
		    "and on.\n", to);
}

bool
rom_board_say(FILE *to, const board_outcome_t *o)
{
	if (!say_why(to, o))
		return (false);
	if (!o->installs) {
		say_holds(to, o);
	} else {
		say_installed(to, o);
		if (o->changed || o->firmware == BOARD_FIRMWARE_CUT)
			return (true);
	}
	if (o->in_loader)
		say_start(to, o);
	return (true);
}
