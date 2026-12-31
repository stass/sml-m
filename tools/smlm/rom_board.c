/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A board that the loader in its chip's ROM loads (rom_board.h). */

#include <string.h>

#include "board_find.h"
#include "rom_answer.h"
#include "rom_board.h"
#include "rom_command.h"
#include "serial_board.h"

/* Waits, in milliseconds, and the most bytes that are read for one answer. */
enum {
	POLL_MS = 100,
	/* A state of the lines, so that the chip sees each. */
	LINES_MS = 100,
	/* A reset into the loader, the port's way back and the first answer. */
	OPENING_MS = 10000,
	/* One greeting before the next. */
	GREETING_MS = 250,
	/* A command and its answer. */
	ANSWER_MS = 3000,
	/* The erase of one unit, of the longest image's, and of the firmware's. */
	ERASE_UNIT_MS = 5000,
	ERASE_IMAGE_MS = 60000,
	ERASE_FIRMWARE_MS = 120000,
	/* The loader's digest of the firmware's file in flash, which takes it 2 s. */
	DIGEST_MS = 20000,
	/* An installation, from the reset to its last write. */
	INSTALL_MS = 300000,
	/* The firmware's start, its look at the program, and a report. */
	REPORT_MS = 8000,
	/*
	 * Once the command has failed: the look at the firmware where there was none yet,
	 * and the try to have it start.
	 */
	LOOKING_MS = 3000,
	LEAVING_MS = 1000,
	ANSWER_READ = 8192,
	/* A port on which nothing comes for so long has given what was before. */
	QUIET_MS = 200,
};

/*
 * A command's talk with the loader.  ours: the loader is one that smlm may change.
 * leaving: the command is over, and an interrupt no longer ends an exchange.
 * ends: from then on nothing is sent and no answer waited for.
 */
typedef struct talk {
	board_t		*b;
	rom_reader_t	 reader;
	rom_answer_t	 answer;
	rom_command_t	 command;
	rom_program_t	 program;
	bool		 ours;
	bool		 leaving;
	int64_t		 ends;
#ifdef SMLM_BOARD_SEED_EARLY_REPORT
	smlm_slot_reader_t early;
	bool		 is_early;
#endif
} talk_t;

/* What came of a command. */
typedef enum heard {
	HEARD_ANSWER,
	HEARD_REFUSAL,
	HEARD_NOTHING,
	HEARD_INTERRUPT,
	HEARD_LOSS,		/* of the port, which is closed then */
} heard_t;

/* ---- the port --------------------------------------------------------------- */

/* The next byte that comes by then. */
static heard_t
next_byte(talk_t *t, int64_t until, uint8_t *byte)
{
	const board_host_t *const host = t->b->host;
	board_stream_t *const s = &t->b->stream;
	int64_t left;
	int count;

	while (s->at == s->count) {
		if (!t->leaving && host->interrupted(host->context))
			return (HEARD_INTERRUPT);
		if (t->b->port == -1)
			return (HEARD_LOSS);
		left = until - board_now(t->b);
		if (left <= 0)
			return (HEARD_NOTHING);
		count = host->read_port(host->context, t->b->port, s->bytes,
		    sizeof(s->bytes), left < POLL_MS ? (int)left : POLL_MS);
		if (count == BOARD_CONSOLE_LOST) {
			serial_board_close(t->b);
			return (HEARD_LOSS);
		}
		s->at = 0;
		s->count = (size_t)count;
	}
	*byte = s->bytes[s->at++];
	return (HEARD_ANSWER);
}

/*
 * Sends the talk's command and waits for the answer to it, reading no more than
 * ANSWER_READ bytes: bytes that are no answer do not make the wait longer.
 */
