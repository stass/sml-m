/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A load and an installation through the loader in an ESP32-S3's ROM (rom_board.h), over
 * a desk with two such boards that are a model: each has a flash, a loader that obeys
 * the frames and records every erase, write and register, and a firmware that says at
 * its start what the slot holds.  A command of the loader's can lose the port, the power
 * or its answer.  Time is the desk's own.
 */

#define	_XOPEN_SOURCE	700

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "fuzz_rom_board.h"
#include "line_checks.h"
#include "md5.h"
#include "rom_answer.h"
#include "rom_command.h"
#include "sha256.h"
#include "slot_header.h"
#include "unit.h"

enum {
	UNIT = SMLM_SLOT_ESP32S3_ERASE_BYTES,
	HEADER_AT = SMLM_SLOT_ESP32S3_HEADER_ADDRESS,
	IMAGE_AT = SMLM_SLOT_ESP32S3_IMAGE_ADDRESS,
	CAPACITY = SMLM_SLOT_ESP32S3_CAPACITY,
	SLOT_END = IMAGE_AT + CAPACITY,
	/* Two units past the slot, to see what a wrong range would do. */
	FLASH_BYTES = SLOT_END + 2 * UNIT,
	BOARDS = 2,
	SMALL = 5000,
	/* How much of the firmware's file is not erased, and its blocks behind a unit. */
	FIRMWARE_USED = 3 * UNIT + 100,
	REST_BLOCKS = 2 * UNIT / ROM_BLOCK_BYTES + 1,
	FIRST_BLOCKS = UNIT / ROM_BLOCK_BYTES,
	/*
	 * The commands of its installation, by their numbers from 0: a greeting, the
	 * question for the chip, six writes of registers, one about the flash, the reading of
	 * the first unit's last page and one more about the flash go ahead.
	 */
	PAGE = SMLM_SLOT_ESP32S3_WRITE_BYTES,
	PAGE_PARTS = PAGE / ROM_ANSWER_BYTES,
	AT_ERASE_FIRST = 10 + PAGE_PARTS,
	AT_ERASE_REST = AT_ERASE_FIRST + 1 + ROM_FIRST_UNIT_PARTS,
	AT_COMPARE_REST = AT_ERASE_REST + 1 + REST_BLOCKS,
	AT_ERASE_AGAIN = AT_COMPARE_REST + 1,
	AT_COMPARE_WHOLE = AT_ERASE_AGAIN + 1 + FIRST_BLOCKS,
	AT_START = AT_COMPARE_WHOLE + 1,
	CUTS = 64,
	OUT_BYTES = 65536,
	CHANGES = 1024,
	/* More commands than any load or installation here has. */
	NEVER = 1 << 20,
	WRITES = 8,
	/* When nobody reads what smlm says any more. */
	LEFT_AT = 300000,
};

#define	NAME		"ESP32-S3 in QEMU"
#define	IDENTITY	"smlmicro 00000002 0.1 " NAME "\n"

/* What happens at the command whose turn it is. */
typedef enum fault {
	FAULT_NONE,
	FAULT_PORT,		/* the port goes, before the command */
	FAULT_PORT_AFTER,	/* and behind its work */
	FAULT_POWER,		/* so does the power, in the middle of its work */
	FAULT_SILENT,		/* it does nothing and says nothing */
	FAULT_UNANSWERED,	/* its work is done and nobody says so */
	FAULT_REFUSED,
	FAULT_RESET,		/* a press of RESET */
	FAULT_INTERRUPT,	/* the person's */
	FAULTS,
} fault_t;

typedef enum mode {
	MODE_FIRMWARE,
	MODE_LOADER,
} chip_mode_t;

typedef struct change {
	bool		erases;
	uint32_t	from;
	uint32_t	to;
} change_t;

typedef struct model {
	uint8_t		flash[FLASH_BYTES];
	chip_mode_t		mode;
	bool		flag;
	bool		buttons;	/* a reset by the lines stays in the loader */
	bool		attached;	/* to the computer */
	bool		open;
	bool		mute;		/* the firmware says nothing */
	bool		leaves;		/* the port, with each reset by the lines */
	int64_t		back_at;
	uint8_t		chip[ROM_CHIP_BYTES];
	bool		knows_chip;
	bool		names_once;	/* and refuses to say it again */
	bool		noisy;		/* another answer before each */
	bool		wears;		/* a bit of the header's unit stays 0 */
	bool		fades;		/* one goes there with the last write of all */
	int		slow_ms;	/* for each command but a greeting */
	size_t		digest_bytes;	/* that its loader gives of a digest */
	bool		busy;		/* another program has the port */
	bool		started_part;	/* a part of the firmware that is installed */
	int		cut_starts;	/* by the lines, of what a cut installation left */
	bool		first_ended;	/* the watchdog that a reset leaves running */
	bool		second_fed;	/* and the other one, by itself */
	bool		drops;		/* the port goes once, behind the first report */
	const char	*says;		/* the report, in place of the true one */
	const char	*speaks;	/* in the report, and past a zero byte behind it */

	/* The frame that comes in, and what goes out. */
	uint8_t		frame[ROM_COMMAND_BYTES];
	size_t		count;
	bool		escaped;
	uint8_t		out[OUT_BYTES];
	size_t		out_at;
	size_t		out_count;
	uint32_t	at;		/* the next block's place */
	uint32_t	expected;	/* its number */

	/* What it saw. */
	int		commands;
	int		opens;
	int		greetings;
	int		reads;		/* of flash */
	int		digests;
	uint32_t	digested[2][2];	/* the first two's address and length */
	int		registers;
	uint32_t	writes[WRITES][3];	/* address, value, mask */
	uint32_t	flash_size;
	change_t	changes[CHANGES];
	size_t		change_count;
} model_t;

typedef struct desk {
	model_t		boards[BOARDS];
	size_t		board_count;
	int64_t		now;
	bool		interrupted;
	int		fault_at;
	fault_t		fault;
	int		refused_at;	/* a command that is refused besides */
	const char	*which;
	bool		installs;
	int		chooses;	/* the person: a number, below 0 none, 0 is absent */
	bool		terminal;	/* another program has a micro:bit's port */
	const project_t	*project;
	int		fares;
	int		runs;
	char		text[512];	/* what says() is told */
	board_outcome_t	outcome;
	char		words[4096];
} desk_t;

static desk_t	*desk;

/* The file that is installed. */
static uint8_t	firmware[FIRMWARE_FILE_BYTES];

static const serial_bridge_t	*
bridge(void)
{
	return (&serial_bridge_of_rom);
}

/* ---- the board ----------------------------------------------------------------- */

static uint32_t
word(const uint8_t *b)
{
	return (b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 |
	    (uint32_t)b[3] << 24);
}

static void
give(model_t *m, const void *bytes, size_t count)
{
	if (!m->open || m->out_count + count > OUT_BYTES)
		return;
	memcpy(m->out + m->out_count, bytes, count);
	m->out_count += count;
}

static void
answer(model_t *m, uint8_t command, bool failed, const uint8_t *bytes, size_t count)
{
	uint8_t raw[8 + ROM_ANSWER_BYTES + 4] = { 1, command,
	    (uint8_t)(count + 4), 0 };
	const uint8_t mark = ROM_FRAME_MARK;

	if (count > 0)
		memcpy(raw + 8, bytes, count);
	raw[8 + count] = failed;
	raw[8 + count + 1] = failed ? 5 : 0;
	give(m, &mark, 1);
	for (size_t i = 0; i < 8 + count + 4; i++) {
		if (raw[i] == ROM_FRAME_MARK)
			give(m, (uint8_t[]){ ROM_FRAME_ESCAPE, ROM_FRAME_FOR_MARK }, 2);
		else if (raw[i] == ROM_FRAME_ESCAPE)
			give(m, (uint8_t[]){ ROM_FRAME_ESCAPE, ROM_FRAME_FOR_ESCAPE }, 2);
		else
			give(m, &raw[i], 1);
	}
	give(m, &mark, 1);
}

typedef enum slot_holds {
	HOLDS_NONE,
	HOLDS_WHOLE,
	HOLDS_DAMAGED,		/* a whole header, and not its image */
} slot_holds_t;

/* What a start of the firmware would find. */
static slot_holds_t
slot_of(const model_t *m, smlm_slot_program_t *program)
{
	uint8_t digest[SMLM_SHA256_BYTES];

	if (smlm_slot_read_header(m->flash + HEADER_AT, UNIT, CAPACITY, program) !=
	    SMLM_SLOT_SLOT_STATE_PRESENT)
		return (HOLDS_NONE);
	smlm_sha256(m->flash + IMAGE_AT, program->length, digest);
	if (memcmp(digest, program->digest, sizeof(digest)) == 0)
		return (HOLDS_WHOLE);
	/* A header whose write was cut has the end of its digest erased. */
	memset(digest, 0xFF, sizeof(digest));
	return (memcmp(program->digest + 16, digest, 16) == 0 ? HOLDS_NONE :
	    HOLDS_DAMAGED);
}

