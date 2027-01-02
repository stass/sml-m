/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What smlm tells of the watch (watch_words.h). */

#include "smlm_slot.h"
#include "file_sink.h"
#include "watch_words.h"

#ifdef __APPLE__
#define	NO_HELPER	"smlm-bluetooth, the program that reaches a watch, is "	\
			"could not be started. No release has it; a build of "	\
			"smlm from its source puts it beside smlm."
#else
#define	NO_HELPER	"smlm reaches a watch over Bluetooth, and does that on "	\
			"macOS alone."
#endif

static void
say_button(FILE *to)
{
	fprintf(to, "hold its button for %d seconds, until it buzzes, and let go",
	    SMLM_SLOT_HOLD_MS / 1000);
}

void
watch_say_search(FILE *to)
{
	fputs("Looking for a " SMLM_SLOT_RAM_BOARD " over Bluetooth. To have it take "
	    "a program, ", to);
	say_button(to);
	fputs(". No phone reaches the watch while this command has it.\n", to);
}

/* What the person knows of the watch, once Bluetooth itself is gone. */
static void
say_unwritten(FILE *to, const board_outcome_t *o)
{
	fputs(o->changed ? " A program that the watch had taken whole runs on until "
	    "the watch restarts.\n" : " Nothing was written.\n", to);
}

/* How to begin again after a command that did not come to its end. */
static void
say_again(FILE *to, const board_outcome_t *o)
{
	fputs(o->changed ? "Run this again, and when it looks for the watch, " :
	    "Nothing was written. Run this again, and when it looks for the watch, ",
	    to);
	say_button(to);
	fputs(".\n", to);
}

/* Of a program that uses the radio, how a phone finds it once smlm has left. */
static void
say_radio(FILE *to, const board_outcome_t *o)
{
	if (!o->program.bluetooth.asks)
		return;
	if (o->report.radio.state == SMLM_SLOT_LINE_KIND_SILENT) {
		fputs("The watch's radio did not start for it.\n", to);
		return;
	}
	if (o->report.radio.state == 0) {
		fputs("The watch has not said what became of its radio.\n", to);
		return;
	}
	fputs("A phone finds the watch from now on, as ", to);
	bluetooth_say_name(to, &o->program.bluetooth, &o->report.radio);
	fputs(".\n", to);
}

bool
watch_say_end(FILE *to, const board_outcome_t *o)
{
	switch (o->end) {
	case BOARD_RUNS:
		board_say_running(to, &o->program);
		board_say_changes(file_sink(to), &o->program.faults,
		    o->program.project, &o->was, &o->report);
		say_radio(to, o);
		return (true);
	case BOARD_LEFT:
		fputs("\nThe program runs on, until the watch restarts.\n", to);
		say_radio(to, o);
		return (true);
	case BOARD_CLEARED:
		fputs("Stopped. The watch runs its own program again.\n", to);
		return (true);
	case BOARD_IN_USE:
		fputs("Another command is using a watch, such as an smlm run "
		    "in another window, and only one at a time can. End it "
		    "with Ctrl-C or wait for it, and run this again. Nothing "
		    "was written.\n", to);
		return (true);
	case BOARD_WATCH_NO_HELPER:
		fputs(NO_HELPER " Nothing was written.\n", to);
		return (true);
	case BOARD_WATCH_REFUSED:
		fputs("macOS does not let this program use Bluetooth. Allow it for the "
		    "application that runs your terminal, in System Settings under "
		    "Privacy & Security, Bluetooth, and run this again.", to);
		say_unwritten(to, o);
		return (true);
	case BOARD_WATCH_OFF:
		fputs("Bluetooth is switched off on this computer, or it has none. "
		    "Switch it on and run this again.", to);
		say_unwritten(to, o);
		return (true);
	case BOARD_WATCH_NONE:
		fputs("No watch was found that waits for a program. ", to);
		say_again(to, o);
		return (true);
	case BOARD_WATCH_SEVERAL:
		fprintf(to, "More than one watch waits for a program, and smlm cannot "
		    "tell which is meant. Leave the others alone for %d seconds, until "
		    "they wait no longer. ", SMLM_SLOT_LOAD_DEADLINE_MS / 1000);
		say_again(to, o);
		return (true);
	case BOARD_WATCH_FAILED:
		fputs("smlm-bluetooth, the program that reaches the watch, failed. ",
		    to);
		say_again(to, o);
		return (true);
	case BOARD_WATCH_GONE:
	case BOARD_PORT_LOST:
	case BOARD_NO_ANSWER:
	case BOARD_SILENT:
	case BOARD_NOT_STARTED:
	case BOARD_UNPLUGGED:
	case BOARD_LOST:
		fputs("The watch stopped answering. If it is only out of reach, what "
		    "it runs goes on. If it restarted, it runs its own program again, "
		    "and if nobody held its button, SML/M may have failed on it. ",
		    to);
		say_again(to, o);
		return (true);
	case BOARD_FELL_BACK:
		fputs("The program was ended with the watch's button, and the watch "
		    "waits for another one: run this again.\n", to);
		return (true);
	case BOARD_WRITE_FAILED:
		fputs("The write did not finish. ", to);
		say_again(to, o);
		return (true);
	case BOARD_STILL_HOLDS:
		fputs("The watch still holds a program. ", to);
		say_again(to, o);
		return (true);
	case BOARD_INTERRUPTED:
		fputs(o->changed ? "Interrupted. The watch goes back to its own program "
		    "by itself, unless the whole program had come.\n" :
		    "Interrupted. Nothing was written.\n", to);
		return (true);
	/* Told as of any board, or never of the watch. */
	case BOARD_UNOPENED:
	case BOARD_OTHER_CHIP:
	case BOARD_RESTRICTED:
	case BOARD_SEALED:
	case BOARD_UNKNOWN:
	case BOARD_START_UNSEEN:
	case BOARD_STAYED_IN_LOADER:
	case BOARD_UNFIT:
	case BOARD_NO_PICOTOOL:
	case BOARD_OLD_PICOTOOL:
	case BOARD_NO_FILE:
	case BOARD_TOO_LARGE:
	case BOARD_NO_NUMBER:
	case BOARD_UNLISTED:
	case BOARD_NO_LOCK:
	case BOARD_NONE:
	case BOARD_TOO_MANY:
	case BOARD_SEVERAL:
	case BOARD_NOT_FIT:
	case BOARD_NOT_CHOSEN:
	case BOARD_CHANGED:
	case BOARD_GONE:
	case BOARD_EXCHANGED:
	case BOARD_OTHER_NAME:
	case BOARD_FOREIGN:
	case BOARD_EMPTY_LOADER:
	case BOARD_OTHER_FORMAT:
	case BOARD_NO_LOADER:
	case BOARD_UNREAD:
	case BOARD_INSTALLED:
	case BOARD_NO_RESTART:
	case BOARD_BACK_IN_LOADER:
	case BOARD_NO_CONSOLE:
	case BOARD_NO_PROGRAM:
	case BOARD_UNREADABLE_SLOT:
	case BOARD_OTHER_PROGRAM:
	case BOARD_FAILED:
	case BOARD_DAMAGED:
	case BOARD_REFUSED:
	case BOARD_PROGRAM_ENDED:
		break;
	}
	return (false);
}