static heard_t
exchange(talk_t *t, int ms)
{
	const board_host_t *const host = t->b->host;
	const int64_t now = board_now(t->b);
	const int64_t until = ms < t->ends - now ? now + ms : t->ends;
	const rom_command_t *const c = &t->command;
	heard_t heard = HEARD_ANSWER;
	uint8_t byte;

	if (!t->leaving && host->interrupted(host->context))
		return (HEARD_INTERRUPT);
	if (t->b->port == -1)
		return (HEARD_LOSS);
	if (now >= until)
		return (HEARD_NOTHING);
	if (!host->write_port(host->context, t->b->port, c->bytes, c->count)) {
		serial_board_close(t->b);
		return (HEARD_LOSS);
	}
	for (size_t i = 0; i < ANSWER_READ; i++) {
		heard = next_byte(t, until, &byte);
		if (heard != HEARD_ANSWER)
			return (heard);
		if (!rom_reader_take(&t->reader, byte, &t->answer))
			continue;
#ifndef SMLM_BOARD_SEED_ANY_ANSWER
		/* Seeded fault: without this, another command's answer is taken. */
		if (t->answer.command != c->number)
			continue;
#endif
		if (t->answer.failed)
			return (HEARD_REFUSAL);
		return (t->answer.count >= c->gives ? HEARD_ANSWER :
		    HEARD_REFUSAL);
	}
	return (HEARD_NOTHING);
}

/* How the command ends that heard anything but an answer. */
static bool
fail_heard(talk_t *t, heard_t heard)
{
	board_t *const b = t->b;

	switch (heard) {
	case HEARD_INTERRUPT:
		return (board_fail(b, BOARD_INTERRUPTED));
	case HEARD_LOSS:
		return (board_fail(b, BOARD_PORT_LOST));
	case HEARD_ANSWER:
	case HEARD_REFUSAL:
	case HEARD_NOTHING:
		break;
	}
	return (board_fail(b, b->out->changed ? BOARD_WRITE_FAILED : BOARD_UNREAD));
}

/* The talk's command, which has to be answered. */
static bool
ask(talk_t *t, int ms)
{
	const heard_t heard = exchange(t, ms);

	return (heard == HEARD_ANSWER || fail_heard(t, heard));
}

/*
 * The states of the lines DTR and RTS that reset the chip: the first line alone sets
 * the flag with which a reset leads to the loader, the second alone resets, and with
 * neither the flag is cleared.
 */
typedef struct lines {
	bool	dtr;
	bool	rts;
} lines_t;

static const lines_t	to_loader[] = {
	{ false, false }, { true, false }, { true, true }, { false, true },
	{ false, false } };
static const lines_t	to_firmware[] = {
	{ false, false }, { false, true }, { false, false } };

/* Puts the port's lines through the states; a port that goes with them is closed. */
static void
move_lines(board_t *b, const lines_t *states, size_t count)
{
	b->out->in_loader = true;
	for (size_t i = 0; i < count && b->port != -1; i++) {
		if (!b->host->set_lines(b->host->context, b->port, states[i].dtr,
		    states[i].rts))
			serial_board_close(b);
		b->host->sleep_ms(b->host->context, LINES_MS);
	}
}

#define	MOVE_LINES(b, states) \
	move_lines((b), (states), sizeof(states) / sizeof((states)[0]))

/* ---- who answers ---------------------------------------------------------------- */

/*
 * Drops what the port has until it is quiet.  A firmware can write anything before
 * the reset, answers of a loader too, and the loader itself writes nothing unasked
 * once it waits.
 */
static heard_t
settle(talk_t *t, int64_t ends)
{
	heard_t heard = HEARD_ANSWER;
	uint8_t byte;

	while (heard == HEARD_ANSWER && board_now(t->b) < ends) {
		heard = next_byte(t, board_now(t->b) + QUIET_MS, &byte);
#ifdef SMLM_BOARD_SEED_EARLY_REPORT
		/* Seeded fault: a report from before the loader's answers counts. */
		t->is_early = t->is_early || (heard == HEARD_ANSWER &&
		    smlm_slot_reader_take(&t->early, byte) == SMLM_SLOT_READING_WHOLE);
#endif
	}
	rom_reader_begin(&t->reader);
	return (heard);
}

/*
 * Greets until a loader answers.  Nothing is written yet, so a port that went with
 * the reset may be opened again at its place: who is there is asked next.
 */