/* The firmware's report, which it makes again and again; once is enough here. */
static void
report(model_t *m)
{
	smlm_slot_program_t program;
	char text[640], digest[2 * SMLM_SHA256_BYTES + 1];
	slot_holds_t holds;

	if (m->mute)
		return;
	if (m->says != NULL) {
		give(m, m->says, strlen(m->says));
		return;
	}
	holds = slot_of(m, &program);
	if (holds == HOLDS_NONE) {
		give(m, "\n" IDENTITY "none\nend\n", strlen("\n" IDENTITY "none\nend\n"));
		return;
	}
	for (size_t i = 0; i < SMLM_SHA256_BYTES; i++)
		(void)snprintf(digest + 2 * i, 3, "%02x", program.digest[i]);
	(void)snprintf(text, sizeof(text), "\n" IDENTITY "present %s\n%s\n%send\n%s",
	    digest, holds == HOLDS_WHOLE ? "app running 00000000" : "damaged",
	    m->speaks != NULL ? m->speaks : "",
	    m->speaks != NULL ? m->speaks + strlen(m->speaks) + 1 : "");
	give(m, text, strlen(text));
}

/*
 * The chip's ROM, which starts whatever has a boot image's mark at its beginning.  A
 * part of the file that is installed says nothing, and is noted.
 */
static void
start_firmware(model_t *m)
{
	const bool starts = m->flash[0] == firmware[0];

	if (desk->installs && !starts)
		return;
	if (desk->installs && memcmp(m->flash, firmware, sizeof(firmware)) != 0) {
		m->started_part = true;
		return;
	}
	report(m);
}

static void
restart(model_t *m, bool into_loader)
{
	m->mode = into_loader ? MODE_LOADER : MODE_FIRMWARE;
	m->first_ended = m->second_fed = false;
	m->count = 0;
	m->escaped = false;
	if (into_loader)
		give(m, "ESP-ROM\r\nwaiting for download\r\n", 31);
	else
		start_firmware(m);
}

static void
change_flash(model_t *m, bool erases, uint32_t from, uint32_t count,
    const uint8_t *bytes)
{
	const uint32_t to = from + count;

	if (m->change_count < CHANGES)
		m->changes[m->change_count++] = (change_t){ erases, from, to };
	for (uint32_t i = from; i < to && i < FLASH_BYTES; i++)
		m->flash[i] = erases ? 0xFF : m->flash[i] & bytes[i - from];
	if (m->wears && from <= HEADER_AT + 100 && to > HEADER_AT + 100)
		m->flash[HEADER_AT + 100] &= 0xFE;
	if (m->fades && !erases && to == UNIT)
		m->flash[HEADER_AT + 100] &= 0xFE;
}

/* The command's work; half: the power goes in the middle of it.  False: refused. */
static bool
obey(model_t *m, uint8_t command, const uint8_t *data, size_t count, uint8_t check,
    bool half)
{
	uint8_t sum = 0xEF;
	uint32_t from, size;

	switch (command) {
	case 0x02:
		size = word(data);
		from = word(data + 12);
		m->at = from;
		m->expected = 0;
		if (count != 20 || word(data + 8) != ROM_BLOCK_BYTES)
			return (false);
		change_flash(m, true, from, half ? size / 2 : size, NULL);
		return (true);
	case 0x03:
		size = word(data);
		for (size_t i = 16; i < count; i++)
			sum ^= data[i];
		if (count != 16 + size || sum != check || word(data + 4) !=
		    m->expected)
			return (false);
		change_flash(m, false, m->at, half ? 20 : size, data + 16);
		m->expected++;
		m->at += size;
		return (true);
	case 0x09:
		for (size_t i = 0; i < 3 && m->registers < WRITES; i++)
			m->writes[m->registers][i] = word(data + 4 * i);
		m->registers++;
		if (word(data) == 0x6000812C && word(data + 8) == 1)
			m->flag = word(data + 4) != 0;
		m->first_ended = m->first_ended || word(data) == 0x60008098;
		m->second_fed = m->second_fed || word(data) == 0x600080B4;
		return (count == 16);
	case 0x0B:
		m->flash_size = word(data + 4);
		return (count == 24);
	case 0x08:
	case 0x0D:
	case 0x14:
		return (true);
	case 0x0E:
		m->reads++;
		return (true);
	case 0x13:
		for (size_t i = 0; i < 2 && m->digests < 2; i++)
			m->digested[m->digests][i] = word(data + 4 * i);
		m->digests++;
		return (count == 16 && word(data + 8) == 0 && word(data + 12) == 0);
	}
	/* No other command is ever to come. */
	abort();
}

/* A whole frame: the loader does as it says, unless it is the fault's turn. */
static void
take_frame(model_t *m)
{
	const uint8_t *const data = m->frame + 8;
	const uint8_t command = m->frame[1];
	const size_t count = m->count - 8;
	uint8_t digest[MD5_TEXT_BYTES];
	const bool counts = m == &desk->boards[0];
	const int at = counts ? m->commands++ : -1;
	const fault_t fault = !counts ? FAULT_NONE : at == desk->fault_at ? desk->fault :
	    at == desk->refused_at ? FAULT_REFUSED : FAULT_NONE;
	bool good;

	if (command == 0x08)
		m->greetings++;
	else
		desk->now += m->slow_ms;
	if (fault == FAULT_PORT || fault == FAULT_RESET || fault == FAULT_SILENT) {
		if (fault == FAULT_PORT)
			m->attached = false;
		else if (fault == FAULT_RESET)
			restart(m, false);
		return;
	}
	if (fault == FAULT_REFUSED) {
		answer(m, command, true, NULL, 0);
		return;
	}
	good = obey(m, command, data, count, m->frame[4], fault == FAULT_POWER);
	if (fault == FAULT_POWER || fault == FAULT_PORT_AFTER) {
		m->attached = false;
		restart(m, false);
		return;
	}
	if (fault == FAULT_INTERRUPT)
		desk->interrupted = true;
	if (fault == FAULT_UNANSWERED)
		return;
	/* A stale answer, of a read, to be passed over. */
	if (m->noisy)
		answer(m, command == 0x0E ? 0x0A : 0x0E, false,
		    (uint8_t[ROM_ANSWER_BYTES]){ 1 }, ROM_ANSWER_BYTES);
	if (command == 0x0E)
		answer(m, command, false, m->flash + word(data), word(data + 4));
	else if (command == 0x13) {
		md5_text(m->flash + word(data), word(data + 4), digest);
		answer(m, command, false, digest, m->digest_bytes);
	} else if (command == 0x14) {
		answer(m, command, !m->knows_chip, m->chip,
		    m->knows_chip ? sizeof(m->chip) : 0);
		m->knows_chip = m->knows_chip && !m->names_once;
	} else
		for (int i = 0; i < (command == 0x08 ? 8 : 1); i++)
			answer(m, command, !good, NULL, 0);
}

static void
hear_byte(model_t *m, uint8_t byte)
{
	if (byte == ROM_FRAME_MARK) {
		if (m->count >= 8 && m->mode == MODE_LOADER &&
		    m->count - 8 == (m->frame[2] | (size_t)m->frame[3] << 8))
			take_frame(m);
		m->count = 0;
		m->escaped = false;
	} else if (byte == ROM_FRAME_ESCAPE) {
		m->escaped = true;
	} else if (m->count < sizeof(m->frame)) {
		if (m->escaped)
			byte = byte == ROM_FRAME_FOR_MARK ? ROM_FRAME_MARK :
			    ROM_FRAME_ESCAPE;
		m->escaped = false;
		m->frame[m->count++] = byte;
	}
}

/* ---- the computer --------------------------------------------------------------- */

static bool
list_devices(void *context, usb_devices_t *out)
{
	(void)context;
	out->count = 0;
	return (true);
}

static bool
is_attached(model_t *m)
{
	if (!m->attached && m->back_at != 0 && desk->now >= m->back_at) {
		m->attached = true;
		m->back_at = 0;
	}
	return (m->attached);
}

static bool
list_ports(void *context, serial_ports_t *out)
{
	(void)context;
	out->count = 0;
	for (size_t i = 0; i < desk->board_count; i++) {
		serial_port_t *const port = &out->items[out->count];

		if (!is_attached(&desk->boards[i]))
			continue;
		*port = (serial_port_t){ .attachment = i + 1, .bridge = bridge() };
		(void)snprintf(port->place, sizeof(port->place), "20-%zu", i + 1);
		(void)snprintf(port->path_untrusted, sizeof(port->path_untrusted),
		    "/dev/cu.usbmodem%zu", i + 1);
		out->count++;
	}
	if (desk->terminal)
		out->items[out->count++] = (serial_port_t){
		    .attachment = BOARDS + 1, .place = "20-9",
		    .bridge = serial_bridge_of(0x0D28, 0x0204),
		    .path_untrusted = "/dev/cu.usbmodem9" };
	return (true);
}

static int
open_port(void *context, const serial_port_t *port, board_port_t *out)
{
	const size_t at = (size_t)(port->attachment - 1);

	(void)context;
	*out = (board_port_t){ .error = 0 };
	if (at >= BOARDS || desk->boards[at].busy) {
		out->error = EBUSY;
		return (-1);
	}
	if (!is_attached(&desk->boards[at]))
		abort();
	desk->boards[at].open = true;
	desk->boards[at].opens++;
	return ((int)at);
}

static int
read_port(void *context, int port, uint8_t *bytes, size_t room, int wait_ms)
{
	model_t *const m = &desk->boards[port];
	size_t count = m->out_count - m->out_at;

	(void)context;
	/* What the port took before it went is still read. */
	if (count == 0 && !m->attached)
		return (BOARD_CONSOLE_LOST);
	if (count == 0 && m->drops && m->mode == MODE_FIRMWARE &&
	    m->change_count > 0) {
		m->drops = m->attached = false;
		m->back_at = desk->now + 1000;
		return (BOARD_CONSOLE_LOST);
	}
	if (count == 0) {
		desk->now += wait_ms;
		return (0);
	}
	count = count < room ? count : room;
	memcpy(bytes, m->out + m->out_at, count);
	m->out_at += count;
	if (m->out_at == m->out_count)
		m->out_at = m->out_count = 0;
	return ((int)count);
}

