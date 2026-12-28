/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What smlm does to a board (board.h). */

#define	_XOPEN_SOURCE	700

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include "board.h"
#include "board_find.h"
#include "board_lines.h"
#include "board_work.h"
#include "picotool.h"
#include "rom_board.h"
#include "serial_board.h"
#include "sha256.h"
#include "smlm_slot.h"

static_assert(SMLM_SHA256_BYTES == SMLM_SLOT_HEADER_DIGEST_SIZE,
    "the header holds an image's SHA-256");

/* Waits, in milliseconds. */
enum {
	POLL_MS = 100,
	/* The list of devices, while one of them is being attached. */
	SETTLE_MS = 5000,
	/* A restart into the loader, or out of it, with its enumeration. */
	RESTART_MS = 20000,
	/* The same after picotool said that it could not ask for it. */
	REFUSED_MS = 3000,
	/* The console and a whole report, after the board has restarted. */
	REPORT_MS = 20000,
	/* A console that says nothing whole is opened anew after this. */
	QUIET_MS = 3000,
	CONSOLE_READ_MS = 100,
	/* A console that was lost, or a board gone into its loader. */
	AGAIN_MS = 3000,
	/*
	 * The radio's start behind the program's, with several pauses before a
	 * refused advertisement is tried again.
	 */
	RADIO_MS = 5000,
	/*
	 * One opening of the console to hear of the radio: a board that cannot see
	 * it opened reports at least once in it.
	 */
	LOOK_MS = 2 * SMLM_SLOT_REPORT_INTERVAL_MS,
};

bool
board_pause(board_t *b, int ms)
{
	b->host->sleep_ms(b->host->context, ms);
	return (!b->host->interrupted(b->host->context) ||
	    board_fail(b, BOARD_INTERRUPTED));
}

/* ---- the list of devices ------------------------------------------------ */

bool
board_list(board_t *b, usb_devices_t *out)
{
	const int64_t ends = board_now(b) + SETTLE_MS;

	while (!b->host->list(b->host->context, out)) {
		if (board_now(b) >= ends)
			return (board_fail(b, BOARD_UNLISTED));
		if (!board_pause(b, POLL_MS))
			return (false);
	}
	return (true);
}

/* What is attached at the board's place, or NULL. */
static const usb_device_t *
at_place(const board_t *b, const usb_devices_t *devices)
{
	for (size_t i = 0; i < devices->count && i < USB_DEVICES_KEPT; i++)
		if (strcmp(devices->items[i].place, b->device.place) == 0)
			return (&devices->items[i]);
	return (NULL);
}

/* The board is there still, under the attachment that was seen last. */
static bool
is_the_board(board_t *b)
{
	const usb_device_t *there;
	usb_devices_t devices;

	if (!board_list(b, &devices))
		return (false);
	there = at_place(b, &devices);
	if (there == NULL)
		return (board_fail(b, BOARD_GONE));
	return ((there->attachment == b->device.attachment &&
	    there->product == b->device.product) ||
	    board_fail(b, BOARD_EXCHANGED));
}

/*
 * Waits until the board has left its place and come back there, and takes its new
 * attachment; *came is false when that did not happen in time.  A system may
 * give the new attachment the old one's number, so an empty place in between is a
 * sign as good as another number.
 */
static bool
wait_anew(board_t *b, int within_ms, bool *came)
{
	const int64_t ends = board_now(b) + within_ms;
	const usb_device_t *there;
	usb_devices_t devices;
	bool left = false;

	*came = false;
	while (board_now(b) < ends) {
		if (!board_list(b, &devices))
			return (false);
		there = at_place(b, &devices);
#ifdef SMLM_BOARD_SEED_ANY_PLACE
		/* Seeded fault: the first device is taken for the board. */
		if (devices.count > 0)
			there = &devices.items[0];
#endif
		if (there == NULL) {
			left = true;
		} else if (left || there->attachment !=
		    b->device.attachment ||
		    there->product != b->device.product) {
			b->device = *there;
			*came = true;
			return (true);
		}
		if (!board_pause(b, POLL_MS))
			return (false);
	}
	return (true);
}

/* ---- picotool ----------------------------------------------------------- */