static bool
greet(talk_t *t)
{
	board_t *const b = t->b;
	const int64_t ends = board_now(b) + OPENING_MS;
	bool settled = false;
	heard_t heard;

	while (board_now(b) < ends) {
		if (b->port == -1) {
			settled = false;
			b->stream.at = b->stream.count = 0;
			if (!serial_board_attached(b) || !serial_board_open(b)) {
				if (!board_pause(b, POLL_MS))
					return (false);
				continue;
			}
		}
		if (settled) {
			rom_command_greet(&t->command);
			heard = exchange(t, GREETING_MS);
			if (heard == HEARD_ANSWER)
				return (true);
		} else {
			heard = settle(t, ends);
			settled = heard == HEARD_NOTHING;
		}
		if (heard == HEARD_INTERRUPT)
			return (fail_heard(t, heard));
		/* A port that goes each time it is opened takes no time by itself. */
		if (heard == HEARD_LOSS && !board_pause(b, POLL_MS))
			return (false);
	}
	return (board_fail(b, b->port == -1 ? BOARD_PORT_LOST : BOARD_NO_ANSWER));
}

/* The chip is none that smlm changes, whatever it has in flash. */
static bool
fail_other(talk_t *t, board_end_t end)
{
	t->b->out->firmware = BOARD_FIRMWARE_OTHERS;
	return (board_fail(t->b, end));
}

/*
 * Whether the chip is one that smlm loads.  A loader that refuses to say may have taken
 * the question for another, so it is asked twice.
 */
static bool
is_loadable(talk_t *t)
{
	heard_t heard = HEARD_REFUSAL;
	rom_chip_t chip;

	for (int i = 0; i < 2 && heard == HEARD_REFUSAL; i++) {
		rom_command_ask_chip(&t->command);
		heard = exchange(t, ANSWER_MS);
	}
	if (heard == HEARD_REFUSAL)
		return (fail_other(t, BOARD_OTHER_CHIP));
	if (heard != HEARD_ANSWER)
		return (fail_heard(t, heard));
	chip = rom_chip_read(t->answer.bytes);
	t->b->out->chip_number = chip.number;
	if (!chip.is_esp32s3)
		return (fail_other(t, BOARD_OTHER_CHIP));
	if (chip.restricted)
		return (fail_other(t, BOARD_RESTRICTED));
	if (chip.sealed)
		return (fail_other(t, BOARD_SEALED));
	t->ours = true;
	return (true);
}

static bool
operate(talk_t *t, const rom_operation_t *operation, int ms)
{
	for (unsigned step = 0;
	    rom_command_register(&t->command, operation, step); step++)
		if (!ask(t, ms))
			return (false);
	return (true);
}

/* The board with that name, or 0. */
static smlm_slot_esp32s3_board_t
board_named(const char *name)
{
	smlm_slot_esp32s3_board_info_t info;

#define	MATCH(member, text)						\
	if (smlm_slot_esp32s3_board_lookup((member), &info) &&		\
	    strcmp(info.words, name) == 0)				\
		return (member);
	SMLM_SLOT_ESP32S3_BOARD_LIST(MATCH)
#undef	MATCH
	return ((smlm_slot_esp32s3_board_t)0);
}

static bool
attach(talk_t *t)
{
	rom_command_attach(&t->command);
	return (ask(t, ANSWER_MS));
}

static bool
is_erased(const uint8_t *bytes, size_t count)
{
	for (size_t i = 0; i < count; i++)
		if (bytes[i] != SMLM_SLOT_ERASED_BYTE)
			return (false);
	return (true);
}

/*
 * Sees whether an installation left a part of a firmware.  It erases the first unit
 * before anything else and writes it last, page behind page, so after a cut the last page
 * there is still erased, which it is in no file that smlm installs.
 */
static bool
see_firmware(talk_t *t)
{
	enum { PAGE_PARTS = SMLM_SLOT_ESP32S3_WRITE_BYTES / ROM_ANSWER_BYTES };
	bool erased = true;

	for (unsigned i = PAGE_PARTS; i > 0; i--) {
		rom_command_read_first_unit(&t->command, ROM_FIRST_UNIT_PARTS - i);
		if (!ask(t, ANSWER_MS))
			return (false);
		erased = erased && is_erased(t->answer.bytes, ROM_ANSWER_BYTES);
	}
#ifdef SMLM_BOARD_SEED_CUT_UNSEEN
	/* Seeded fault: what an installation left in part is taken for a firmware. */
	erased = false;
#endif
	t->b->out->firmware = erased ? BOARD_FIRMWARE_CUT :
	    BOARD_FIRMWARE_WRITTEN;
	return (true);
}