static bool
write_port(void *context, int port, const uint8_t *bytes, size_t count)
{
	model_t *const m = &desk->boards[port];

	(void)context;
	if (!m->attached)
		return (false);
	for (size_t i = 0; i < count && m->attached; i++)
		hear_byte(m, bytes[i]);
	return (true);
}

static void
close_port(void *context, int port)
{
	(void)context;
	desk->boards[port].open = false;
	desk->boards[port].out_at = desk->boards[port].out_count = 0;
}

/* Whether the last page of the firmware's first unit, which is written last, is erased. */
static bool
is_cut(const model_t *m)
{
	for (size_t i = UNIT - PAGE; i < UNIT; i++)
		if (m->flash[i] != 0xFF)
			return (false);
	return (true);
}

/* The chip's own reading of the lines. */
static bool
set_lines(void *context, int port, bool dtr, bool rts)
{
	model_t *const m = &desk->boards[port];

	(void)context;
	if (!m->attached)
		return (false);
	if (!dtr && !rts)
		m->flag = false;
	else if (dtr && !rts)
		m->flag = true;
	else if (rts && !dtr) {
		m->cut_starts += !m->flag && !m->buttons && is_cut(m);
		restart(m, m->flag || m->buttons);
		if (m->leaves) {
			m->attached = false;
			m->back_at = desk->now + 1000;
		}
	}
	return (true);
}

static int64_t
now_ms(void *context)
{
	(void)context;
	return (desk->now);
}

static void
sleep_ms(void *context, int ms)
{
	(void)context;
	desk->now += ms;
}

static bool
interrupted(void *context)
{
	(void)context;
	return (desk->interrupted);
}

static bool
is_read(void *context)
{
	(void)context;
	return (desk->now < LEFT_AT);
}

static int
choose(void *context, const board_outcome_t *outcome, board_watch_t *watch,
    void *watched)
{
	(void)context;
	(void)outcome;
	(void)watch;
	(void)watched;
	if (desk->chooses < 0)
		return (BOARD_NONE_CHOSEN);
	return (desk->chooses == 0 ? BOARD_NOBODY_ASKED : desk->chooses - 1);
}

static void
found(void *context, const smlm_slot_identity_t *identity, bool failed)
{
	(void)context;
	(void)identity;
	(void)failed;
}

static void
ended(void *context, const board_outcome_t *outcome)
{
	(void)context;
	(void)outcome;
}

static void
fares(void *context, const board_program_t *program, const smlm_slot_report_t *was,
    const smlm_slot_report_t *now)
{
	(void)context;
	(void)program;
	(void)was;
	(void)now;
	desk->fares++;
}

static void
runs(void *context, const board_program_t *program)
{
	(void)context;
	(void)program;
	desk->runs++;
}