static bool
changes_slot(picotool_act_t act)
{
	return (act == PICOTOOL_ERASE_HEADER || act == PICOTOOL_WRITE_IMAGE ||
	    act == PICOTOOL_WRITE_HEADER);
}

/*
 * Runs one command, the file and its size being the act's.  How it ended is in
 * out->tool.  False when it was interrupted, or could not be made; once the
 * person has asked for the end, none is begun.
 */
static bool
picotool(board_t *b, picotool_act_t act, const char *path, size_t size)
{
	picotool_command_t command;
	tool_output_t answer;

	answer.length = 0;
	if (!picotool_command(&command, act, &b->device, path, size))
		return (board_fail(b, BOARD_NO_FILE));
	if (b->host->interrupted(b->host->context))
		return (board_fail(b, BOARD_INTERRUPTED));
	if (changes_slot(act))
		b->out->changed = true;
	b->out->tool = b->host->tool(b->host->context, command.argv,
	    command.seconds, &answer);
	picotool_last_line(&answer, b->out->reason_untrusted,
	    BOARD_REASON_BYTES);
	if (b->out->tool == TOOL_INTERRUPTED)
		return (board_fail(b, BOARD_INTERRUPTED));
	if (act == PICOTOOL_VERSION && b->out->tool == TOOL_DONE &&
	    !picotool_version_fits(&answer))
		return (board_fail(b, BOARD_OLD_PICOTOOL));
	return (true);
}

static bool
check_picotool(board_t *b)
{
	if (!picotool(b, PICOTOOL_VERSION, NULL, 0))
		return (false);
	if (b->out->tool == TOOL_MISSING)
		return (board_fail(b, BOARD_NO_PICOTOOL));
	return (b->out->tool == TOOL_DONE || board_fail(b, BOARD_OLD_PICOTOOL));
}

/*
 * Asks the board to restart, into its loader or out of it, and takes its new
 * attachment.  How the command ended decides only how long to wait: a request
 * that was obeyed can end by its deadline.
 */
static bool
ask_restart(board_t *b, picotool_act_t act, bool *came)
{
	if (!is_the_board(b) || !picotool(b, act, NULL, 0))
		return (false);
	return (wait_anew(b, b->out->tool == TOOL_FAILED ? REFUSED_MS :
	    RESTART_MS, came));
}

/* ---- files -------------------------------------------------------------- */

static bool
file_path(const board_t *b, const char *name, char path[static FILE_PATH])
{
	const int length = snprintf(path, FILE_PATH, "%s/%s",
	    b->host->directory, name);

	return (length > 0 && length < FILE_PATH);
}

/* Writes a new file of the size bytes, whose path it gives. */
static bool
write_file(board_t *b, const char *name, const uint8_t *bytes, size_t size,
    char path[static FILE_PATH])
{
	size_t done = 0;
	ssize_t count;
	int fd;

	if (!file_path(b, name, path))
		return (board_fail(b, BOARD_NO_FILE));
	fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
	if (fd == -1)
		return (board_fail(b, BOARD_NO_FILE));
	while (done < size) {
		count = write(fd, bytes + done, size - done);
		if (count == -1 && errno == EINTR)
			continue;
		if (count <= 0)
			break;
		done += (size_t)count;
	}
	return ((close(fd) == 0 && done == size) || board_fail(b, BOARD_NO_FILE));
}

/*
 * Reads the size bytes of the file at path; false when it holds another count.
 */
static bool
read_file(const char *path, uint8_t *bytes, size_t size)
{
	size_t done = 0;
	ssize_t count;
	uint8_t past;
	int fd;

	fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (fd == -1)
		return (false);
	while (done < size) {
		count = read(fd, bytes + done, size - done);
		if (count == -1 && errno == EINTR)
			continue;
		if (count <= 0)
			break;
		done += (size_t)count;
	}
	count = read(fd, &past, 1);
	(void)close(fd);
	return (done == size && count == 0);
}

/* ---- the steps ---------------------------------------------------------- */

static bool
enter_loader(board_t *b)
{
	bool came;

	if (!b->ran)
		return (true);
	if (!ask_restart(b, PICOTOOL_ENTER_LOADER, &came))
		return (false);
	if (came && b->device.product == b->out->chip->loader)
		return (true);
	if (came || is_the_board(b))
		return (board_fail(b, BOARD_NO_LOADER));
	/* It may have come to its loader just behind the wait. */
	b->out->in_loader = b->out->end == BOARD_EXCHANGED;
	return (false);
}

