/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The outcomes of board.h in words.  Text from a board or from picotool goes
 * through the escaping funnel.
 */

#include <errno.h>
#include <inttypes.h>
#include <string.h>

#include "board.h"
#include "picotool.h"
#include "rom_board.h"
#include "section_file.h"
#include "watch_words.h"

#ifdef __APPLE__
#define	GET_PICOTOOL	"brew install picotool"
#else
#define	GET_PICOTOOL	"see https://github.com/raspberrypi/picotool"
#endif

static void
put(FILE *to, const char *text)
{
#ifdef SMLM_BOARD_SEED_RAW_TEXT
	fputs(text, to);
#else
	put_untrusted(to, untrusted_string(text));
#endif
}

/* ---- a program that runs --------------------------------------------------- */

/*
 * Whether the need is of the radio, which no line of the project file names a
 * device for.
 */
static bool
is_radio(const project_need_t *need)
{
	return (starts_with(need->kind_untrusted, "Bluetooth."));
}

void
board_say_running(FILE *to, const board_program_t *program)
{
	const project_t *const project = program->project;
	bool named = false;

	fputs("Running. ", to);
	for (size_t i = 0; project != NULL && i < project->need_count; i++) {
		if (is_radio(&project->needs[i]))
			continue;
		fputs(named ? ", " : "", to);
		put(to, project->needs[i].field_untrusted);
		fputs(" is ", to);
		put(to, project->needs[i].asked_untrusted);
		named = true;
	}
	fputs(named ? ". " : "", to);
	fputs(program->one_start ? "It runs until the watch restarts, which its "
	    "button does, held for longer than the buzz.\n" :
	    "It starts by itself whenever the board has power.\n", to);
	if (project != NULL)
		fputs("Ctrl-C ends this command and leaves the program "
		    "running.\n", to);
}

/* ---- what it says ----------------------------------------------------------- */

void
board_say_said(FILE *to, const board_program_t *program,
    const smlm_slot_said_t *said, text_news_t news)
{
	const smlm_slot_said_text_t *const text = &said->text;

	text_say_news(to, news);
	if (said->kind == SMLM_SLOT_LINE_KIND_TEXT)
		text_say(to, &program->faults, program->project, said->slot,
		    (untrusted_text_t){ (const char *)text->untrusted,
		    text->count }, said->cut);
}

static void
say_faults(FILE *to, const board_outcome_t *o)
{
	board_say_faults(file_sink(to), &o->program.faults, o->program.project,
	    &o->was, &o->report);
}

/* ---- the outcomes ----------------------------------------------------------- */

/* The file to drag, with the release it is of. */
static void
say_file(FILE *to, const char *release, const char *example)
{
	fprintf(to, "the file for your board, such as "
	    "smlmicro-%s-%s.uf2,", release, example);
}

/* What the person knows of the slot after a command that changed it. */
static void
say_unknown(FILE *to, const board_outcome_t *o)
{
	if (!o->changed)
		fputs("Nothing was written.\n", to);
	else if (o->stop)
		fputs("The program may still start at power on. Run smlm "
		    "stop again.\n", to);
	else
		fputs("What the board holds is not known until it reports: "
		    "run this again.\n", to);
}

/* The picotool command that ended the work, and its own last words. */
static void
say_tool(FILE *to, const board_outcome_t *o)
{
	if (o->tool == TOOL_STOPPED)
		fputs("picotool did not end in time and was stopped.\n", to);
	else if (o->tool == TOOL_FAILED && o->reason_untrusted[0] != '\0') {
		fputs("picotool said: ", to);
		put(to, o->reason_untrusted);
		fputc('\n', to);
	}
}

void
board_say_port(FILE *to, const board_port_t *port)
{
	fputs("The serial port ", to);
	put(to, port->path_untrusted);
	if (port->error == 0) {
		fputs(" is there, and nothing on it says SML/M.\n", to);
	} else if (port->error == EBUSY) {
		fputs(" is in use by another program, such as a serial "
		    "terminal. Close that program and run this again.\n", to);
	} else if (port->error == EINVAL) {
		fprintf(to, " does not take %" PRIu32 " baud, the rate "
		    "of the board's console. Unplug the board, plug it "
		    "in and run this again. If the port says the same, "
		    "this computer cannot use a board on it.\n", port->baud);
	} else if (port->group_untrusted[0] != '\0') {
		fputs(" is open to the group ", to);
		put(to, port->group_untrusted);
		fputs(" alone, and your account is not in it. Add it, "
		    "log in again and run this again.\n", to);
	} else {
		fprintf(to, " could not be opened: %s. Unplug the board, "
		    "plug it in and run this again.\n",
		    strerror(port->error));
	}
}