static void
says_text(void *context, const board_program_t *program, const smlm_slot_said_t *said,
    text_news_t news)
{
	const size_t used = strlen(desk->text);
	FILE *const f = fmemopen(desk->text + used, sizeof(desk->text) - used,
	    "w");

	(void)context;
	if (f == NULL)
		abort();
	board_say_said(f, program, said, news);
	(void)fclose(f);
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

static const board_host_t	host = {
	.directory = "/nonexistent",
	.list = list_devices,
	.hold = hold,
	.keep = keep,
	.ports = list_ports,
	.open_port = open_port,
	.read_port = read_port,
	.write_port = write_port,
	.close_port = close_port,
	.set_lines = set_lines,
	.now_ms = now_ms,
	.sleep_ms = sleep_ms,
	.interrupted = interrupted,
	.is_read = is_read,
	.choose = choose,
	.found = found,
	.runs = runs,
	.says = says_text,
	.fares = fares,
	.ended = ended,
};

/* ---- the tests' steps --------------------------------------------------------------- */

static uint8_t	images[2][CAPACITY + 1];

static void
put_program(model_t *m, const uint8_t *image, size_t size)
{
	rom_program_t program = { image, size, { 0 } };

	smlm_sha256(image, size, program.digest);
	rom_header_unit(&program, m->flash + HEADER_AT);
	memcpy(m->flash + IMAGE_AT, image, size);
}

/*
 * A new desk with one board, a second one at another port, and an earlier program
 * of the small size in both.  What is outside the slot has a pattern.
 */
static void
lay(void)
{
	static desk_t the_desk;

	desk = &the_desk;
	memset(desk, 0, sizeof(*desk));
	desk->now = 1000;
	desk->board_count = 1;
	desk->fault_at = desk->refused_at = NEVER;
	/* The images are the same on each desk. */
	for (size_t i = images[0][1] == 0 ? 0 : CAPACITY + 1; i < CAPACITY + 1; i++) {
		images[0][i] = (uint8_t)(i * 7 + (i >> 8));
		images[1][i] = (uint8_t)(i * 13 + (i >> 8) + 5);
	}
	for (size_t i = 0; i < BOARDS; i++) {
		model_t *const m = &desk->boards[i];

		m->attached = true;
		m->knows_chip = true;
		m->digest_bytes = MD5_TEXT_BYTES;
		m->chip[12] = 9;
		memset(m->flash, 0xA5, sizeof(m->flash));
		memcpy(m->flash + SMLM_SLOT_ESP32S3_IDENTITY_ADDRESS, IDENTITY,
		    strlen(IDENTITY));
		put_program(m, images[0], SMALL);
	}
}

/* What the person is told of the command that ended, whose port is closed. */
static board_end_t
end_of_command(void)
{
	FILE *f;

	for (size_t i = 0; i < BOARDS; i++)
		if (desk->boards[i].open)
			abort();
	f = fmemopen(NULL, sizeof(desk->words), "w+");
	if (f != NULL) {
		board_say(f, &desk->outcome, "0.2");
		rewind(f);
		desk->words[fread(desk->words, 1, sizeof(desk->words) - 1, f)] =
		    '\0';
		(void)fclose(f);
	}
	return (desk->outcome.end);
}

static board_end_t
command(const uint8_t *image, size_t size)
{
	const board_program_t program = { .image = image, .size = size,
	    .project = desk->project };

	board_write_slot(&host, image != NULL ? &program : NULL, desk->which,
	    &desk->outcome);
	return (end_of_command());
}

static board_end_t
install(void)
{
	const firmware_t file = { .bytes = firmware,
	    .board = SMLM_SLOT_ESP32S3_BOARD_TDECK };

	board_install(&host, &file, desk->which, &desk->outcome);
	return (end_of_command());
}

static board_end_t
run(size_t size)
{
	return (command(images[1], size));
}

static bool
says(const char *text)
{
	if (strstr(desk->words, text) != NULL)
		return (true);
	fprintf(stderr, "said: %s", desk->words);
	return (false);
}

/* Whether the first board's slot holds that image, whole. */
static bool
holds(const uint8_t *image, size_t size)
{
	const model_t *const m = &desk->boards[0];
	smlm_slot_program_t program;

	return (slot_of(m, &program) == HOLDS_WHOLE && program.length == size &&
	    memcmp(m->flash + IMAGE_AT, image, size) == 0);
}

static bool
holds_none(void)
{
	smlm_slot_program_t program;

	return (slot_of(&desk->boards[0], &program) == HOLDS_NONE);
}

/* Whether no change went outside the slot, by the record and by the flash. */
static bool
is_outside_whole(const model_t *m)
{
	for (size_t i = 0; i < m->change_count; i++)
		if (m->changes[i].from < HEADER_AT || m->changes[i].to > SLOT_END ||
		    m->changes[i].to < m->changes[i].from)
			return (false);
	for (size_t i = 0; i < FLASH_BYTES; i++)
		if ((i < SMLM_SLOT_ESP32S3_IDENTITY_ADDRESS || (i >= 256 &&
		    i < HEADER_AT) || i >= SLOT_END) && m->flash[i] != 0xA5)
			return (false);
	return (true);
}

/*
 * A desk whose first board, which it gives, has something else in its flash and is named
 * by its place; and the file: a boot image that ends in the middle of a block, with
 * every value of a byte.
 */
static model_t *
lay_firmware(void)
{
	lay();
	desk->installs = true;
	desk->which = "20-1";
	memset(desk->boards[0].flash, 0x5A, sizeof(desk->boards[0].flash));
	memset(firmware, 0xFF, sizeof(firmware));
	for (size_t i = 0; i < FIRMWARE_USED; i++)
		firmware[i] = (uint8_t)(i * 11 + (i >> 8) + 3);
	firmware[0] = 0xE9;
	return (&desk->boards[0]);
}

/* The same with what an installation left that was cut behind so much of its last write. */
static model_t *
lay_cut(uint32_t written)
{
	model_t *const m = lay_firmware();

	memcpy(m->flash, firmware, sizeof(firmware));
	memset(m->flash + written, 0xFF, UNIT - written);
	return (m);
}

/* The file's range has the file, and nothing behind it was touched. */
static bool
is_installed(const model_t *m)
{
	return (memcmp(m->flash, firmware, sizeof(firmware)) == 0);
}

static bool
is_behind_whole(const model_t *m)
{
	for (size_t i = 0; i < m->change_count; i++)
		if (m->changes[i].to > FIRMWARE_FILE_BYTES ||
		    m->changes[i].to < m->changes[i].from)
			return (false);
	for (size_t i = FIRMWARE_FILE_BYTES; i < FLASH_BYTES; i++)
		if (m->flash[i] != 0x5A)
			return (false);
	return (true);
}

/* ---- the tests ------------------------------------------------------------------------ */

static void
test_load(smlm_unit_t *unit)
{
	/*
	 * By the chip's manual: the first watchdog's lock opened, all of its settings
	 * cleared, and the lock closed; the second's lock opened, its bit set to feed
	 * itself and no other touched, and the lock closed; the flag alone cleared.
	 */
	static const uint32_t writes[7][3] = {
		{ 0x600080B0, 0x50D83AA1, 0xFFFFFFFF },
		{ 0x60008098, 0, 0xFFFFFFFF },
		{ 0x600080B0, 0, 0xFFFFFFFF },
		{ 0x600080B8, 0x8F1D312A, 0xFFFFFFFF },
		{ 0x600080B4, 0x80000000, 0x80000000 },
		{ 0x600080B8, 0, 0xFFFFFFFF },
		{ 0x6000812C, 0, 1 },
	};
	const model_t *m;

	lay();
	m = &desk->boards[0];
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK(unit, holds(images[1], SMALL));
	SMLM_CHECK(unit, is_outside_whole(m));
	SMLM_CHECK_EQ(unit, m->mode, MODE_FIRMWARE);
	SMLM_CHECK(unit, !m->flag);
	SMLM_CHECK_EQ(unit, m->flash_size, 0x800000);
	SMLM_CHECK_EQ(unit, desk->outcome.holds, BOARD_HOLDS_NEW);
	SMLM_CHECK(unit, !desk->outcome.in_loader);
	/* Three erases, five blocks of the image and one of the header. */
	SMLM_CHECK_EQ(unit, (int)m->change_count, 3 + 5 + 1);
	SMLM_CHECK_EQ(unit, m->registers, 7);
	SMLM_CHECK(unit, memcmp(m->writes, writes, sizeof(writes)) == 0);
	SMLM_CHECK_EQ(unit, m->opens, 1);
}

static void
test_stop(smlm_unit_t *unit)
{
	const model_t *m;

	lay();
	m = &desk->boards[0];
	SMLM_CHECK_EQ(unit, command(NULL, 0), BOARD_CLEARED);
	SMLM_CHECK(unit, holds_none());
	SMLM_CHECK_EQ(unit, (int)m->change_count, 1);
	SMLM_CHECK_EQ(unit, m->mode, MODE_FIRMWARE);
	SMLM_CHECK(unit, says("Stopped. The board has no program"));
	/* It succeeded with the erase, whatever the board says afterwards. */
	lay();
	desk->boards[0].mute = true;
	SMLM_CHECK_EQ(unit, command(NULL, 0), BOARD_CLEARED);
}

/* At one byte below, at and above each limit of a block, a unit and the slot. */
static void
test_limits(smlm_unit_t *unit)
{
	static const size_t limits[] = { ROM_BLOCK_BYTES, UNIT, 2 * UNIT, CAPACITY };
	rom_program_t program = { images[1], CAPACITY + 1, { 0 } };
	rom_command_t command;

	for (size_t i = 0; i < sizeof(limits) / sizeof(limits[0]); i++)
		for (size_t size = limits[i] - 1; size <= limits[i] + 1; size++) {
			lay();
			if (size > CAPACITY) {
				SMLM_CHECK_EQ(unit, run(size), BOARD_TOO_LARGE);
				SMLM_CHECK_EQ(unit, desk->boards[0].opens, 0);
				SMLM_CHECK(unit, holds(images[0], SMALL));
				continue;
			}
			SMLM_CHECK_EQ(unit, run(size), BOARD_RUNS);
			SMLM_CHECK(unit, holds(images[1], size));
			SMLM_CHECK(unit, is_outside_whole(&desk->boards[0]));
			SMLM_CHECK_EQ(unit, desk->boards[0].changes[1].to,
			    IMAGE_AT + ((int)size + UNIT - 1) / UNIT * UNIT);
		}
	/* The one source of these commands makes none past the slot. */
	SMLM_CHECK(unit, !rom_command_change(&command, ROM_ERASE_IMAGE, &program, 0));
	program.size = 0;
	SMLM_CHECK(unit, !rom_command_change(&command, ROM_ERASE_IMAGE, &program, 0));
	program.size = CAPACITY;
	SMLM_CHECK(unit, rom_command_change(&command, ROM_WRITE_IMAGE, &program,
	    CAPACITY / ROM_BLOCK_BYTES - 1));
	SMLM_CHECK(unit, !rom_command_change(&command, ROM_WRITE_IMAGE, &program,
	    CAPACITY / ROM_BLOCK_BYTES));
	SMLM_CHECK(unit, !rom_command_change(&command, ROM_WRITE_HEADER, &program, 1));
	SMLM_CHECK(unit, !rom_command_change(&command, ROM_ERASE_HEADER, NULL, 1));
}

/* Whether what the command says that the slot holds is so. */
static bool
is_told_truly(const uint8_t *image, bool stop)
{
	const bool earlier = holds(images[0], SMALL);
	const bool new = !stop && holds(image, SMALL);

	switch (desk->outcome.holds) {
	case BOARD_HOLDS_EARLIER:
		return (earlier);
	case BOARD_HOLDS_EARLIER_OR_NONE:
		return (earlier || holds_none());
	case BOARD_HOLDS_NONE:
		return (holds_none());
	case BOARD_HOLDS_NEW_OR_NONE:
		return (new || holds_none());
	case BOARD_HOLDS_NEW:
		return (new);
	}
	return (false);
}

/*
 * Each fault at each command of a load and of a stop: the slot has the earlier
 * program whole, the new one whole or none, the command says which, and a second
 * board that stands ready gets nothing.
 */
static void
test_cut_everywhere(smlm_unit_t *unit)
{
	int commands[2];

	for (int stop = 0; stop < 2; stop++) {
		const uint8_t *const image = stop ? NULL : images[1];

		lay();
		(void)command(image, SMALL);
		commands[stop] = desk->boards[0].commands;
		SMLM_CHECK(unit, commands[stop] > 60);
		for (int at = 0; at < commands[stop]; at++)
			for (fault_t f = FAULT_PORT; f < FAULTS; f++) {
				smlm_slot_program_t program;
				board_end_t end;

				lay();
				desk->board_count = 2;
				desk->which = "20-1";
				desk->fault = f;
				desk->fault_at = at;
				end = command(image, SMALL);
				SMLM_CHECK(unit, slot_of(&desk->boards[0], &program) !=
				    HOLDS_DAMAGED);
				SMLM_CHECK(unit, is_told_truly(image, stop));
				SMLM_CHECK(unit, is_outside_whole(&desk->boards[0]));
				SMLM_CHECK_EQ(unit, desk->boards[1].opens, 0);
				SMLM_CHECK_EQ(unit, desk->boards[1].commands, 0);
				SMLM_CHECK(unit, end != BOARD_RUNS ||
				    holds(images[1], SMALL));
				SMLM_CHECK(unit, end != BOARD_CLEARED ||
				    holds_none());
			}
	}
}

/* No loss of power leaves a header over an image that is not its own. */
static void
test_power_everywhere(smlm_unit_t *unit)
{
	int commands;

	lay();
	(void)run(SMALL);
	commands = desk->boards[0].commands;
	for (int at = 0; at < commands; at++) {
		smlm_slot_program_t program;

		lay();
		desk->fault = FAULT_POWER;
		desk->fault_at = at;
		(void)run(SMALL);
		SMLM_CHECK(unit, slot_of(&desk->boards[0], &program) !=
		    HOLDS_DAMAGED);
	}
}

/*
 * A port that is lost from the first erase on ends the command; the board that comes
 * back at its place is not opened again.
 */
static void
test_lost_for_good(smlm_unit_t *unit)
{
	int first;

	/* The commands before the first erase are the same in each load. */
	for (first = 0;; first++) {
		lay();
		desk->fault = FAULT_REFUSED;
		desk->fault_at = first;
		if (run(SMALL) == BOARD_WRITE_FAILED)
			break;
	}
	for (int at = first; at < first + 12; at++) {
		lay();
		desk->fault = FAULT_PORT;
		desk->fault_at = at;
		desk->boards[0].back_at = 1;
		desk->board_count = 2;
		desk->which = "20-1";
		SMLM_CHECK_EQ(unit, run(SMALL), BOARD_PORT_LOST);
		SMLM_CHECK_EQ(unit, desk->boards[0].opens, 1);
		SMLM_CHECK_EQ(unit, desk->boards[0].commands, at + 1);
		SMLM_CHECK_EQ(unit, desk->boards[1].opens, 0);
	}
}

/* A chip that is not to be loaded is sent nothing that changes it. */
static void
test_other_chips(smlm_unit_t *unit)
{
	static const struct {
		uint8_t		number, flags, encrypts;
		bool		knows;
		board_end_t	end;
		const char	*words;
	} cases[] = {
		{ 5, 0, 0, true, BOARD_OTHER_CHIP, "it is number 5 of Espressif's" },
		{ 0, 0, 0, false, BOARD_OTHER_CHIP, "did not say which it is" },
		{ 9, 4, 0, true, BOARD_RESTRICTED, "restrict its loader" },
		{ 9, 1, 0, true, BOARD_SEALED, "signed or encrypted" },
		{ 9, 0, 7, true, BOARD_SEALED, "signed or encrypted" },
	};

	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		model_t *m;

		lay();
		m = &desk->boards[0];
		m->chip[0] = cases[i].flags;
		m->chip[4] = cases[i].encrypts;
		m->chip[12] = cases[i].number;
		m->knows_chip = cases[i].knows;
		SMLM_CHECK_EQ(unit, run(SMALL), cases[i].end);
		SMLM_CHECK_EQ(unit, (int)m->change_count, 0);
		SMLM_CHECK_EQ(unit, m->registers, 0);
		SMLM_CHECK_EQ(unit, m->flash_size, 0);
		/* It is asked to start, by the lines alone. */
		SMLM_CHECK_EQ(unit, m->mode, MODE_FIRMWARE);
		SMLM_CHECK(unit, says(cases[i].words));
		SMLM_CHECK(unit, says("Nothing was written."));
		SMLM_CHECK(unit, says("press RESET or switch it off and on"));
	}
	/* An even count of the bits encrypts nothing. */
	lay();
	desk->boards[0].chip[4] = 3;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
}