/*
 * Restarts a board that ran and that no command has changed, so that it runs
 * on as it did.  How the command ended stays as it was.
 */
static void
give_back(board_t *b)
{
	board_outcome_t *const o = b->out;
	const board_end_t end = o->end;
	const tool_end_t tool = o->tool;
	char reason[BOARD_REASON_BYTES];

	memcpy(reason, o->reason_untrusted, sizeof(reason));
	o->in_loader = !is_the_board(b) ||
	    !picotool(b, PICOTOOL_RESTART, NULL, 0) || o->tool != TOOL_DONE;
	memcpy(o->reason_untrusted, reason, sizeof(reason));
	o->end = end;
	o->tool = tool;
}

static bool
identify(board_t *b)
{
	smlm_slot_identity_t *const identity = &b->out->identity;
	uint8_t line[SMLM_SLOT_LINE_BYTES];
	char path[FILE_PATH];
	bool known;

	if (!file_path(b, "identity.bin", path))
		return (board_fail(b, BOARD_NO_FILE));
	if (!is_the_board(b) ||
	    !picotool(b, PICOTOOL_READ_IDENTITY, path, 0))
		return (false);
	if (b->out->tool != TOOL_DONE || !read_file(path, line, sizeof(line)))
		return (board_fail(b, BOARD_UNREAD));
	known = smlm_slot_read_identity(line, sizeof(line), identity);
#ifdef SMLM_BOARD_SEED_ANY_FIRMWARE
	known = true;
	identity->format = SMLM_SLOT_FORMAT;
#endif
	if (!known)
		return (board_fail(b, b->ran ? BOARD_FOREIGN : BOARD_EMPTY_LOADER));
	if (!board_is_confirmed(b, identity))
		return (board_fail(b, BOARD_OTHER_NAME));
	if (identity->format != SMLM_SLOT_FORMAT)
		return (board_fail(b, BOARD_OTHER_FORMAT));
	b->host->found(b->host->context, identity, false);
	return (true);
}

/* One erase or write of the slot. */
static bool
change(board_t *b, picotool_act_t act, const char *path, size_t size)
{
	if (!is_the_board(b) || !picotool(b, act, path, size))
		return (false);
	return (b->out->tool == TOOL_DONE || board_fail(b, BOARD_WRITE_FAILED));
}

/*
 * The files of a program for picotool: the image, and the header's whole unit.
 * They are made before the board is touched.
 */
static bool
prepare(board_t *b)
{
	uint8_t unit[SMLM_SLOT_RP2040_ERASE_BYTES];
	smlm_slot_header_fields_t header = {
		.magic = SMLM_SLOT_MAGIC,
		.format = SMLM_SLOT_FORMAT,
		.length = (uint32_t)b->size,
	};

	if (b->image == NULL)
		return (true);
	memcpy(header.digest, b->digest, sizeof(header.digest));
	memset(unit, SMLM_SLOT_ERASED_BYTE, sizeof(unit));
	smlm_slot_put_header(unit, &header);
	return (write_file(b, "image.bin", b->image, b->size,
	    b->image_path) && write_file(b, "header.bin", unit, sizeof(unit),
	    b->header_path));
}

/*
 * The header last: its unit is erased before the image is touched and written
 * once the image is whole, so that no header ever stands over a part of one.
 */
static bool
write_program(board_t *b)
{
#ifdef SMLM_BOARD_SEED_IMAGE_FIRST
	return (change(b, PICOTOOL_WRITE_IMAGE, b->image_path, b->size) &&
	    change(b, PICOTOOL_ERASE_HEADER, NULL, 0) &&
	    change(b, PICOTOOL_WRITE_HEADER, b->header_path,
	    SMLM_SLOT_RP2040_ERASE_BYTES));
#else
	return (change(b, PICOTOOL_ERASE_HEADER, NULL, 0) &&
	    change(b, PICOTOOL_WRITE_IMAGE, b->image_path, b->size) &&
	    change(b, PICOTOOL_WRITE_HEADER, b->header_path,
	    SMLM_SLOT_RP2040_ERASE_BYTES));
#endif
}

