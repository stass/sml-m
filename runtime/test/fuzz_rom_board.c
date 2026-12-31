/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
/* What the loader in an ESP32-S3's ROM answers, fuzzed (fuzz_rom_board.h). */

#define	_XOPEN_SOURCE	700

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "fuzz_rom_board.h"
#include "rom_answer.h"
#include "rom_command.h"
#include "shown_words.h"

#define REQUIRE(cond) do {						\
	if (!(cond)) {							\
		fprintf(stderr, "fuzz_rom_board: not so: %s\n", #cond);	\
		abort();						\
	}								\
} while (0)

enum {
	HEADER_AT = SMLM_SLOT_ESP32S3_HEADER_ADDRESS,
	SLOT_END = SMLM_SLOT_ESP32S3_IMAGE_ADDRESS + SMLM_SLOT_ESP32S3_CAPACITY,
	/* The slot as far as the image needs it. */
	KEPT_BYTES = 2 * SMLM_SLOT_ESP32S3_ERASE_BYTES,
	/* The longest that a command may take, in milliseconds, and in commands. */
	LONGEST_MS = 200000,
	MOST_COMMANDS = 400,
	/* An installation's bound, its last write and comparison, and the start. */
	LONGEST_INSTALL_MS = 360000,
	UNIT = SMLM_SLOT_ESP32S3_ERASE_BYTES,
	/*
	 * An installation's commands before the first digest that it asks for: ten that change
	 * no flash, the reading of a page, the first unit's erase and reading, the erase of the
	 * rest and its blocks.  Behind that digest an erase and the first unit's blocks go
	 * ahead of the second.
	 */
	REST_BLOCKS = (SMLM_FUZZ_ROM_BOARD_FIRMWARE - UNIT + ROM_BLOCK_BYTES - 1) /
	    ROM_BLOCK_BYTES,
	BEFORE_FIRST_DIGEST = 10 + SMLM_SLOT_ESP32S3_WRITE_BYTES / ROM_ANSWER_BYTES +
	    1 + ROM_FIRST_UNIT_PARTS + 1 + REST_BLOCKS,
	BEFORE_LAST_DIGEST = BEFORE_FIRST_DIGEST + 2 + UNIT / ROM_BLOCK_BYTES,
	/* More than smlm's longest words take, in bytes. */
	WORDS_ROOM = 8192,
};

#define	IDENTITY	"smlmicro 00000002 0.1 ESP32-S3 in QEMU\n"

/* The computer and the chip: the input, and what the port has still to give. */
typedef struct chip {
	const uint8_t	*bytes;
	size_t		 size;
	size_t		 at;
	bool		 lost_after;
	bool		 in_loader;
	bool		 was_identified;
	bool		 installs;
	int		 honest;	/* so many commands are answered first */
	rom_reader_t	 reader;	/* what smlm has read */
	bool		 is_new;	/* nothing was sent since the port was opened */
	uint8_t		 asked;		/* the last command */
	bool		 is_refused;	/* its answer named a chip that stays as it is */
	uint8_t		 slot[KEPT_BYTES];
	uint32_t	 next;		/* a block's place */
	uint8_t		 out[1024];
	size_t		 out_at;
	size_t		 out_count;
	int64_t		 now;
	int		 commands;
} chip_t;

/* What is installed, and the flash that it is written to. */
static uint8_t	firmware[FIRMWARE_FILE_BYTES];
static uint8_t	flash[FIRMWARE_FILE_BYTES];

static uint32_t
word(const uint8_t *b)
{
	return (b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 |
	    (uint32_t)b[3] << 24);
}

static void
give(chip_t *c, const uint8_t *bytes, size_t count)
{
	REQUIRE(count <= sizeof(c->out) - c->out_count);
	memcpy(c->out + c->out_count, bytes, count);
	c->out_count += count;
}

/* An honest answer, whose bytes none is a mark's but the header's digest's. */
static void
answer(chip_t *c, uint8_t command, const uint8_t *bytes, size_t count)
{
	uint8_t raw[8 + ROM_ANSWER_BYTES + 4] = { 1, command,
	    (uint8_t)(count + 4), 0 };
	const uint8_t mark = ROM_FRAME_MARK;
	uint8_t pair[2] = { ROM_FRAME_ESCAPE, 0 };

	if (count > 0)
		memcpy(raw + 8, bytes, count);
	give(c, &mark, 1);
	for (size_t i = 0; i < 8 + count + 4; i++) {
		pair[1] = raw[i] == ROM_FRAME_MARK ? ROM_FRAME_FOR_MARK :
		    ROM_FRAME_FOR_ESCAPE;
		if (raw[i] == ROM_FRAME_MARK || raw[i] == ROM_FRAME_ESCAPE)
			give(c, pair, 2);
		else
			give(c, &raw[i], 1);
	}
	give(c, &mark, 1);
}