static void
test_other_firmware(smlm_unit_t *unit)
{
	static const struct {
		const char	*identity;
		board_end_t	end;
		const char	*words;
	} cases[] = {
		{ "\xA5\xA5\xA5\xA5\n", BOARD_EMPTY_LOADER, "no SML/M on this" },
		{ "smlmicro 00000003 0.3 " NAME "\n", BOARD_OTHER_FORMAT,
		    "The board runs SML/M 0.3" },
		{ "smlmicro 00000002 0.3 Another\x1b[2J\n", BOARD_EMPTY_LOADER,
		    "no SML/M on this" },
		{ "smlmicro 00000002 0.3 Another\n", BOARD_UNKNOWN,
		    "does not know the board Another. Use the smlm of the SML/M "
		    "on it, which is 0.3" },
	};

	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		model_t *m;

		lay();
		m = &desk->boards[0];
		memcpy(m->flash + SMLM_SLOT_ESP32S3_IDENTITY_ADDRESS,
		    cases[i].identity, strlen(cases[i].identity));
		SMLM_CHECK_EQ(unit, run(SMALL), cases[i].end);
		SMLM_CHECK_EQ(unit, (int)m->change_count, 0);
		SMLM_CHECK_EQ(unit, m->mode, MODE_FIRMWARE);
		SMLM_CHECK(unit, says(cases[i].words));
	}
}

/*
 * The same program ran before, and its report stands on the port when the command
 * begins.  A board that then says nothing has not been seen to start.
 */
static void
test_early_report(smlm_unit_t *unit)
{
	lay();
	put_program(&desk->boards[0], images[1], SMALL);
	desk->boards[0].open = true;
	report(&desk->boards[0]);
	desk->boards[0].mute = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_START_UNSEEN);
	SMLM_CHECK(unit, says("The board was not seen to start it. Press RESET, or "
	    "switch the board off and on, to be sure. The program was written."));
}

/*
 * What stands on the port when the command begins is no loader's, though it is every
 * answer that a stop asks for: the chip is one that smlm does not change.
 */
static void
test_forged_answers(smlm_unit_t *unit)
{
	static const uint8_t esp32s3[ROM_CHIP_BYTES] = { [12] = 9 };
	uint8_t part[ROM_ANSWER_BYTES];
	model_t *m;

	lay();
	m = &desk->boards[0];
	m->chip[0] = 1;
	m->open = true;
	answer(m, 0x08, false, NULL, 0);
	answer(m, 0x14, false, esp32s3, sizeof(esp32s3));
	for (int i = 0; i < 6; i++)
		answer(m, 0x09, false, NULL, 0);
	answer(m, 0x0D, false, NULL, 0);
	for (size_t i = 0; i < ROM_IDENTITY_PARTS; i++)
		answer(m, 0x0E, false, m->flash + i * sizeof(part), sizeof(part));
	answer(m, 0x0B, false, NULL, 0);
	answer(m, 0x02, false, NULL, 0);
	memset(part, 0xFF, sizeof(part));
	for (size_t i = 0; i < ROM_HEADER_PARTS; i++)
		answer(m, 0x0E, false, part, sizeof(part));
	answer(m, 0x09, false, NULL, 0);
	SMLM_CHECK_EQ(unit, command(NULL, 0), BOARD_SEALED);
	SMLM_CHECK_EQ(unit, (int)m->change_count, 0);
	SMLM_CHECK_EQ(unit, m->registers, 0);
}

/* What the firmware's report says is what the command ends with. */
static void
test_reports(smlm_unit_t *unit)
{
	lay();
	desk->boards[0].says = "\nsmlmicro 00000003 0.3 " NAME "\nnone\nend\n";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_OTHER_FORMAT);
	lay();
	desk->boards[0].says = "\n" IDENTITY "none\nend\n";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_NO_PROGRAM);
	lay();
	desk->boards[0].says = "\n" IDENTITY "unfit\nend\n";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_UNFIT);
}

/*
 * smlm stays with a project's program on the port that it was loaded through.  A port
 * that goes is not opened again, though a board stands at its place.
 */
static void
test_stay(smlm_unit_t *unit)
{
	static const project_t project = { 0 };

	lay();
	desk->project = &project;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_LEFT);
	SMLM_CHECK_EQ(unit, desk->fares, 1);
	lay();
	desk->project = &project;
	desk->boards[0].drops = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_LOST);
	SMLM_CHECK(unit, says("so smlm no longer hears the program. To hear it, run "
	    "this again. The program was written."));
	SMLM_CHECK_EQ(unit, desk->fares, 1);
	SMLM_CHECK_EQ(unit, desk->boards[0].opens, 1);
}

/* What the program says is shown from the report that confirms it to the end. */
static void
test_texts(smlm_unit_t *unit)
{
	static const project_t project = { 0 };
	char said[] = "text 00000000 0000000000000000 00000000 =ready\n"
	    "count 00000000 0000000000000001\n\0"
	    "text 00000000 0000000000000001 00000000 =set\n"
	    "text 00000000 0000000000000004 00000001 +more\n";

	repair_checked_lines((uint8_t *)said, strlen(said));
	repair_checked_lines((uint8_t *)said + strlen(said) + 1,
	    sizeof(said) - strlen(said) - 2);
	lay();
	desk->project = &project;
	desk->boards[0].speaks = said;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_LEFT);
	SMLM_CHECK_EQ(unit, desk->runs, 1);
	SMLM_CHECK(unit, strcmp(desk->text, "process 0: ready\nprocess 0: set\n"
	    "2 lines that the program said are missing here.\n"
	    "process 1: more [cut]\n") == 0);
}

/* A port that another program has says so, and nothing was done. */
static void
test_busy(smlm_unit_t *unit)
{
	lay();
	desk->boards[0].busy = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_UNOPENED);
	SMLM_CHECK_EQ(unit, desk->boards[0].commands, 0);
	SMLM_CHECK(unit, says("/dev/cu.usbmodem1 is in use by another program"));
	SMLM_CHECK(unit, says("Nothing was written."));
}

/*
 * A port that goes with the first reset is opened again at its place, and one that
 * goes with the last is not: what the board says on it then confirms nothing.
 */
static void
test_port_leaves(smlm_unit_t *unit)
{
	lay();
	desk->board_count = 2;
	desk->which = "/dev/cu.usbmodem1";
	desk->boards[0].leaves = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_START_UNSEEN);
	SMLM_CHECK(unit, holds(images[1], SMALL));
	SMLM_CHECK_EQ(unit, desk->boards[0].opens, 2);
	SMLM_CHECK_EQ(unit, desk->boards[1].opens, 0);
	lay();
	desk->boards[0].leaves = true;
	SMLM_CHECK_EQ(unit, command(NULL, 0), BOARD_CLEARED);
}

/* A chip that the buttons took to its loader stays there after the last reset. */
static void
test_stays_in_loader(smlm_unit_t *unit)
{
	lay();
	desk->boards[0].buttons = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_STAYED_IN_LOADER);
	SMLM_CHECK(unit, holds(images[1], SMALL));
	SMLM_CHECK(unit, says("still in its loader. Press RESET once, or switch "
	    "the board off and on, to start the program. The program was written."));
}

/* Answers of other commands stand before each answer. */
static void
test_stale_answers(smlm_unit_t *unit)
{
	lay();
	desk->boards[0].noisy = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK(unit, holds(images[1], SMALL));
}

/* A bit of the header's unit that does not erase is found by the reading back. */
static void
test_worn_flash(smlm_unit_t *unit)
{
	lay();
	desk->boards[0].wears = true;
	SMLM_CHECK_EQ(unit, command(NULL, 0), BOARD_WRITE_FAILED);
	SMLM_CHECK(unit, says("does not hold what was written"));
	SMLM_CHECK_EQ(unit, (int)desk->boards[0].change_count, 1);
}

/* An interrupted command has the board start again, and says how far it came. */
static void
test_interrupted(smlm_unit_t *unit)
{
	for (int at = 0; at < 100; at++) {
		lay();
		desk->fault = FAULT_INTERRUPT;
		desk->fault_at = at;
		SMLM_CHECK_EQ(unit, run(SMALL), BOARD_INTERRUPTED);
		SMLM_CHECK_EQ(unit, desk->boards[0].mode, MODE_FIRMWARE);
		SMLM_CHECK(unit, !desk->boards[0].flag);
		SMLM_CHECK(unit, says("Interrupted. "));
	}
}