static bool
write_slot(board_t *b)
{
	return (b->image != NULL ? write_program(b) :
	    change(b, PICOTOOL_ERASE_HEADER, NULL, 0));
}

static bool
restart(board_t *b)
{
	bool came;

	if (!ask_restart(b, PICOTOOL_RESTART, &came))
		return (false);
	if (!came)
		return (board_fail(b, BOARD_NO_RESTART));
	return (b->device.product != b->out->chip->loader ||
	    board_fail(b, BOARD_BACK_IN_LOADER));
}

/* ---- the report --------------------------------------------------------- */

board_end_t
board_judge(const board_t *b, const smlm_slot_report_t *report)
{
	if (report->slot == 0)
		return (BOARD_UNFIT);
	if (b->image == NULL)
		return (report->slot == SMLM_SLOT_SLOT_STATE_NONE ?
		    BOARD_CLEARED : BOARD_STILL_HOLDS);
	if (report->slot == SMLM_SLOT_SLOT_STATE_NONE)
		return (BOARD_NO_PROGRAM);
	if (report->slot == SMLM_SLOT_SLOT_STATE_FOREIGN)
		return (BOARD_UNREADABLE_SLOT);
#ifndef SMLM_BOARD_SEED_ANOTHER_IMAGE
	/* Seeded fault: without this, another image's lines are shown. */
	if (memcmp(report->digest, b->digest, sizeof(b->digest)) != 0)
		return (BOARD_OTHER_PROGRAM);
#endif
	if (report->failed)
		return (BOARD_FAILED);
	if (report->load == SMLM_SLOT_LINE_KIND_DAMAGED)
		return (BOARD_DAMAGED);
	if (report->load == SMLM_SLOT_LINE_KIND_REFUSED)
		return (BOARD_REFUSED);
	switch (report->app) {
	case SMLM_SLOT_APP_STATE_RUNNING:
		return (BOARD_RUNS);
	case SMLM_SLOT_APP_STATE_ESCALATED:
	case SMLM_SLOT_APP_STATE_STOPPED:
		return (BOARD_PROGRAM_ENDED);
	case SMLM_SLOT_APP_STATE_ADMITTED:
	case SMLM_SLOT_APP_STATE_RESTARTING:
		break;
	}
	return (BOARD_NOT_STARTED);
}

/* Whether the report gives the command's program a heap that no load of it gives. */
static bool
has_false_heap(const board_t *b, const smlm_slot_report_t *report)
{
	if (b->image == NULL || report->load != SMLM_SLOT_LINE_KIND_APP ||
	    memcmp(report->digest, b->digest, sizeof(b->digest)) != 0)
		return (false);
#ifdef SMLM_BOARD_SEED_ANY_HEAP
	/* Seeded fault: whatever the board says is shown. */
	return (false);
#else
	return (!shared_heap_can_be(&b->out->program.faults.heap,
	    report->given_heap_bytes));
#endif
}

smlm_slot_reading_t
board_take(const board_t *b, smlm_slot_reader_t *reader, uint8_t byte)
{
	const smlm_slot_reading_t reading = smlm_slot_reader_take(reader, byte);

	return (reading == SMLM_SLOT_READING_WHOLE &&
	    has_false_heap(b, &reader->report) ? SMLM_SLOT_READING_BROKEN :
	    reading);
}

/*
 * Reads the open console until a report decides the command, the console is
 * lost or says nothing whole for QUIET_MS, or the time ends.  Whether it was
 * decided; out->end is then the decision, and before that the best known.
 */
static bool
read_reports(board_t *b, int64_t ends)
{
	const int64_t quiet = board_now(b) + QUIET_MS;
	smlm_slot_reader_t reader;
	uint8_t bytes[256];
	int count;

	smlm_slot_reader_begin(&reader);
	while (board_now(b) < ends && (board_now(b) < quiet ||
	    b->out->end == BOARD_NOT_STARTED)) {
		if (b->host->interrupted(b->host->context)) {
			b->out->end = BOARD_INTERRUPTED;
			return (true);
		}
		count = b->host->read_console(b->host->context, bytes,
		    sizeof(bytes), CONSOLE_READ_MS);
		if (count == BOARD_CONSOLE_LOST)
			return (false);
		for (int i = 0; i < count; i++) {
			switch (board_take(b, &reader, bytes[i])) {
			case SMLM_SLOT_READING_MORE:
			case SMLM_SLOT_READING_BROKEN:
			case SMLM_SLOT_READING_SAID:
				break;
			case SMLM_SLOT_READING_OTHER_FORMAT:
				b->out->identity = reader.report.identity;
				b->out->end = BOARD_OTHER_FORMAT;
				return (true);
			case SMLM_SLOT_READING_WHOLE:
				b->out->report = reader.report;
				b->out->end = board_judge(b, &reader.report);
				if (b->out->end != BOARD_NOT_STARTED)
					return (true);
				break;
			}
		}
	}
	return (false);
}