/*
 * From a loader that answers to one that is left in peace, on a chip that smlm may
 * change, whose firmware was seen.
 */
static bool
meet(talk_t *t)
{
	return ((t->ours || is_loadable(t)) &&
	    operate(t, &rom_end_watchdog, ANSWER_MS) &&
	    operate(t, &rom_feed_watchdog, ANSWER_MS) && attach(t) && see_firmware(t));
}

static bool
tell_size(talk_t *t, smlm_slot_esp32s3_board_t board)
{
	rom_command_size(&t->command, board);
	return (ask(t, ANSWER_MS));
}

/* Reads who the board is, and tells the loader the size of its flash. */
static bool
identify(talk_t *t)
{
	board_t *const b = t->b;
	smlm_slot_identity_t *const identity = &b->out->identity;
	uint8_t line[ROM_IDENTITY_PARTS * ROM_ANSWER_BYTES];
	smlm_slot_esp32s3_board_t board;

	if (b->out->firmware == BOARD_FIRMWARE_CUT)
		return (board_fail(b, BOARD_EMPTY_LOADER));
	for (unsigned i = 0; i < ROM_IDENTITY_PARTS; i++) {
		rom_command_read_identity(&t->command, i);
		if (!ask(t, ANSWER_MS))
			return (false);
		memcpy(line + i * ROM_ANSWER_BYTES, t->answer.bytes,
		    ROM_ANSWER_BYTES);
	}
	if (!smlm_slot_read_identity(line, sizeof(line), identity))
		return (board_fail(b, BOARD_EMPTY_LOADER));
	if (identity->format != SMLM_SLOT_FORMAT)
		return (board_fail(b, BOARD_OTHER_FORMAT));
	board = board_named(identity->board.untrusted);
	if (board == 0)
		return (board_fail(b, BOARD_UNKNOWN));
	if (!tell_size(t, board))
		return (false);
	b->host->found(b->host->context, identity, false);
	return (true);
}

/* ---- the slot ------------------------------------------------------------------- */

/* One change of the slot; holds is what the board holds while it is under way. */
static bool
change(talk_t *t, rom_change_t which, uint32_t block, board_holds_t holds, int ms)
{
	if (!rom_command_change(&t->command, which, &t->program, block))
		return (board_fail(t->b, BOARD_TOO_LARGE));
	t->b->out->changed = true;
	t->b->out->holds = holds;
	return (ask(t, ms));
}

/* One of the reads of flash, which gives its range's part of that number. */
typedef void	read_part_t(rom_command_t *out, unsigned part);

/* Flash does not hold what the command wrote to it. */
static bool
fail_memory(talk_t *t)
{
	t->b->out->memory_failed = true;
	return (board_fail(t->b, BOARD_WRITE_FAILED));
}

/* Whether the count parts of an erase unit read as they stand in bytes. */
static bool
reads_as(talk_t *t, read_part_t *read_part, const uint8_t *bytes, unsigned count)
{
	for (unsigned i = 0; i < count; i++) {
		read_part(&t->command, i);
		if (!ask(t, ANSWER_MS))
			return (false);
		if (memcmp(t->answer.bytes, bytes + (size_t)i * ROM_ANSWER_BYTES,
		    ROM_ANSWER_BYTES) != 0)
			return (fail_memory(t));
	}
	return (true);
}

static bool
erase_header(talk_t *t)
{
	uint8_t unit[SMLM_SLOT_ESP32S3_ERASE_BYTES];

	memset(unit, SMLM_SLOT_ERASED_BYTE, sizeof(unit));
	if (!change(t, ROM_ERASE_HEADER, 0, BOARD_HOLDS_EARLIER_OR_NONE,
	    ERASE_UNIT_MS) ||
	    !reads_as(t, rom_command_read_header, unit, ROM_HEADER_PARTS))
		return (false);
	t->b->out->holds = BOARD_HOLDS_NONE;
	return (true);
}