/*
 * A board of the list, to the end of its line.  What the system says of it comes
 * before what it says itself, which can be anything.
 */
static void
say_seen(FILE *to, const board_seen_t *seen)
{
	if (seen->port.path_untrusted[0] != '\0') {
		put(to, seen->port.path_untrusted);
	} else {
		fputs("USB place ", to);
		put(to, seen->place);
	}
	fputs(": ", to);
	switch (seen->kind) {
	case BOARD_KIND_NAMED:
		put(to, seen->identity.board.untrusted);
		fputs(seen->failed ? " with SML/M " : " running SML/M ",
		    to);
		put(to, seen->identity.version.untrusted);
		fputs(seen->failed ? ", which failed and started again without a "
		    "program\n" :
		    "\n", to);
		break;
	case BOARD_KIND_UNNAMED:
		fputs(seen->port.error != 0 ? "a board that could not be heard\n" :
		    "a board that did not say what it runs\n", to);
		break;
	case BOARD_KIND_LOADER:
		fprintf(to, "%s in its loader\n", seen->chip->name);
		break;
	case BOARD_KIND_FAMILY:
		fputs("an ESP32-S3, or another chip of its family\n", to);
		break;
	case BOARD_KIND_HELD:
		if (seen->chip != NULL)
			fprintf(to, "an %s\n", seen->chip->name);
		else
			fputs("a board\n", to);
		break;
	case BOARD_KIND_OTHER:
		fputs("a board that runs something else\n", to);
		break;
	}
}

void
board_say_boards(FILE *to, const board_outcome_t *o, bool numbered,
    bool fitting)
{
	const board_seen_t *seen;

	for (size_t i = 0; i < o->board_count; i++) {
		if (fitting && !o->boards[i].fits)
			continue;
		fputs("  ", to);
		if (numbered)
			fprintf(to, "%zu. ", i + 1);
		say_seen(to, &o->boards[i]);
	}
	for (size_t i = 0; i < o->board_count; i++) {
		seen = &o->boards[i];
		if (seen->port.error != 0 && (!fitting || seen->fits))
			board_say_port(to, &seen->port);
	}
	if (fitting || o->other_count == 0)
		return;
	fputs("smlm cannot load these as they are:\n", to);
	for (size_t i = 0; i < o->other_count; i++) {
		fputs("  ", to);
		say_seen(to, &o->others[i]);
	}
}

static void
list_held(FILE *to, const board_outcome_t *o)
{
	for (size_t i = 0; i < o->held_count; i++) {
		fputs("  ", to);
		say_seen(to, &o->held[i]);
	}
}

void
board_say_held(FILE *to, const board_outcome_t *o)
{
	if (o->held_count == 0)
		return;
	fputs(o->held_count == 1 ?
	    "Another command is using this board, which is left alone:\n" :
	    "Other commands are using these boards, which are left "
	    "alone:\n", to);
	list_held(to, o);
	fprintf(to, "To reach %s, end the command that is using it with "
	    "Ctrl-C, and run this again.\n", o->held_count == 1 ? "it" : "one");
}

void
board_say_installs(FILE *to, unsigned percent)
{
	fprintf(to, "%u %% is done.\n", percent);
}

void
board_say_all(FILE *to, const board_outcome_t *o, bool numbered)
{
	bool doubtful = false;

	fprintf(to, "%zu board%s found:\n", o->board_count,
	    o->board_count == 1 ? "" : "s");
	board_say_boards(to, o, numbered, false);
	for (size_t i = 0; i < o->board_count; i++)
		doubtful = doubtful || o->boards[i].kind == BOARD_KIND_FAMILY;
	/* The board that is meant may be on one of them, and none of the listed. */
	for (size_t i = 0; i < o->port_count && doubtful; i++)
		board_say_port(to, &o->ports[i]);
	board_say_held(to, o);
}

/* The serial ports on which no board was heard, and what to do about each. */
static void
say_ports(FILE *to, const board_outcome_t *o)
{
	bool silent = false;

	for (size_t i = 0; i < o->port_count; i++) {
		board_say_port(to, &o->ports[i]);
		silent = silent || o->ports[i].error == 0;
	}
	if (silent)
		fputs("Unplug the board, plug it in and run this again. If a "
		    "serial terminal is open, close it first. A new board needs "
		    "SML/M installed before its first program.\n", to);
}