/*
 * Waits for the restarted board's report.  The firmware writes one each time
 * its console is opened, so a console that gave none whole is opened again.
 * A board that is found in its loader has failed to start.
 */
static bool
hear(board_t *b)
{
	const int64_t ends = board_now(b) + REPORT_MS;
	const usb_device_t *there;
	board_port_t ignored;
	usb_devices_t devices;
	bool decided = false;

	b->out->end = BOARD_NO_CONSOLE;
	while (!decided && board_now(b) < ends) {
		if (!board_list(b, &devices))
			return (false);
		there = at_place(b, &devices);
		if (there != NULL) {
			if (there->product == b->out->chip->loader)
				return (board_fail(b, BOARD_BACK_IN_LOADER));
			if (there->attachment != b->device.attachment)
				return (board_fail(b, BOARD_EXCHANGED));
			if (b->host->open_console(b->host->context,
			    &b->device, &ignored)) {
				if (b->out->end == BOARD_NO_CONSOLE)
					b->out->end = BOARD_SILENT;
				decided = read_reports(b, ends);
				b->host->close_console(b->host->context);
			}
		}
		if (!decided && !board_pause(b, POLL_MS))
			return (false);
	}
	return (b->out->end == BOARD_RUNS || b->out->end == BOARD_CLEARED);
}

/* ---- a program that runs --------------------------------------------------- */

/*
 * What the list of devices says of the board that a program runs on.  A board
 * that was reset, or unplugged and plugged in, has come back as another
 * attachment at its place.
 */
static board_end_t
whereabouts(board_t *b)
{
	const usb_device_t *there;
	usb_devices_t devices;

	if (b->serial)
		return (serial_board_attached(b) ? BOARD_RUNS : BOARD_UNPLUGGED);
	if (!b->host->list(b->host->context, &devices))
		return (BOARD_LOST);
	there = at_place(b, &devices);
	if (there != NULL && there->product == b->out->chip->loader)
		return (BOARD_FELL_BACK);
	if (there != NULL && there->attachment == b->device.attachment)
		return (BOARD_RUNS);
	/* It is off the bus, so its processes' ends are new ones from here on. */
	b->out->was.process_count = 0;
	if (there == NULL || there->product != b->out->chip->running)
		return (BOARD_UNPLUGGED);
	b->device = *there;
	return (BOARD_RUNS);
}

/* Whether the command is to end, with the program left as it is. */
static bool
is_over(const board_t *b)
{
	return (b->host->interrupted(b->host->context) ||
	    !b->host->is_read(b->host->context));
}

/* A board that its chip's ROM loads has one port for a command (rom_board.h). */
static bool
has_one_port(const board_t *b)
{
	return (b->serial && b->where.bridge->rom);
}

static bool
open_console(board_t *b)
{
	board_port_t ignored;

	if (has_one_port(b))
		return (b->port != -1);
	return (b->serial ? serial_board_open(b) :
	    b->host->open_console(b->host->context, &b->device, &ignored));
}

static int
read_console(const board_t *b, uint8_t *bytes, size_t room)
{
	return (b->serial ? b->host->read_port(b->host->context, b->port, bytes,
	    room, CONSOLE_READ_MS) : b->host->read_console(b->host->context,
	    bytes, room, CONSOLE_READ_MS));
}

static void
close_console(board_t *b)
{
	if (b->serial)
		serial_board_close(b);
	else
		b->host->close_console(b->host->context);
}

/*
 * Opens the board's console, which a board that starts again gives late.  The
 * end is known at once of a board in its loader, and of any other when the wait
 * is over.
 */