static bool
write_image(talk_t *t)
{
	const uint32_t blocks = (uint32_t)((t->program.size + ROM_BLOCK_BYTES - 1) /
	    ROM_BLOCK_BYTES);

	if (!change(t, ROM_ERASE_IMAGE, 0, BOARD_HOLDS_NONE, ERASE_IMAGE_MS))
		return (false);
	for (uint32_t i = 0; i < blocks; i++)
		if (!change(t, ROM_WRITE_IMAGE, i, BOARD_HOLDS_NONE, ANSWER_MS))
			return (false);
	return (true);
}

static bool
write_header(talk_t *t)
{
	uint8_t unit[SMLM_SLOT_ESP32S3_ERASE_BYTES];

	rom_header_unit(&t->program, unit);
	if (!change(t, ROM_ERASE_FOR_HEADER, 0, BOARD_HOLDS_NONE, ERASE_UNIT_MS) ||
	    !change(t, ROM_WRITE_HEADER, 0, BOARD_HOLDS_NEW_OR_NONE, ANSWER_MS) ||
	    !reads_as(t, rom_command_read_header, unit, ROM_HEADER_PARTS))
		return (false);
	t->b->out->holds = BOARD_HOLDS_NEW;
	return (true);
}

/*
 * The header last: its unit is erased, and read back so, before the image is touched,
 * and written once the image is whole.
 */
static bool
write_slot(talk_t *t)
{
	if (t->b->image == NULL)
		return (erase_header(t));
#ifdef SMLM_BOARD_SEED_IMAGE_BEFORE_ERASE
	return (write_image(t) && erase_header(t) && write_header(t));
#else
	return (erase_header(t) && write_image(t) && write_header(t));
#endif
}

/* ---- the firmware ------------------------------------------------------------------ */

/* A step of an installation, whose commands each have so long. */
static bool
install(talk_t *t, rom_install_t step, const rom_firmware_t *firmware, int ms)
{
	for (uint32_t block = 0;
	    rom_command_install(&t->command, step, firmware, block); block++) {
		t->b->out->changed = true;
		if (!ask(t, ms))
			return (false);
	}
	return (true);
}

/* Compares the range of the file with flash, by the digest that the loader makes. */
static bool
compare(talk_t *t, const rom_firmware_t *firmware, rom_compared_t range)
{
	uint8_t digest[MD5_TEXT_BYTES];

	rom_firmware_digest(firmware, range, digest);
	rom_command_digest(&t->command, range);
	if (!ask(t, DIGEST_MS))
		return (false);
#ifndef SMLM_BOARD_SEED_ANY_DIGEST
	/* Seeded fault: without this, the loader's digest is taken whatever it is. */
	if (memcmp(t->answer.bytes, digest, sizeof(digest)) != 0)
		return (fail_memory(t));
#endif
	return (true);
}

static bool
erase_first_unit(talk_t *t, const rom_firmware_t *firmware)
{
	uint8_t unit[SMLM_SLOT_ESP32S3_ERASE_BYTES];

	memset(unit, SMLM_SLOT_ERASED_BYTE, sizeof(unit));
	return (install(t, ROM_ERASE_FIRST_UNIT, firmware, ERASE_UNIT_MS) &&
	    reads_as(t, rom_command_read_first_unit, unit, ROM_FIRST_UNIT_PARTS));
}

static bool
write_rest(talk_t *t, const rom_firmware_t *firmware)
{
	return (install(t, ROM_ERASE_REST, firmware, ERASE_FIRMWARE_MS) &&
	    install(t, ROM_WRITE_REST, firmware, ANSWER_MS) &&
	    compare(t, firmware, ROM_COMPARED_REST));
}

/*
 * The bound of the installation ends here: one that is so far is not cut in its last
 * write by the clock, and each command left has its own deadline.
 */