/* That there is no board to load, and what is there instead. */
static void
say_none(FILE *to, const board_outcome_t *o)
{
	if (o->installs) {
		fputs("No ESP32-S3 found. Plug the board in with a cable that carries "
		    "data, and switch it on. If that is done, enter its loader by "
		    "hand and run this again: " ROM_BOARD_BY_HAND ". Nothing was erased.\n",
		    to);
		return;
	}
	if (o->port_count == 0 && o->other_count == 0) {
		fputs("No board found. Plug one in with a cable that carries "
		    "data. If it does not run SML/M yet, hold BOOTSEL "
		    "while you plug it in. An nRF52840 Dongle whose light "
		    "pulses red is in its own loader: unplug it and plug it "
		    "in.\n", to);
		return;
	}
	fputs("No board found.\n", to);
	board_say_boards(to, o, false, false);
	say_ports(to, o);
}

/* That another command has the board that is meant, or each that is there. */
static void
say_in_use(FILE *to, const board_outcome_t *o)
{
	fprintf(to, "Another command is using the board%s, such as an smlm "
	    "run in another window:\n", o->held_count == 1 ? "" : "s");
	list_held(to, o);
	fputs("End it with Ctrl-C or wait for it, and run this again. "
	    "Nothing was written.\n", to);
	say_ports(to, o);
}

/* That --board does not say which board is meant. */
static void
say_unfit(FILE *to, const board_outcome_t *o)
{
	size_t fitting = 0;

	for (size_t i = 0; i < o->board_count; i++)
		if (o->boards[i].fits)
			fitting++;
	if (fitting == 0)
		fputs("No board fits \"", to);
	else
		fprintf(to, "%zu boards fit \"", fitting);
	put(to, o->which);
	fputs(fitting > 0 ? "\":\n" : o->board_count > 0 ?
	    "\". These are attached:\n" : "\".\n", to);
	board_say_boards(to, o, false, fitting > 0);
	board_say_held(to, o);
	if (o->installs)
		fputs("An installation takes a board by its port or its USB place "
		    "alone. ", to);
	else if (fitting == 0)
		say_ports(to, o);
	else
		fputs("Name one by more of its name, its port or its USB place. ",
		    to);
	fputs("Nothing was written.\n", to);
}

void
board_say_releases(FILE *to, const smlm_slot_identity_t *identity,
    const board_chip_t *chip, const char *release)
{
	fputs("The board runs SML/M ", to);
	put(to, identity->version.untrusted);
	fprintf(to, " and this smlm builds for %s. ", release);
	if (chip == NULL) {
		fprintf(to, "Install SML/M %s on the board as you did the "
		    "first time, or use smlm ", release);
	} else {
		fputs("Drag ", to);
		say_file(to, release, chip->example);
		fputs(" onto the board, or use smlm ", to);
	}
	put(to, identity->version.untrusted);
	fputs(".\n", to);
}

void
board_say_refused(FILE *to, const board_program_t *program,
    const smlm_slot_report_t *report, const board_chip_t *chip, const char *release)
{
	const smlm_slot_identity_t *const identity = &report->identity;

	if (board_does_not_run(program->project, report) &&
	    strcmp(identity->version.untrusted, release) != 0) {
		board_say_releases(to, identity, chip, release);
		fputs(BOARD_RUNS_NOTHING, to);
		return;
	}
	board_say_refusal(file_sink(to), &program->faults, program->project,
	    report);
}

/* After a stop whose report did not come: a run's words say what to do. */
static void
say_may_start(FILE *to, const board_outcome_t *o)
{
	if (o->stop && o->changed)
		say_unknown(to, o);
}

void
board_say_found(FILE *to, const smlm_slot_identity_t *identity, bool failed)
{
	fputs("Found: ", to);
	put(to, identity->board.untrusted);
	fputs(failed ? " with SML/M " : " running SML/M ", to);
	put(to, identity->version.untrusted);
	fputs(failed ? ", which failed there and started again without a "
	    "program: please report it.\n" : ".\n", to);
}