/* A chip of the family is no port that is listened to, and is known by its port. */
static void
test_found(smlm_unit_t *unit)
{
	lay();
	desk->board_count = 2;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_SEVERAL);
	SMLM_CHECK_EQ(unit, desk->boards[0].opens + desk->boards[1].opens, 0);
	SMLM_CHECK(unit, says("  /dev/cu.usbmodem1: an ESP32-S3, or another chip of "
	    "its family\n"));
	desk->which = "cu.usbmodem2";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	SMLM_CHECK_EQ(unit, desk->boards[0].opens, 0);
	/* The one board that can be heard may not be the one that is meant. */
	lay();
	desk->terminal = true;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_SEVERAL);
	SMLM_CHECK_EQ(unit, desk->boards[0].opens, 0);
	SMLM_CHECK(unit, says("1 board found:\n  /dev/cu.usbmodem1: an ESP32-S3"));
	SMLM_CHECK(unit, says("/dev/cu.usbmodem9 is in use by another program"));
	desk->which = "cu.usbmodem1";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
	lay();
	desk->terminal = true;
	desk->board_count = 2;
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_SEVERAL);
	SMLM_CHECK(unit, says("/dev/cu.usbmodem9 is in use by another program"));
	lay();
	desk->which = "esp32-s3";
	SMLM_CHECK_EQ(unit, run(SMALL), BOARD_RUNS);
}

/*
 * The whole installation: what it sends, in which order, and no more of it than the
 * file needs.
 */
static void
test_install(smlm_unit_t *unit)
{
	const model_t *const m = lay_firmware();
	size_t last;

	SMLM_CHECK_EQ(unit, install(), BOARD_INSTALLED);
	SMLM_CHECK(unit, is_installed(m));
	SMLM_CHECK(unit, is_behind_whole(m));
	SMLM_CHECK_EQ(unit, m->flash_size, 0x1000000);
	SMLM_CHECK_EQ(unit, m->mode, MODE_FIRMWARE);
	SMLM_CHECK(unit, says("SML/M is installed, and the board runs it. It has no "
	    "program yet.\n"));
	SMLM_CHECK_EQ(unit, m->opens, 1);
	SMLM_CHECK_EQ(unit, m->registers, 7);
	/* Three erases, the first unit's two among them, and each block once. */
	SMLM_CHECK_EQ(unit, (int)m->change_count, 3 + REST_BLOCKS + FIRST_BLOCKS);
	SMLM_CHECK(unit, m->changes[0].erases && m->changes[0].to == UNIT);
	SMLM_CHECK(unit, m->changes[1].from == UNIT &&
	    m->changes[1].to == FIRMWARE_FILE_BYTES);
	last = m->change_count - FIRST_BLOCKS;
	for (size_t i = 1; i < last - 1; i++)
		SMLM_CHECK(unit, m->changes[i].from >= UNIT);
	SMLM_CHECK_EQ(unit, m->changes[last].from, 0);
	SMLM_CHECK_EQ(unit, m->commands, AT_START + 1);
	/* A page and the erased unit; and all behind it, and the whole. */
	SMLM_CHECK_EQ(unit, m->reads, PAGE_PARTS + ROM_FIRST_UNIT_PARTS);
	SMLM_CHECK_EQ(unit, m->digests, 2);
	SMLM_CHECK_EQ(unit, m->digested[0][0], UNIT);
	SMLM_CHECK_EQ(unit, m->digested[0][1], FIRMWARE_FILE_BYTES - UNIT);
	SMLM_CHECK_EQ(unit, m->digested[1][0], 0);
	SMLM_CHECK_EQ(unit, m->digested[1][1], FIRMWARE_FILE_BYTES);
}

/* A file that is full to its end, and one of a single unit, have their own bounds. */
static void
test_install_limits(smlm_unit_t *unit)
{
	rom_firmware_t file;
	rom_command_t command;

	(void)lay_firmware();
	file = rom_firmware_of(firmware);
	SMLM_CHECK_EQ(unit, file.blocks, REST_BLOCKS);
	memset(firmware + UNIT, 0xFF, sizeof(firmware) - UNIT);
	file = rom_firmware_of(firmware);
	SMLM_CHECK_EQ(unit, file.blocks, 0);
	SMLM_CHECK(unit, !rom_command_install(&command, ROM_WRITE_REST, &file, 0));
	SMLM_CHECK_EQ(unit, install(), BOARD_INSTALLED);
	SMLM_CHECK(unit, is_installed(&desk->boards[0]));
	firmware[sizeof(firmware) - 1] = 0;
	file = rom_firmware_of(firmware);
	SMLM_CHECK_EQ(unit, file.blocks, FIRMWARE_FILE_BYTES / ROM_BLOCK_BYTES -
	    FIRST_BLOCKS);
	SMLM_CHECK(unit, rom_command_install(&command, ROM_WRITE_REST, &file,
	    file.blocks - 1));
	SMLM_CHECK(unit, !rom_command_install(&command, ROM_WRITE_REST, &file,
	    file.blocks));
	SMLM_CHECK(unit, !rom_command_install(&command, ROM_WRITE_FIRST_UNIT, &file,
	    FIRST_BLOCKS));
	SMLM_CHECK(unit, !rom_command_install(&command, ROM_ERASE_FIRST_UNIT, &file, 1));
	SMLM_CHECK(unit, !rom_command_install(&command, ROM_ERASE_REST, &file, 1));
	SMLM_CHECK(unit, !rom_command_install(&command, ROM_ERASE_FOR_FIRST_UNIT, &file,
	    1));
}

/*
 * The commands of an installation at which it is cut: each but those of the erased
 * unit's reading and of the blocks behind it, of which the first and the last.
 */
static size_t
install_cuts(int cuts[static CUTS])
{
	size_t count = 0;

	for (int at = 0; at <= AT_START && count < CUTS; at++)
		if (at <= AT_ERASE_FIRST + 1 ||
		    (at >= AT_ERASE_REST - 1 && at <= AT_ERASE_REST + 1) ||
		    at >= AT_COMPARE_REST - 1)
			cuts[count++] = at;
	return (count);
}

/*
 * Each fault at each kind of step.  No board that was cut before the first unit's last
 * write starts any part of the firmware, only a whole comparison is an installation,
 * and the words say whether something was erased.  The same command repairs it, which
 * is seen where the power or a reset cut it: what flash holds then depends on no more.
 */
static void
test_install_cut_everywhere(smlm_unit_t *unit)
{
	int cuts[CUTS];
	const size_t count = install_cuts(cuts);

	SMLM_CHECK_EQ(unit, cuts[count - 1], AT_START);
	for (size_t i = 0; i < count; i++)
		for (fault_t f = FAULT_PORT; f < FAULTS; f++) {
			model_t *const m = lay_firmware();
			board_end_t end;
			bool in_last_write;

			desk->board_count = 2;
			desk->fault = f;
			desk->fault_at = cuts[i];
			end = install();
			in_last_write = m->change_count > 0 &&
			    !m->changes[m->change_count - 1].erases &&
			    m->changes[m->change_count - 1].from < UNIT;
			SMLM_CHECK(unit, end != BOARD_INSTALLED || is_installed(m));
			SMLM_CHECK(unit, is_behind_whole(m));
			SMLM_CHECK(unit, !m->started_part || in_last_write);
			SMLM_CHECK(unit, end == BOARD_INSTALLED ||
			    says(desk->outcome.changed ? "the board may hold only a "
			    "part of it. Do not use the board" : "Nothing was erased."));
			SMLM_CHECK(unit, m->change_count == 0 || desk->outcome.changed);
			SMLM_CHECK_EQ(unit, desk->boards[1].opens, 0);
			if (m->change_count == 0 ||
			    (f != FAULT_POWER && f != FAULT_RESET))
				continue;
			desk->fault = FAULT_NONE;
			m->attached = true;
			SMLM_CHECK_EQ(unit, install(), BOARD_INSTALLED);
			SMLM_CHECK(unit, is_installed(m));
		}
}

/*
 * The power goes at each command once something was erased, and the board starts from
 * what flash then holds: no part of the firmware before the last write.
 */
static void
test_install_power(smlm_unit_t *unit)
{
	int cuts[CUTS];

	(void)install_cuts(cuts);
	for (size_t i = 0; cuts[i] <= AT_ERASE_AGAIN; i++) {
		(void)lay_firmware();
		desk->fault = FAULT_POWER;
		desk->fault_at = cuts[i];
		SMLM_CHECK(unit, install() != BOARD_INSTALLED);
		SMLM_CHECK(unit, !desk->boards[0].started_part);
	}
}

/* A failure behind the first erase leaves the chip in its loader; before it, not. */
static void
test_install_stays_in_loader(smlm_unit_t *unit)
{
	const model_t *m;

	for (int at = 0; at < AT_ERASE_FIRST; at++) {
		m = lay_firmware();
		desk->fault = FAULT_INTERRUPT;
		desk->fault_at = at;
		SMLM_CHECK_EQ(unit, install(), BOARD_INTERRUPTED);
		SMLM_CHECK_EQ(unit, (int)m->change_count, 0);
		SMLM_CHECK_EQ(unit, m->mode, MODE_FIRMWARE);
		SMLM_CHECK(unit, says("Interrupted. Nothing was erased.\n"));
	}
	m = lay_firmware();
	desk->fault = FAULT_INTERRUPT;
	desk->fault_at = AT_COMPARE_REST;
	SMLM_CHECK_EQ(unit, install(), BOARD_INTERRUPTED);
	SMLM_CHECK_EQ(unit, m->mode, MODE_LOADER);
	SMLM_CHECK(unit, says("Interrupted. SML/M is not installed: the board may hold "
	    "only a part of it. Do not use the board, nor press RESET or switch it off: run "
	    "this again until it says that SML/M is installed.\n"));
}