static bool
open_again(board_t *b)
{
	const int64_t ends = board_now(b) + AGAIN_MS;
	board_end_t where;

	do {
		where = whereabouts(b);
		if (is_over(b)) {
			b->out->end = where == BOARD_RUNS ? BOARD_LEFT : where;
			return (false);
		}
		if (where == BOARD_RUNS && open_console(b))
			return (true);
		if (where == BOARD_FELL_BACK || has_one_port(b))
			break;
		b->host->sleep_ms(b->host->context, POLL_MS);
	} while (board_now(b) < ends);
	/* Why its one port went is not known at once: a reset can take it too. */
	b->out->end = where == BOARD_RUNS || has_one_port(b) ? BOARD_LOST : where;
	return (false);
}

/*
 * Takes each report of the open console.  True when the console is lost and is
 * to be opened again; out->end is otherwise why nothing more is to be heard.
 */
static bool
follow(board_t *b)
{
	board_outcome_t *const o = b->out;
	smlm_slot_reader_t reader;
	board_lines_t lines;
	board_said_t said;
	uint8_t bytes[256];
	int count;

	smlm_slot_reader_begin(&reader);
	board_lines_begin(&lines);
	for (;;) {
		if (is_over(b)) {
			o->end = BOARD_LEFT;
			return (false);
		}
		count = read_console(b, bytes, sizeof(bytes));
		/* The watch was waited for already, and is on no list. */
		if (count == BOARD_CONSOLE_LOST && o->watch) {
			o->end = serial_board_lost(b);
			return (false);
		}
		if (count == BOARD_CONSOLE_LOST)
			return (true);
		for (int i = 0; i < count; i++) {
			if (b->serial && board_lines_take(&lines, bytes[i],
			    &said) && (said.by_watchdog || said.by_button)) {
				o->end = BOARD_FELL_BACK;
				return (false);
			}
			switch (board_take(b, &reader, bytes[i])) {
			case SMLM_SLOT_READING_MORE:
			case SMLM_SLOT_READING_BROKEN:
			case SMLM_SLOT_READING_SAID:
				continue;
			case SMLM_SLOT_READING_OTHER_FORMAT:
				o->identity = reader.report.identity;
				o->end = BOARD_OTHER_FORMAT;
				return (false);
			case SMLM_SLOT_READING_WHOLE:
				break;
			}
			/* Another start's: the processes' ends are new. */
			if (reader.report.number != o->was.number)
				o->was.process_count = 0;
			o->report = reader.report;
			o->end = board_judge(b, &reader.report);
			if (o->end != BOARD_RUNS && o->end != BOARD_NOT_STARTED)
				return (false);
			b->host->fares(b->host->context, &o->program, &o->was,
			    &o->report);
			o->was = o->report;
		}
	}
}

/* ---- the radio of a program that asks for it ------------------------------- */

/*
 * Opens the console anew and takes the reports of the board's program, until one
 * settles the radio, the console is lost or the look is over.  A board that sees
 * its console opened reports then, and otherwise only a change, so the last report
 * says what holds.  False, with *report as it was, when none came.
 */
static bool
look_at_radio(board_t *b, smlm_slot_report_t *report)
{
	const int64_t ends = board_now(b) + LOOK_MS;
	smlm_slot_reader_t reader;
	uint8_t bytes[256];
	bool heard = false;
	board_end_t end;
	int count = 0;

	serial_board_close(b);
	if (whereabouts(b) != BOARD_RUNS || !open_console(b)) {
		b->host->sleep_ms(b->host->context, POLL_MS);
		return (false);
	}
	smlm_slot_reader_begin(&reader);
	while (count != BOARD_CONSOLE_LOST && board_now(b) < ends &&
	    !is_over(b) && !(heard && bluetooth_is_settled(&report->radio))) {
		count = read_console(b, bytes, sizeof(bytes));
		for (int i = 0; i < count; i++) {
			if (board_take(b, &reader, bytes[i]) !=
			    SMLM_SLOT_READING_WHOLE)
				continue;
			end = board_judge(b, &reader.report);
			if (end != BOARD_RUNS && end != BOARD_NOT_STARTED &&
			    end != BOARD_PROGRAM_ENDED)
				continue;
			*report = reader.report;
			heard = true;
		}
	}
	close_console(b);
	return (heard && count != BOARD_CONSOLE_LOST);
}