static void
say_end(FILE *to, const board_outcome_t *o, const char *release)
{
	if (o->watch && watch_say_end(to, o))
		return;
	switch (o->end) {
	case BOARD_RUNS:
		if (!o->told_running)
			board_say_running(to, &o->program);
		say_faults(to, o);
		return;
	case BOARD_CLEARED:
		fputs("Stopped. The board has no program and starts none at "
		    "power on.\n", to);
		return;
	case BOARD_NO_PICOTOOL:
		fputs("picotool is missing. Get it with: " GET_PICOTOOL "\n",
		    to);
		return;
	case BOARD_OLD_PICOTOOL:
		fputs("picotool is older than " PICOTOOL_FLOOR ", or did not "
		    "say its version. Get a new one with: " GET_PICOTOOL "\n",
		    to);
		return;
	case BOARD_NO_FILE:
		fputs("The files for picotool could not be written to the "
		    "directory for temporary files. ", to);
		say_unknown(to, o);
		return;
	case BOARD_UNLISTED:
		fputs("This computer's list of USB devices could not be "
		    "read. ", to);
		say_unknown(to, o);
		return;
	case BOARD_IN_USE:
		say_in_use(to, o);
		return;
	case BOARD_NO_LOCK:
		fprintf(to, "The lock of a board, a file in the directory "
		    ".smlm-board of your home directory, could not be "
		    "taken: %s. Nothing was written.\n", strerror(o->lock_error));
		return;
	case BOARD_NONE:
		say_none(to, o);
		return;
	case BOARD_TOO_MANY:
		fputs("More USB devices that could be boards are attached than "
		    "smlm can list. Unplug some and run this again. Nothing was "
		    "written.\n", to);
		return;
	case BOARD_SEVERAL:
		board_say_all(to, o, false);
		fputs(o->installs ?
		    "Name the one you mean: --board and its port or its USB place. "
		    "Nothing was erased.\n" :
		    "Name the one you mean: --board and a part of its name, "
		    "its port or its USB place. Nothing was written.\n", to);
		return;
	case BOARD_NOT_FIT:
		say_unfit(to, o);
		return;
	case BOARD_NOT_CHOSEN:
		fputs("No board was chosen. Nothing was written.\n", to);
		return;
	case BOARD_CHANGED:
		fputs("A board of the list was unplugged or restarted before "
		    "you chose. Nothing was written. Run this again.\n", to);
		return;
	case BOARD_GONE:
		fputs("The board was unplugged, or did not come back to its "
		    "socket. ", to);
		say_unknown(to, o);
		return;
	case BOARD_EXCHANGED:
		fputs("The board was unplugged or restarted in between. ", to);
		say_unknown(to, o);
		return;
	case BOARD_OTHER_NAME:
		fputs("The board's loader says that it is ", to);
		put(to, o->identity.board.untrusted);
		fputs(", and that is not the name that it was chosen by. ",
		    to);
		if (o->changed)
			say_unknown(to, o);
		else
			fputs("Nothing was written. Run this again.\n", to);
		return;
	case BOARD_FOREIGN:
		fputs("This board does not run SML/M yet. Hold BOOTSEL, "
		    "plug it in, and drag ", to);
		say_file(to, release, o->chip != NULL ? o->chip->example :
		    "kb2040");
		fputs(" onto the drive that appears.\n", to);
		return;
	case BOARD_EMPTY_LOADER:
		fputs("The board is in its loader and holds no SML/M. "
		    "Drag ", to);
		say_file(to, release, o->chip->example);
		fprintf(to, " onto its drive, %s. A file for a board of "
		    "another chip than the %s does nothing there.\n",
		    o->chip->drive, o->chip->name);
		return;
	case BOARD_OTHER_FORMAT:
		board_say_releases(to, &o->identity, o->chip, release);
		say_may_start(to, o);
		return;
	case BOARD_NO_LOADER:
		fputs("The board did not go into its loader. Hold BOOTSEL, "
		    "plug it in, and run this again.\n", to);
		say_tool(to, o);
		return;
	case BOARD_UNREAD:
		fputs("The board could not be read. Nothing was written.\n",
		    to);
		say_tool(to, o);
		return;
	case BOARD_WRITE_FAILED:
		if (o->memory_failed)
			fputs("The board could not write its memory. ", to);
		fputs("The write did not finish. ", to);
		say_unknown(to, o);
		say_tool(to, o);
		return;
	case BOARD_TOO_LARGE:
		fprintf(to, "The program has %zu bytes, and this board holds at "
		    "most %" PRIu32 ". Nothing was written.\n",
		    o->program.size, o->capacity);
		return;
	case BOARD_NO_NUMBER:
		fputs("This computer gave no random number, which a load needs. "
		    "Nothing was written.\n", to);
		return;
	case BOARD_NO_ANSWER:
		fputs("The board does not answer. Unplug it, plug it in and run "
		    "this again. If that does not help, install SML/M on it "
		    "again. Nothing was written.\n", to);
		return;
	case BOARD_PORT_LOST:
		fputs("The connection to the board was lost. Check the cable, "
		    "plug the board in and run this again. ", to);
		say_unknown(to, o);
		return;
	case BOARD_NO_RESTART:
		fputs("The board was written and did not restart. Unplug it "
		    "and plug it in. ", to);
		say_unknown(to, o);
		say_tool(to, o);
		return;
	case BOARD_BACK_IN_LOADER:
		if (o->serial) {
			fputs("The program was written, and SML/M itself "
			    "failed when the board started: please report it. The "
			    "board started again by itself and did not start the "
			    "program. To try it again, type the same command "
			    "again.\n", to);
			return;
		}
		fputs("The board went back to its loader instead of starting. "
		    "If no button was held, SML/M itself failed: please "
		    "report it.\n", to);
		say_may_start(to, o);
		return;
	case BOARD_NO_CONSOLE:
		fputs("The board was written and restarted, and its serial "
		    "console could not be opened. Another program may hold "
		    "it, or your account may not use serial ports. ", to);
		say_unknown(to, o);
		return;
	case BOARD_SILENT:
		fputs("The board was written and restarted, and has not "
		    "reported. ", to);
		say_unknown(to, o);
		return;
	case BOARD_UNFIT:
		fputs("The SML/M on this board is for a board with more flash, "
		    "so it starts no program. Install the SML/M for this "
		    "board.\n", to);
		return;
	case BOARD_NO_PROGRAM:
		fputs("The board has no program. Run it again.\n", to);
		return;
	case BOARD_UNREADABLE_SLOT:
		fputs("The board holds no program that this SML/M can "
		    "read. Run it again.\n", to);
		return;
	case BOARD_OTHER_PROGRAM:
		fputs("The board holds another program than the one written. "
		    "Run it again.\n", to);
		return;
	case BOARD_FAILED:
		fputs("SML/M itself failed on this board: please report it. The "
		    "board holds the program and did not start it. Run it "
		    "again.\n", to);
		return;
	case BOARD_DAMAGED:
		fputs("The program on the board is damaged. Run it again.\n",
		    to);
		return;
	case BOARD_REFUSED:
		board_say_refused(to, &o->program, &o->report, o->chip,
		    release);
		return;
	case BOARD_NOT_STARTED:
		fputs("The board holds the program and has not said that it "
		    "runs.\n", to);
		say_faults(to, o);
		return;
	case BOARD_PROGRAM_ENDED:
		say_faults(to, o);
		fputs(board_has_fault(&o->report) ?
		    "The program stopped. The board is ready: fix the "
		    "program and run it again.\n" :
		    "The program came to its end. The board is ready.\n", to);
		return;
	case BOARD_STILL_HOLDS:
		fputs("The board still holds a program. ", to);
		say_unknown(to, o);
		return;
	/* Of a chip's ROM, whose words are its own. */
	case BOARD_INSTALLED:
	case BOARD_UNOPENED:
	case BOARD_OTHER_CHIP:
	case BOARD_RESTRICTED:
	case BOARD_SEALED:
	case BOARD_UNKNOWN:
	case BOARD_START_UNSEEN:
	case BOARD_STAYED_IN_LOADER:
		return;
	case BOARD_LEFT:
		fputs("\nThe program runs on. To stop it: smlm stop\n", to);
		return;
	case BOARD_UNPLUGGED:
		fputs("The board was unplugged. The program starts again when "
		    "the board has power.\n", to);
		return;
	case BOARD_FELL_BACK:
		if (o->serial) {
			fputs("SML/M itself failed on the board: please report it. "
			    "The board started again by itself and did not start "
			    "the program. To start it, type the same command "
			    "again.\n", to);
			return;
		}
		fputs("The board went into its loader. If nobody pressed a "
		    "button, SML/M itself failed: please report it. Run "
		    "this again.\n", to);
		return;
	case BOARD_LOST:
		fputs("The board no longer answers. Unplug it and plug it in: "
		    "the program starts again.\n", to);
		return;
	case BOARD_INTERRUPTED:
		fputs("Interrupted. ", to);
		say_unknown(to, o);
		return;
	case BOARD_WATCH_NO_HELPER:
	case BOARD_WATCH_REFUSED:
	case BOARD_WATCH_OFF:
	case BOARD_WATCH_NONE:
	case BOARD_WATCH_SEVERAL:
	case BOARD_WATCH_GONE:
	case BOARD_WATCH_FAILED:
		/* The watch's own, said above. */
		return;
	}
}

void
board_say(FILE *to, const board_outcome_t *o, const char *release)
{
	if (o->rom && rom_board_say(to, o))
		return;
	say_end(to, o, release);
	if (o->in_loader && o->serial)
		fputs("If the board's earlier program does not run, unplug the "
		    "board and plug it in.\n", to);
	else if (o->in_loader)
		fputs("If the board is still in its loader, unplug it and "
		    "plug it in.\n", to);
}