static bool
write_first_unit(talk_t *t, const rom_firmware_t *firmware)
{
	t->ends = INT64_MAX;
	return (install(t, ROM_ERASE_FOR_FIRST_UNIT, firmware, ERASE_UNIT_MS) &&
	    install(t, ROM_WRITE_FIRST_UNIT, firmware, ANSWER_MS));
}

/*
 * The first unit last: the chip starts nothing while it is erased, so it is erased
 * before anything else is touched, and written once all behind it is the file's.
 */
static bool
write_firmware(talk_t *t, const rom_firmware_t *firmware)
{
#ifdef SMLM_BOARD_SEED_FIRST_UNIT_FIRST
	return (erase_first_unit(t, firmware) && write_first_unit(t, firmware) &&
	    write_rest(t, firmware) && compare(t, firmware, ROM_COMPARED_WHOLE));
#else
	return (erase_first_unit(t, firmware) && write_rest(t, firmware) &&
	    write_first_unit(t, firmware) && compare(t, firmware, ROM_COMPARED_WHOLE));
#endif
}

/* ---- the start --------------------------------------------------------------------- */

/*
 * Has the chip start its firmware.  The answer to the operation is the loader's last:
 * what the port gives behind it the firmware wrote, or the ROM on the way there.  A
 * loader that smlm may not change is left by the lines alone.
 */
static bool
start(talk_t *t, int ms)
{
	const bool cleared = !t->ours || operate(t, &rom_clear_flag, ms);

	if (cleared || t->leaving)
		MOVE_LINES(t->b, to_firmware);
	return (cleared);
}

/* Whether the loader answers where the firmware's report was due. */
static bool
is_in_loader(talk_t *t)
{
	rom_reader_begin(&t->reader);
	rom_command_greet(&t->command);
	return (exchange(t, GREETING_MS) == HEARD_ANSWER);
}

/*
 * A look at the firmware for a command that failed before it had one.  A chip that then
 * stays in its loader is left there in peace: its watchdogs would end that.
 */
static void
look(talk_t *t)
{
	t->ends = board_now(t->b) + LOOKING_MS;
	(void)settle(t, t->ends);
	while (t->b->port != -1 && board_now(t->b) < t->ends)
		if (is_in_loader(t)) {
			(void)meet(t);
			break;
		}
}

/*
 * After a failure: has the chip start its firmware, unless that may be a part of one.
 * How the command ended stays as it was.
 */
static void
leave(talk_t *t)
{
	board_outcome_t *const o = t->b->out;
	const board_end_t end = o->end;

	t->leaving = true;
	if (o->firmware == BOARD_FIRMWARE_UNSEEN)
		look(t);
	t->ends = INT64_MAX;
	if (o->firmware == BOARD_FIRMWARE_WRITTEN || o->firmware == BOARD_FIRMWARE_OTHERS)
		(void)start(t, LEAVING_MS);
	o->end = end;
}

/* Takes a whole report as the command's; true when it decides. */
static bool
take_report(talk_t *t, const smlm_slot_report_t *report)
{
	board_outcome_t *const o = t->b->out;

	o->report = *report;
	o->in_loader = false;
	o->end = board_judge(t->b, report);
	return (o->end != BOARD_NOT_STARTED);
}

/*
 * Waits for the firmware's report of the program.  The bytes that came behind the
 * loader's last answer are still in the board's stream, and are read first.
 */
static bool
hear(talk_t *t)
{
	board_outcome_t *const o = t->b->out;
	const int64_t ends = board_now(t->b) + REPORT_MS;
	const smlm_slot_report_t *const report = &t->b->stream.reader.report;
	board_heard_t heard;

	o->end = BOARD_START_UNSEEN;
	board_reader_begin(t->b);
#ifdef SMLM_BOARD_SEED_EARLY_REPORT
	if (t->is_early && take_report(t, &t->early.report))
		return (o->end == BOARD_RUNS);
#endif
	/* The port may have gone with the last word to the loader. */
	if (!board_console_is_open(t->b))
		return (false);
	while ((heard = board_listen(t->b, ends)) == BOARD_HEARD_REPORT)
		if (take_report(t, report))
			return (o->end == BOARD_RUNS);
	if (heard == BOARD_HEARD_OTHER_FORMAT)
		return (board_fail(t->b, BOARD_OTHER_FORMAT));
	if (heard == BOARD_HEARD_END)
		return (board_fail(t->b, BOARD_INTERRUPTED));
	if (heard == BOARD_HEARD_NOTHING && o->end == BOARD_START_UNSEEN &&
	    is_in_loader(t))
		o->end = BOARD_STAYED_IN_LOADER;
	return (false);
}