/*
 * Follows what smlm reads.  The first answer to its question for the chip decides
 * whether it may change anything.
 */
static void
follow(chip_t *c, uint8_t byte)
{
	rom_answer_t a;
	rom_chip_t chip;

	if (!rom_reader_take(&c->reader, byte, &a) || a.command != c->asked)
		return;
	if (c->asked == 0x14) {
		chip = rom_chip_read(a.bytes);
		c->is_refused = a.failed || a.count < ROM_CHIP_BYTES ||
		    !chip.is_esp32s3 || chip.restricted || chip.sealed;
	}
	c->asked = 0;
}

/* The value and the mask that smlm may write to a register, by the chip's manual. */
static bool
is_operation(uint32_t address, uint32_t value, uint32_t mask)
{
	static const uint32_t writes[][3] = {
		{ 0x600080B0, 0x50D83AA1, 0xFFFFFFFF },
		{ 0x600080B0, 0, 0xFFFFFFFF },
		{ 0x60008098, 0, 0xFFFFFFFF },
		{ 0x600080B8, 0x8F1D312A, 0xFFFFFFFF },
		{ 0x600080B8, 0, 0xFFFFFFFF },
		{ 0x600080B4, 0x80000000, 0x80000000 },
		{ 0x6000812C, 0, 1 },
	};

	for (size_t i = 0; i < sizeof(writes) / sizeof(writes[0]); i++)
		if (writes[i][0] == address && writes[i][1] == value &&
		    writes[i][2] == mask)
			return (true);
	return (false);
}

static bool
is_first_unit_erased(void)
{
	for (size_t i = 0; i < UNIT; i++)
		if (flash[i] != 0xFF)
			return (false);
	return (true);
}

/* An erase or a write of an installation, the first unit's first and last. */
static void
change_firmware(uint32_t from, uint32_t count, const uint8_t *bytes)
{
	REQUIRE(from <= sizeof(flash) && count <= sizeof(flash) - from);
	REQUIRE(from + count <= UNIT || (from >= UNIT && is_first_unit_erased()));
	if (bytes == NULL)
		memset(flash + from, 0xFF, count);
	else
		memcpy(flash + from, bytes, count);
}

/* An erase or a write of a load lies inside the slot, behind the identity. */
static void
change(chip_t *c, uint32_t from, uint32_t count, const uint8_t *bytes)
{
	REQUIRE(!c->is_refused);
	if (c->installs) {
		change_firmware(from, count, bytes);
		return;
	}
	REQUIRE(c->was_identified);
	REQUIRE(from >= HEADER_AT && from <= SLOT_END && count <= SLOT_END - from);
	for (uint32_t i = 0; i < count && from - HEADER_AT + i < KEPT_BYTES; i++)
		c->slot[from - HEADER_AT + i] = bytes == NULL ? 0xFF : bytes[i];
}

/* What the honest loader does and answers. */
static void
obey(chip_t *c, uint8_t command, const uint8_t *data, size_t count, bool answers)
{
	static const uint8_t esp32s3[ROM_CHIP_BYTES] = { [12] = 9 };
	uint8_t part[ROM_ANSWER_BYTES];
	size_t gives = 0;

	memset(part, 0xFF, sizeof(part));
	switch (command) {
	case 0x02:
		REQUIRE(count == 20 && word(data + 8) == ROM_BLOCK_BYTES);
		REQUIRE(word(data + 4) * ROM_BLOCK_BYTES <= word(data));
		change(c, word(data + 12), word(data), NULL);
		c->next = word(data + 12);
		break;
	case 0x03:
		REQUIRE(count == 16 + ROM_BLOCK_BYTES);
		change(c, c->next, ROM_BLOCK_BYTES, data + 16);
		c->next += ROM_BLOCK_BYTES;
		break;
	case 0x09:
		REQUIRE(count == 16 && word(data + 12) == 0 && !c->is_refused);
		REQUIRE(is_operation(word(data), word(data + 4), word(data + 8)));
		break;
	case 0x0E:
		gives = sizeof(part);
		REQUIRE(count == 8 && word(data + 4) == sizeof(part));
		if (c->installs) {
			REQUIRE(word(data) <= sizeof(flash) - sizeof(part));
			memcpy(part, flash + word(data), sizeof(part));
		} else if (word(data) == SMLM_SLOT_ESP32S3_IDENTITY_ADDRESS) {
			c->was_identified = true;
			memcpy(part, IDENTITY, strlen(IDENTITY));
		} else if (word(data) < UNIT) {
			memset(part, 0, sizeof(part));
		} else if (word(data) >= HEADER_AT) {
			REQUIRE(word(data) - HEADER_AT <= KEPT_BYTES - sizeof(part));
			memcpy(part, c->slot + (word(data) - HEADER_AT),
			    sizeof(part));
		}
		break;
	case 0x13:
		gives = MD5_TEXT_BYTES;
		REQUIRE(count == 16 && word(data + 8) == 0 && word(data + 12) == 0);
		REQUIRE(c->installs && word(data) <= sizeof(flash) &&
		    word(data + 4) <= sizeof(flash) - word(data));
		md5_text(flash + word(data), word(data + 4), part);
		break;
	case 0x14:
		gives = sizeof(esp32s3);
		memcpy(part, esp32s3, sizeof(esp32s3));
		break;
	default:
		REQUIRE(command == 0x08 || command == 0x0B || command == 0x0D);
	}
	if (answers)
		answer(c, command, part, gives);
}