/*
 * A chip's question or a register's write that is refused behind another failure: only a
 * chip that refuses twice in a row to say which it is is another one, whose start is
 * asked for whatever it has in flash.
 */
static void
test_cut_board_refuses(smlm_unit_t *unit)
{
	static const fault_t first[] = { FAULT_INTERRUPT, FAULT_SILENT, FAULT_REFUSED };
	enum { AT_CHIP = 1 };

	for (int i = 0; i < 3 * AT_ERASE_FIRST * AT_ERASE_FIRST; i++) {
		model_t *const m = lay_cut(0);
		const int at = i / 3 % AT_ERASE_FIRST;

		desk->fault = first[i % 3];
		desk->fault_at = at;
		desk->refused_at = at + 1 + i / (3 * AT_ERASE_FIRST);
		if (install() == BOARD_INSTALLED)
			continue;
		SMLM_CHECK_EQ(unit, m->cut_starts, desk->fault == FAULT_REFUSED &&
		    at == AT_CHIP && desk->refused_at == AT_CHIP + 1);
	}
	/* A chip that has said it once is never another. */
	for (int at = AT_CHIP + 1; at < AT_ERASE_FIRST; at++) {
		model_t *const m = lay_cut(0);

		m->names_once = true;
		desk->fault = FAULT_REFUSED;
		desk->fault_at = at;
		SMLM_CHECK_EQ(unit, install(), BOARD_UNREAD);
		SMLM_CHECK_EQ(unit, m->cut_starts, 0);
	}
}

/* A question for the chip that is not answered says nothing of the chip. */
static void
test_silent_chip(smlm_unit_t *unit)
{
	(void)lay_firmware();
	desk->fault = FAULT_SILENT;
	desk->fault_at = 1;
	SMLM_CHECK_EQ(unit, install(), BOARD_UNREAD);
	SMLM_CHECK(unit, says("The board's loader stopped answering, or refused. Nothing was "
	    "erased.\nIf the board does not run, press RESET or switch it off and on.\n"));
	SMLM_CHECK_EQ(unit, desk->boards[0].mode, MODE_FIRMWARE);
}

typedef enum order {
	ORDER_INSTALL,
	ORDER_RUN,
	ORDER_STOP,
	ORDERS,
} order_t;

/* What a command says of a chip that it has to leave alone in its loader. */
static void
check_left(smlm_unit_t *unit, const model_t *m, const char *told)
{
	SMLM_CHECK_EQ(unit, m->mode, MODE_LOADER);
	SMLM_CHECK(unit, m->first_ended && m->second_fed);
	SMLM_CHECK(unit, says(told));
	SMLM_CHECK(unit, strstr(desk->words, "no ESP32-S3") == NULL);
}

/* That command on what an installation left, with the fault at its at-th step. */
static void
check_cut_board(smlm_unit_t *unit, uint32_t written, order_t order, fault_t f, int at)
{
	static const char *const told[ORDERS] = {
		[ORDER_INSTALL] = "SML/M is not installed: the board may hold only a part of "
		    "it. Do not use the board, nor press RESET or switch it off: run this",
		[ORDER_RUN] = "Nothing was written.\nWhat is on it may be a part of SML/M. "
		    "Run smlm install, and do not press RESET or switch the board off before "
		    "that.\n",
		[ORDER_STOP] = "What is on it may be a part of SML/M. Run smlm install",
	};
	model_t *const m = lay_cut(written);
	board_end_t end;

	desk->fault = f;
	desk->fault_at = at;
	end = order == ORDER_INSTALL ? install() :
	    command(order == ORDER_RUN ? images[1] : NULL, SMALL);
	SMLM_CHECK_EQ(unit, m->cut_starts, 0);
	if (end == BOARD_INSTALLED)
		return;
	SMLM_CHECK(unit, order == ORDER_INSTALL || end != BOARD_RUNS);
	SMLM_CHECK_EQ(unit, (int)m->change_count, 0);
	if (f == FAULT_NONE || f == FAULT_SILENT || f == FAULT_UNANSWERED ||
	    f == FAULT_REFUSED || f == FAULT_INTERRUPT) {
		check_left(unit, m, told[order]);
	} else if (strstr(desk->words, told[order]) == NULL) {
		SMLM_CHECK(unit, says("run smlm install again"));
	}
	SMLM_CHECK(unit, f != FAULT_NONE || says("There is no SML/M on this board."));
}

/*
 * A board that an earlier installation left with a first unit in part, and a command that
 * ends before it erases anything, by each fault at each of its steps: no start is asked
 * for, and where the loader still answers the words are those of the failed installation.
 */
static void
test_cut_board(smlm_unit_t *unit)
{
	static const uint32_t written[] = { 0, UNIT - PAGE };

	for (int i = 0; i < 2 * ORDERS; i++)
		for (int at = 0; at < AT_ERASE_FIRST; at++)
			for (fault_t f = FAULT_NONE; f < FAULTS; f++)
				check_cut_board(unit, written[i / ORDERS],
				    (order_t)(i % ORDERS), f, at);
}

/* A bit that does not erase is found, and ends the command before the last write. */
static void
test_install_worn_flash(smlm_unit_t *unit)
{
	model_t *const m = lay_firmware();

	m->wears = true;
	SMLM_CHECK_EQ(unit, install(), BOARD_WRITE_FAILED);
	SMLM_CHECK(unit, says("does not hold what was written"));
	SMLM_CHECK_EQ(unit, (int)m->change_count, 2 + REST_BLOCKS);
	SMLM_CHECK_EQ(unit, m->flash[0], 0xFF);
}

/*
 * What goes wrong with the last write, or a digest that is no whole one: that is no
 * installation, and the chip stays in its loader.
 */
static void
test_install_compares_whole(smlm_unit_t *unit)
{
	model_t *m = lay_firmware();

	m->fades = true;
	SMLM_CHECK_EQ(unit, install(), BOARD_WRITE_FAILED);
	SMLM_CHECK(unit, says("does not hold what was written to it. SML/M is not "));
	SMLM_CHECK_EQ(unit, m->digests, 2);
	SMLM_CHECK_EQ(unit, m->mode, MODE_LOADER);
	m = lay_firmware();
	m->digest_bytes = MD5_TEXT_BYTES / 2;
	SMLM_CHECK_EQ(unit, install(), BOARD_WRITE_FAILED);
	SMLM_CHECK_EQ(unit, m->digests, 1);
	SMLM_CHECK_EQ(unit, m->mode, MODE_LOADER);
}

/*
 * A loader that takes long for each of a full file's thousand commands: a fifth of a
 * second is waited for, and what would take most of an hour ends with the bound.
 */
static void
test_install_bound(smlm_unit_t *unit)
{
	enum { BOUND_MS = 300000 };
	model_t *m = lay_firmware();
	int64_t began = desk->now;

	firmware[sizeof(firmware) - 1] = 0;
	m->slow_ms = 200;
	SMLM_CHECK_EQ(unit, install(), BOARD_INSTALLED);
	SMLM_CHECK(unit, desk->now - began < BOUND_MS);
	m = lay_firmware();
	began = desk->now;
	firmware[sizeof(firmware) - 1] = 0;
	m->slow_ms = 2900;
	SMLM_CHECK_EQ(unit, install(), BOARD_WRITE_FAILED);
	SMLM_CHECK(unit, desk->now - began <= BOUND_MS + m->slow_ms);
	SMLM_CHECK(unit, says("refused, or took too long. SML/M is not installed"));
	SMLM_CHECK_EQ(unit, m->mode, MODE_LOADER);
	/* So near the bound that the last write passes it: it is not cut there. */
	for (int slow_ms = 265; slow_ms < 280; slow_ms++) {
		board_end_t end;

		m = lay_firmware();
		firmware[sizeof(firmware) - 1] = 0;
		m->slow_ms = slow_ms;
		end = install();
		SMLM_CHECK(unit, end == BOARD_INSTALLED || is_cut(m));
		SMLM_CHECK(unit, end != BOARD_INSTALLED || m->mode == MODE_FIRMWARE);
	}
}