/* ---- the command ----------------------------------------------------------------- */

/* Opens the port; one that does not open is told as the search tells it. */
static bool
open_port(board_t *b)
{
	board_outcome_t *const o = b->out;
	board_port_t port;

	b->port = b->host->open_port(b->host->context, &b->where, &port);
	if (b->port != -1)
		return (true);
	memcpy(port.path_untrusted, b->where.path_untrusted, SERIAL_PORT_PATH);
	port.baud = b->where.bridge->baud;
	/* The search left room for each port, and this one is not among them. */
	o->ports[o->port_count++] = port;
	return (board_fail(b, BOARD_UNOPENED));
}

/* From the reset into the loader to one that was met. */
static bool
enter_loader(talk_t *t)
{
	MOVE_LINES(t->b, to_loader);
	return (greet(t) && meet(t));
}

/* From the reset into the loader to the header's last read. */
static bool
load(talk_t *t)
{
	return (enter_loader(t) && identify(t) && write_slot(t));
}

bool
rom_board_write(board_t *b)
{
	talk_t talk = { .b = b, .program = { b->image, b->size, { 0 } },
	    .ends = INT64_MAX };
	bool done;

	b->out->rom = true;
	memcpy(talk.program.digest, b->digest, sizeof(talk.program.digest));
	if (b->image != NULL && b->size > b->out->capacity)
		return (board_fail(b, BOARD_TOO_LARGE));
	if (!open_port(b))
		return (false);
	done = load(&talk);
#ifdef SMLM_BOARD_SEED_LOOKS_AGAIN
	/* Seeded fault: a command whose port went begins anew on what is there. */
	if (!done && b->out->end == BOARD_PORT_LOST) {
		serial_ports_t ports;

		if (b->host->ports(b->host->context, &ports) && ports.count > 0) {
			b->where = ports.items[ports.count - 1];
			done = open_port(b) && load(&talk);
		}
	}
#endif
	if (!done) {
		leave(&talk);
		return (false);
	}
	/* A stop has succeeded: the header is gone for good, however the board starts. */
	if (b->image == NULL) {
		leave(&talk);
		b->out->in_loader = false;
		b->out->end = BOARD_CLEARED;
		return (true);
	}
	if (!start(&talk, ANSWER_MS)) {
		leave(&talk);
		if (b->out->end != BOARD_INTERRUPTED)
			b->out->end = BOARD_START_UNSEEN;
		return (false);
	}
	return (hear(&talk));
}

/* Whether a whole report comes behind the loader's last answer. */
static bool
is_seen_to_start(board_t *b)
{
	board_reader_begin(b);
	return (board_console_is_open(b) &&
	    board_listen(b, board_now(b) + REPORT_MS) == BOARD_HEARD_REPORT);
}

/*
 * What an installation that failed once it had erased leaves is a part of a firmware,
 * and nobody knows what that does: the chip then stays in its loader, where nothing
 * runs.
 */
bool
rom_board_install(board_t *b, const firmware_t *firmware)
{
	const rom_firmware_t file = rom_firmware_of(firmware->bytes);
	talk_t talk = { .b = b, .ends = board_now(b) + INSTALL_MS };

	b->out->rom = true;
	if (!open_port(b))
		return (false);
	if (!enter_loader(&talk) || !tell_size(&talk, firmware->board) ||
	    !write_firmware(&talk, &file)) {
		if (!b->out->changed)
			leave(&talk);
		return (false);
	}
	/* It is installed for good, however the board starts. */
	if (start(&talk, ANSWER_MS) && is_seen_to_start(b))
		b->out->in_loader = false;
	b->out->end = BOARD_INSTALLED;
	return (true);
}