static bool
list_devices(void *context, usb_devices_t *out)
{
	(void)context;
	out->count = 0;
	return (true);
}

static bool
list_ports(void *context, serial_ports_t *out)
{
	(void)context;
	out->count = 1;
	out->items[0] = (serial_port_t){ .attachment = 1,
	    .bridge = &serial_bridge_of_rom,
	    .path_untrusted = "/dev/port" };
	return (true);
}

static int
open_port(void *context, const serial_port_t *port, board_port_t *out)
{
	chip_t *const c = context;

	(void)port;
	*out = (board_port_t){ .error = 0 };
	c->is_new = true;
	return (3);
}

static int
read_port(void *context, int port, uint8_t *bytes, size_t room, int wait_ms)
{
	chip_t *const c = context;
	size_t count = c->out_count - c->out_at;

	REQUIRE(port == 3 && wait_ms >= 0);
	REQUIRE(c->now < (c->installs ? LONGEST_INSTALL_MS : LONGEST_MS));
	if (count > 0) {
		/*
		 * One at a time, so that smlm has taken each before the next; but whole
		 * where the answer is an honest one of an installation's many.
		 */
		count = c->commands > c->honest ? 1 : count < room ? count : room;
		for (size_t i = 0; i < count; i++) {
			bytes[i] = c->out[c->out_at++];
			follow(c, bytes[i]);
		}
		return ((int)count);
	}
	/* The firmware says the rest of the input. */
	if (!c->in_loader && c->at < c->size) {
		count = c->size - c->at < room ? c->size - c->at : room;
		memcpy(bytes, c->bytes + c->at, count);
		c->at += count;
		return ((int)count);
	}
	if (c->lost_after && c->at == c->size)
		return (BOARD_CONSOLE_LOST);
	c->now += wait_ms;
	return (0);
}

static bool
write_port(void *context, int port, const uint8_t *bytes, size_t count)
{
	static uint8_t raw[ROM_COMMAND_BYTES];
	chip_t *const c = context;
	size_t length = 0, before = 0;
	bool answers = true;

	REQUIRE(port == 3 && ++c->commands < MOST_COMMANDS);
	if (c->installs && c->lost_after && c->at == c->size &&
	    c->commands > c->honest)
		return (false);
	REQUIRE(count >= 10 && count <= sizeof(raw));
	REQUIRE(bytes[0] == ROM_FRAME_MARK && bytes[count - 1] == ROM_FRAME_MARK);
	for (size_t i = 1; i < count - 1; i++) {
		REQUIRE(bytes[i] != ROM_FRAME_MARK);
		raw[length++] = bytes[i] != ROM_FRAME_ESCAPE ? bytes[i] :
		    bytes[++i] == ROM_FRAME_FOR_MARK ? ROM_FRAME_MARK :
		    ROM_FRAME_ESCAPE;
	}
	REQUIRE(length - 8 == (raw[2] | (size_t)raw[3] << 8));
	/* What came before the first command is dropped, whatever it was. */
	if (c->is_new)
		rom_reader_begin(&c->reader);
	c->is_new = false;
	c->asked = raw[1];
	c->out_at = c->out_count = 0;
	if (c->in_loader && c->at < c->size && c->commands > c->honest) {
		before = c->bytes[c->at++];
		answers = before >= SMLM_FUZZ_ROM_BOARD_HONEST;
		before %= SMLM_FUZZ_ROM_BOARD_HONEST;
		if (before > c->size - c->at)
			before = c->size - c->at;
		give(c, c->bytes + c->at, before);
		c->at += before;
	}
	obey(c, raw[1], raw + 8, length - 8, answers && c->in_loader);
	return (true);
}

static void
close_port(void *context, int port)
{
	(void)context;
	(void)port;
}

static bool
set_lines(void *context, int port, bool dtr, bool rts)
{
	chip_t *const c = context;

	(void)port;
	if (dtr)
		c->in_loader = true;
	else if (rts && c->commands > 0)
		c->in_loader = false;
	return (true);
}