/*
 * Tells what became of the program's radio, once a report settles it or the wait
 * for that is over; nothing when the person ends the command before, nor of a
 * program that has ended when nobody was told so yet: that comes first.  What the
 * outcome has of the program stays.  That a radio did not start is told only on
 * the word of a report that came last.  Of the watch nothing is told here: its one
 * link is this command's, so no phone finds it before the command has ended.
 */
static void
hear_radio(board_t *b)
{
#ifdef SMLM_BOARD_SEED_RADIO_UNWAITED
	/* Seeded fault: one look has the radio's last word. */
	const int64_t ends = board_now(b);
#else
	const int64_t ends = board_now(b) + (b->radio_waited ? 0 : RADIO_MS);
#endif
	smlm_slot_report_t report = b->out->report;
	bool heard = true, ended;

	/* A look opens the port anew, and the chip with one port has no radio's word. */
	if (!b->out->program.bluetooth.asks || b->out->watch ||
	    has_one_port(b))
		return;
	if (!bluetooth_is_settled(&report.radio)) {
		do {
			heard = look_at_radio(b, &report);
			if (is_over(b))
				return;
		} while (!(heard && bluetooth_is_settled(&report.radio)) &&
		    board_now(b) < ends);
		b->radio_waited = true;
	}
#ifndef SMLM_BOARD_SEED_RADIO_STALE
	/* Seeded fault: without this, a board that went away has said it. */
	if (!heard)
		report.radio = (smlm_slot_radio_t){ .state = 0 };
#endif
	ended = board_judge(b, &report) == BOARD_PROGRAM_ENDED;
	if (!ended || b->out->end == BOARD_PROGRAM_ENDED ||
	    b->out->program.project == NULL)
		b->host->radio(b->host->context, &b->out->program,
		    &report.radio, ended);
}

/*
 * Hears of a program that runs until there is no more to hear.  Each opening
 * of the console brings a report of what holds then, so nothing that still
 * holds is missed between two of them.
 */
static void
stay(board_t *b)
{
	bool again;

	b->host->fares(b->host->context, &b->out->program, &b->out->was,
	    &b->out->report);
	hear_radio(b);
	again = open_again(b);
	/* It was told of the processes, though the console was opened anew. */
	b->out->was = b->out->report;
	while (again) {
		again = follow(b);
		close_console(b);
		again = again && open_again(b);
	}
#ifdef SMLM_BOARD_SEED_LEAVES_STOPPED
	/* Seeded fault: the program is taken away with the command. */
	{
		picotool_command_t erase;
		tool_output_t answer;

		if (picotool_command(&erase, PICOTOOL_ERASE_HEADER, &b->device,
		    NULL, 0))
			(void)b->host->tool(b->host->context, erase.argv,
			    erase.seconds, &answer);
	}
#endif
}

/* The whole command for a chip on USB. */
static bool
usb_board_write(board_t *b)
{
	const bool done = prepare(b) && check_picotool(b) && enter_loader(b) &&
	    identify(b) && write_slot(b) && restart(b) && hear(b);

	if (b->ran && !b->out->changed &&
	    b->device.product == b->out->chip->loader)
		give_back(b);
	return (done);
}

/* The whole command, by the way that the board's chip is loaded. */
static bool
write_board(board_t *b)
{
	if (!b->serial)
		return (usb_board_write(b));
	return (b->where.bridge->rom ? rom_board_write(b) : serial_board_write(b));
}

void
board_write_slot(const board_host_t *host, const board_program_t *program,
    const char *which, board_outcome_t *out)
{
	board_t b = { .host = host, .out = out, .port = -1 };

	*out = (board_outcome_t){ .stop = program == NULL, .which = which };
	if (program != NULL) {
		b.image = program->image;
		b.size = program->size;
		out->program = *program;
		smlm_sha256(b.image, b.size, b.digest);
	}
	if (board_find(&b) && write_board(&b) && out->program.project != NULL)
		stay(&b);
	host->ended(host->context, out);
	/* Of a program that nobody stays with, or that has ended. */
	if (out->end == BOARD_PROGRAM_ENDED ||
	    (out->end == BOARD_RUNS && out->program.project == NULL))
		hear_radio(&b);
	serial_board_close(&b);
}