/* The digests that RFC 1321 lists, and texts about the end of a block. */
static void
test_md5(smlm_unit_t *unit)
{
	static const struct {
		const char	*text;
		const char	*digest;
	} cases[] = {
		{ "", "d41d8cd98f00b204e9800998ecf8427e" },
		{ "a", "0cc175b9c0f1b6a831c399e269772661" },
		{ "abc", "900150983cd24fb0d6963f7d28e17f72" },
		{ "message digest", "f96b697d7cb7938d525a2f31aaf161d0" },
		{ "abcdefghijklmnopqrstuvwxyz", "c3fcd3d76192e4007dfb496cca67e13b" },
		{ "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789",
		    "d174ab98d277d9f5a5611c2c9f419d9f" },
		{ "1234567890123456789012345678901234567890"
		    "1234567890123456789012345678901234567890",
		    "57edf4a22be3c955ac49da2e2107b67a" },
		{ "0123456789012345678901234567890123456789012345678901234",
		    "6e7a4fc92eb1c3f6e652425bcc8d44b5" },
		{ "01234567890123456789012345678901234567890123456789012345",
		    "8af270b2847610e742b0791b53648c09" },
		{ "012345678901234567890123456789012345678901234567890123456789"
		    "012",
		    "c5e256437e758092dbfe06283e489019" },
		{ "012345678901234567890123456789012345678901234567890123456789"
		    "0123",
		    "7f7bfd348709deeaace19e3f535f8c54" },
		{ "012345678901234567890123456789012345678901234567890123456789"
		    "01234567890123456789012345678901234567890123456789012345678",
		    "42eec8502cb0ed8f0d05aa5a24463b6a" },
		{ "012345678901234567890123456789012345678901234567890123456789"
		    "012345678901234567890123456789012345678901234567890123456789",
		    "71877a6051c58e0e9246babc177ca5f2" },
	};
	uint8_t text[MD5_TEXT_BYTES];

	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		md5_text((const uint8_t *)cases[i].text, strlen(cases[i].text), text);
		SMLM_CHECK(unit, memcmp(text, cases[i].digest, sizeof(text)) == 0);
	}
}

/* Another chip is sent nothing that changes it. */
static void
test_install_other_chips(smlm_unit_t *unit)
{
	static const struct {
		uint8_t		number, flags;
		board_end_t	end;
	} cases[] = { { 5, 0, BOARD_OTHER_CHIP }, { 9, 4, BOARD_RESTRICTED },
	    { 9, 1, BOARD_SEALED } };

	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		model_t *const m = lay_firmware();

		m->chip[0] = cases[i].flags;
		m->chip[12] = cases[i].number;
		SMLM_CHECK_EQ(unit, install(), cases[i].end);
		SMLM_CHECK_EQ(unit, (int)m->change_count, 0);
		SMLM_CHECK_EQ(unit, m->registers, 0);
		SMLM_CHECK_EQ(unit, m->flash_size, 0);
		SMLM_CHECK(unit, says("Nothing was erased."));
	}
}

/* No board is taken unasked, not the only one either, and no other sort is seen. */
static void
test_install_chosen(smlm_unit_t *unit)
{
	const model_t *const m = lay_firmware();

	desk->which = NULL;
	desk->terminal = true;
	SMLM_CHECK_EQ(unit, install(), BOARD_SEVERAL);
	SMLM_CHECK_EQ(unit, m->opens, 0);
	SMLM_CHECK(unit, says("1 board found:\n  /dev/cu.usbmodem1: an ESP32-S3, or "
	    "another chip of its family\nName the one you mean: --board and its port or its "
	    "USB place."));
	/* A part of the chip's name fits every one, and is no word for this board. */
	desk->which = "esp32-s3";
	SMLM_CHECK_EQ(unit, install(), BOARD_NOT_FIT);
	SMLM_CHECK_EQ(unit, m->opens, 0);
	SMLM_CHECK(unit, says("by its port or its USB place alone. Nothing was"));
	desk->which = NULL;
	desk->chooses = -1;
	SMLM_CHECK_EQ(unit, install(), BOARD_NOT_CHOSEN);
	SMLM_CHECK_EQ(unit, m->opens, 0);
	desk->chooses = 1;
	SMLM_CHECK_EQ(unit, install(), BOARD_INSTALLED);
	(void)lay_firmware();
	desk->board_count = 0;
	desk->which = NULL;
	desk->terminal = true;
	SMLM_CHECK_EQ(unit, install(), BOARD_NONE);
	SMLM_CHECK(unit, says("No ESP32-S3 found."));
	/* The watch is nothing that this command looks for. */
	desk->which = "bangle";
	SMLM_CHECK_EQ(unit, install(), BOARD_NONE);
}

/* The buttons' entry: the chip stays in its loader, and it is installed all the same. */
static void
test_install_by_hand(smlm_unit_t *unit)
{
	(void)lay_firmware();
	desk->boards[0].buttons = true;
	SMLM_CHECK_EQ(unit, install(), BOARD_INSTALLED);
	SMLM_CHECK(unit, is_installed(&desk->boards[0]));
	SMLM_CHECK(unit, says("SML/M is installed. The board was not seen to start it: "
	    "press RESET once"));
}

static size_t
read_all(const uint8_t *bytes, size_t count, rom_answer_t *last)
{
	rom_reader_t reader;
	size_t answers = 0;

	rom_reader_begin(&reader);
	for (size_t i = 0; i < count; i++)
		answers += rom_reader_take(&reader, bytes[i], last);
	return (answers);
}

/* What stands between two marks is an answer whole or not at all. */
static void
test_reader(smlm_unit_t *unit)
{
	static const uint8_t good[] = { 'x', 0xC0, 1, 0x0A, 5, 0, 9, 0, 0, 0, 0xDB,
	    0xDC, 0, 0, 0, 0, 0xC0 };
	uint8_t bytes[sizeof(good)];
	rom_answer_t a;

	SMLM_CHECK_EQ(unit, (int)read_all(good, sizeof(good), &a), 1);
	SMLM_CHECK_EQ(unit, a.command, 0x0A);
	SMLM_CHECK_EQ(unit, (int)a.count, 1);
	SMLM_CHECK_EQ(unit, a.bytes[0], 0xC0);
	SMLM_CHECK(unit, !a.failed);
	/* The direction, the count both ways, and an escape that stands for nothing. */
	for (size_t at = 2; at <= 11; at++) {
		if (at == 3 || (at > 5 && at < 11))
			continue;
		memcpy(bytes, good, sizeof(good));
		bytes[at] ^= at == 11 ? 0x40 : 2;
		SMLM_CHECK_EQ(unit, (int)read_all(bytes, sizeof(bytes), &a), 0);
	}
	/* A frame that never ends holds the reader's room and no more. */
	SMLM_CHECK_EQ(unit, (int)read_all(images[0], 4096, &a), 0);
}

/* The fuzz target's promises over random inputs, and over its committed findings. */
static void
test_fuzz_promises(smlm_unit_t *unit)
{
	static uint8_t bytes[4096];
	const struct dirent *entry;
	char path[1024];
	uint32_t random = 1;
	size_t count;
	FILE *f;
	DIR *const d = opendir(SMLM_FUZZ_ROM_BOARD_FINDINGS);

	for (int run = 0; run < 2000; run++) {
		for (size_t i = 0; i < 512; i++) {
			random ^= random << 13;
			random ^= random >> 17;
			random ^= random << 5;
			/* Most answers are honest, or no load would come far. */
			bytes[i] = random % 8 == 0 ? (uint8_t)(random >> 8) : 0x80;
		}
		(void)LLVMFuzzerTestOneInput(bytes, (size_t)run % 512);
	}
	SMLM_CHECK(unit, d != NULL);
	while ((entry = readdir(d)) != NULL) {
		if (entry->d_name[0] == '.')
			continue;
		(void)snprintf(path, sizeof(path), "%s/%s",
		    SMLM_FUZZ_ROM_BOARD_FINDINGS, entry->d_name);
		f = fopen(path, "rb");
		SMLM_CHECK(unit, f != NULL);
		count = fread(bytes, 1, sizeof(bytes), f);
		(void)fclose(f);
		(void)LLVMFuzzerTestOneInput(bytes, count);
	}
	(void)closedir(d);
}

static const smlm_unit_case_t	cases[] = {
	SMLM_UNIT_CASE(test_load),
	SMLM_UNIT_CASE(test_stop),
	SMLM_UNIT_CASE(test_limits),
	SMLM_UNIT_CASE(test_cut_everywhere),
	SMLM_UNIT_CASE(test_power_everywhere),
	SMLM_UNIT_CASE(test_lost_for_good),
	SMLM_UNIT_CASE(test_other_chips),
	SMLM_UNIT_CASE(test_other_firmware),
	SMLM_UNIT_CASE(test_early_report),
	SMLM_UNIT_CASE(test_forged_answers),
	SMLM_UNIT_CASE(test_reports),
	SMLM_UNIT_CASE(test_stay),
	SMLM_UNIT_CASE(test_texts),
	SMLM_UNIT_CASE(test_busy),
	SMLM_UNIT_CASE(test_port_leaves),
	SMLM_UNIT_CASE(test_stays_in_loader),
	SMLM_UNIT_CASE(test_stale_answers),
	SMLM_UNIT_CASE(test_worn_flash),
	SMLM_UNIT_CASE(test_interrupted),
	SMLM_UNIT_CASE(test_found),
	SMLM_UNIT_CASE(test_install),
	SMLM_UNIT_CASE(test_install_limits),
	SMLM_UNIT_CASE(test_install_cut_everywhere),
	SMLM_UNIT_CASE(test_install_power),
	SMLM_UNIT_CASE(test_install_stays_in_loader),
	SMLM_UNIT_CASE(test_cut_board),
	SMLM_UNIT_CASE(test_cut_board_refuses),
	SMLM_UNIT_CASE(test_silent_chip),
	SMLM_UNIT_CASE(test_install_worn_flash),
	SMLM_UNIT_CASE(test_install_compares_whole),
	SMLM_UNIT_CASE(test_install_bound),
	SMLM_UNIT_CASE(test_md5),
	SMLM_UNIT_CASE(test_install_other_chips),
	SMLM_UNIT_CASE(test_install_chosen),
	SMLM_UNIT_CASE(test_install_by_hand),
	SMLM_UNIT_CASE(test_reader),
	SMLM_UNIT_CASE(test_fuzz_promises),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