static int64_t
now_ms(void *context)
{
	const chip_t *const c = context;

	return (c->now);
}

static void
sleep_ms(void *context, int ms)
{
	chip_t *const c = context;

	c->now += ms;
}

static bool
interrupted(void *context)
{
	(void)context;
	return (false);
}

static bool
is_read(void *context)
{
	(void)context;
	return (true);
}

static void
found(void *context, const smlm_slot_identity_t *identity, bool failed)
{
	(void)context;
	(void)identity;
	(void)failed;
}

static void
runs(void *context, const board_program_t *program)
{
	(void)context;
	(void)program;
}

/* What the program says, behind the loader's last answer. */
static void
says(void *context, const board_program_t *program, const smlm_slot_said_t *said,
    text_news_t news)
{
	const bool text = said->kind == SMLM_SLOT_LINE_KIND_TEXT;
	char words[WORDS_ROOM];
	FILE *const f = fmemopen(words, sizeof(words), "w");
	size_t count;

	(void)context;
	REQUIRE(f != NULL);
	board_say_said(f, program, said, news);
	REQUIRE(fflush(f) == 0 && ftell(f) < (long)sizeof(words));
	count = (size_t)ftell(f);
	(void)fclose(f);
	REQUIRE(words_are_shown(words, count) && words_lines(words, count) ==
	    (size_t)text + news.again + (news.lost != 0));
}

static void
ended(void *context, const board_outcome_t *outcome)
{
	(void)context;
	(void)outcome;
}

static void
say(const board_outcome_t *outcome)
{
	static char words[WORDS_ROOM];
	FILE *const f = fmemopen(words, sizeof(words), "w");

	REQUIRE(f != NULL);
	board_say(f, outcome, "0.2");
	REQUIRE(fflush(f) == 0 && ftell(f) < (long)sizeof(words));
	(void)fclose(f);
	/* No byte that a terminal obeys: the board's text is escaped. */
	REQUIRE(words_are_shown(words, strlen(words)));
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

static int
honest_commands(uint8_t byte)
{
	return (byte == SMLM_FUZZ_ROM_BOARD_FIRST_DIGEST ? BEFORE_FIRST_DIGEST :
	    byte == SMLM_FUZZ_ROM_BOARD_LAST_DIGEST ? BEFORE_LAST_DIGEST : byte);
}

/*
 * An installation over a flash of something else.  Its port is named, since no board
 * is taken for it unasked.
 */
static void
install(const board_host_t *host, board_outcome_t *outcome)
{
	const firmware_t file = { .bytes = firmware,
	    .board = SMLM_SLOT_ESP32S3_BOARD_TDECK };

	memset(firmware, 0xFF, sizeof(firmware));
	for (size_t i = 0; i < SMLM_FUZZ_ROM_BOARD_FIRMWARE; i++)
		firmware[i] = (uint8_t)(i * 11 + 3);
	memset(flash, 0x5A, sizeof(flash));
	board_install(host, &file, "/dev/port", outcome);
	REQUIRE(outcome->end != BOARD_INSTALLED ||
	    memcmp(flash, firmware, sizeof(flash)) == 0);
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	static const uint8_t image[SMLM_FUZZ_ROM_BOARD_IMAGE];
	const board_program_t program = { .image = image, .size = sizeof(image) };
	static board_outcome_t outcome;
	static chip_t chip;
	const board_host_t host = {
		.context = &chip,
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
		.found = found,
		.runs = runs,
		.says = says,
		.ended = ended,
	};
	const uint8_t flags = size > 0 ? data[0] : 0;
	size_t stale;

	chip = (chip_t){ .bytes = data, .size = size, .at = size > 0,
	    .lost_after = (flags & SMLM_FUZZ_ROM_BOARD_LOST) != 0 };
	if ((flags & SMLM_FUZZ_ROM_BOARD_STALE) != 0 && size > 1) {
		stale = data[1] < size - 2 ? data[1] : size - 2;
		give(&chip, data + 2, stale);
		chip.at = 2 + stale;
	}
	chip.installs = (flags & SMLM_FUZZ_ROM_BOARD_INSTALL) != 0;
	if (chip.installs) {
		if (size > 1) {
			chip.lost_after = true;
			chip.honest = honest_commands(data[1]);
			chip.at = chip.at > 2 ? chip.at : 2;
		}
		install(&host, &outcome);
		REQUIRE(chip.lost_after || outcome.end == BOARD_INSTALLED);
	} else {
		board_write_slot(&host, (flags & SMLM_FUZZ_ROM_BOARD_STOP) != 0 ?
		    NULL : &program, NULL, &outcome);
	}
	say(&outcome);
	return (0);
}
