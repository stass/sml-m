/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The commands to the loader in the ESP32-S3's ROM (rom_command.h).  The frames,
 * the numbers and the layouts are Espressif's, as their documents and their
 * permissively licensed programs for a host state them.
 */

#include <string.h>

#include "rom_answer.h"
#include "rom_command.h"

enum {
	FLASH_BEGIN = 0x02,
	FLASH_DATA = 0x03,
	SYNC = 0x08,
	WRITE_REGISTER = 0x09,
	SET_FLASH = 0x0B,
	ATTACH_FLASH = 0x0D,
	READ_FLASH = 0x0E,
	DIGEST_FLASH = 0x13,
	ASK_CHIP = 0x14,
};

enum {
	UNIT = SMLM_SLOT_ESP32S3_ERASE_BYTES,
	HEADER_AT = SMLM_SLOT_ESP32S3_HEADER_ADDRESS,
	IMAGE_AT = SMLM_SLOT_ESP32S3_IMAGE_ADDRESS,
	CAPACITY = SMLM_SLOT_ESP32S3_CAPACITY,
};

static_assert(ROM_HEADER_PARTS * ROM_ANSWER_BYTES == UNIT,
    "the parts are the header's whole unit");
static_assert(ROM_IDENTITY_PARTS * ROM_ANSWER_BYTES == SMLM_SLOT_LINE_BYTES,
    "the parts are the identity line's whole room");
static_assert(UNIT % ROM_BLOCK_BYTES == 0 && CAPACITY % UNIT == 0,
    "whole blocks fill an erase unit, and whole units the slot");
static_assert(FIRMWARE_FILE_BYTES % UNIT == 0 && UNIT % ROM_ANSWER_BYTES == 0,
    "whole units fill the firmware's file, and whole parts a unit");
static_assert(MD5_TEXT_BYTES <= ROM_ANSWER_BYTES, "an answer has room for a digest");
static_assert(SMLM_SLOT_HEADER_SIZE <= ROM_BLOCK_BYTES,
    "one block has the header");

/* ---- frames ------------------------------------------------------------------ */

static size_t
put_word(uint8_t *to, size_t at, uint32_t word)
{
	for (unsigned i = 0; i < 4; i++)
		to[at + i] = (uint8_t)(word >> 8 * i);
	return (at + 4);
}

static uint32_t
word_at(const uint8_t *bytes)
{
	return (bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 |
	    (uint32_t)bytes[3] << 24);
}

static void
put_byte(rom_command_t *out, uint8_t byte)
{
	if (byte == ROM_FRAME_MARK || byte == ROM_FRAME_ESCAPE) {
		out->bytes[out->count++] = ROM_FRAME_ESCAPE;
		byte = byte == ROM_FRAME_MARK ? ROM_FRAME_FOR_MARK :
		    ROM_FRAME_FOR_ESCAPE;
	}
	out->bytes[out->count++] = byte;
}

/*
 * The frame of that command with the count bytes at data, and the check of those
 * that go to flash, which it carries with no other.
 */
static void
put_frame(rom_command_t *out, uint8_t number, size_t gives, const uint8_t *data,
    size_t count, uint8_t check)
{
	const uint8_t head[] = { 0, number, (uint8_t)count, (uint8_t)(count >> 8),
	    check, 0, 0, 0 };

	out->number = number;
	out->gives = gives;
	out->count = 0;
	out->bytes[out->count++] = ROM_FRAME_MARK;
	for (size_t i = 0; i < sizeof(head); i++)
		put_byte(out, head[i]);
	for (size_t i = 0; i < count; i++)
		put_byte(out, data[i]);
	out->bytes[out->count++] = ROM_FRAME_MARK;
}

/* The same of a command whose data are count words. */
static void
put_words(rom_command_t *out, uint8_t number, size_t gives,
    const uint32_t *words, size_t count)
{
	uint8_t data[6 * 4];
	size_t length = 0;

	for (size_t i = 0; i < count; i++)
		length = put_word(data, length, words[i]);
	put_frame(out, number, gives, data, length, 0);
}

/* ---- what changes nothing ---------------------------------------------------- */

void
rom_command_greet(rom_command_t *out)
{
	uint8_t data[36] = { 0x07, 0x07, 0x12, 0x20 };

	memset(data + 4, 0x55, sizeof(data) - 4);
	put_frame(out, SYNC, 0, data, sizeof(data), 0);
}

void
rom_command_ask_chip(rom_command_t *out)
{
	put_frame(out, ASK_CHIP, ROM_CHIP_BYTES, NULL, 0, 0);
}

rom_chip_t
rom_chip_read(const uint8_t bytes[static ROM_CHIP_BYTES])
{
	enum { SIGNED = 1 << 0, RESTRICTED = 1 << 2, ESP32S3 = 9 };
	const uint32_t flags = word_at(bytes);
	const uint8_t encrypts = bytes[4];
	const uint32_t number = word_at(bytes + 12);
	bool odd = false;

	/* The chip encrypts where the count of these bits is odd. */
	for (unsigned i = 0; i < 8; i++)
		odd = odd != ((encrypts >> i & 1) != 0);
	return ((rom_chip_t){ .number = number, .is_esp32s3 = number == ESP32S3,
	    .restricted = (flags & RESTRICTED) != 0,
	    .sealed = (flags & SIGNED) != 0 || odd });
}

void
rom_command_attach(rom_command_t *out)
{
	put_words(out, ATTACH_FLASH, 0, (uint32_t[]){ 0, 0 }, 2);
}

void
rom_command_size(rom_command_t *out, smlm_slot_esp32s3_board_t board)
{
	smlm_slot_esp32s3_board_info_t info = {
		.flash_bytes = IMAGE_AT + CAPACITY };

	(void)smlm_slot_esp32s3_board_lookup(board, &info);
	/* No number, the size, and what the loader has for every flash. */
	put_words(out, SET_FLASH, 0, (uint32_t[]){ 0, info.flash_bytes, 0x10000,
	    UNIT, SMLM_SLOT_ESP32S3_WRITE_BYTES, 0xFFFF }, 6);
}

static void
read_flash(rom_command_t *out, uint32_t address)
{
	put_words(out, READ_FLASH, ROM_ANSWER_BYTES,
	    (uint32_t[]){ address, ROM_ANSWER_BYTES }, 2);
}

void
rom_command_read_identity(rom_command_t *out, unsigned part)
{
	read_flash(out, SMLM_SLOT_ESP32S3_IDENTITY_ADDRESS +
	    part % ROM_IDENTITY_PARTS * ROM_ANSWER_BYTES);
}

void
rom_command_read_header(rom_command_t *out, unsigned part)
{
	read_flash(out, HEADER_AT + part % ROM_HEADER_PARTS * ROM_ANSWER_BYTES);
}

void
rom_command_read_first_unit(rom_command_t *out, unsigned part)
{
	read_flash(out, part % ROM_FIRST_UNIT_PARTS * ROM_ANSWER_BYTES);
}

/* ---- registers ---------------------------------------------------------------- */

/* A write of the bits of a register that are set in mask. */
typedef struct rom_write {
	uint32_t	address;
	uint32_t	value;
	uint32_t	mask;
} rom_write_t;

struct rom_operation {
	unsigned	count;
	rom_write_t	writes[3];
};

/* The registers of the block that has the two watchdogs and the flag. */
enum {
	RTC_BLOCK = 0x60008000,
	WATCHDOG_CONFIG = RTC_BLOCK + 0x98,
	WATCHDOG_LOCK = RTC_BLOCK + 0xB0,
	SUPER_WATCHDOG_CONFIG = RTC_BLOCK + 0xB4,
	SUPER_WATCHDOG_LOCK = RTC_BLOCK + 0xB8,
	START_OPTIONS = RTC_BLOCK + 0x12C,
};

#define	EVERY_BIT		UINT32_C(0xFFFFFFFF)
#define	WATCHDOG_KEY		UINT32_C(0x50D83AA1)
#define	SUPER_WATCHDOG_KEY	UINT32_C(0x8F1D312A)
#define	FEEDS_ITSELF		(UINT32_C(1) << 31)
#define	STARTS_THE_LOADER	(UINT32_C(1) << 0)

const rom_operation_t	rom_end_watchdog = { 3, {
	{ WATCHDOG_LOCK, WATCHDOG_KEY, EVERY_BIT },
	{ WATCHDOG_CONFIG, 0, EVERY_BIT },
	{ WATCHDOG_LOCK, 0, EVERY_BIT } } };
const rom_operation_t	rom_feed_watchdog = { 3, {
	{ SUPER_WATCHDOG_LOCK, SUPER_WATCHDOG_KEY, EVERY_BIT },
	{ SUPER_WATCHDOG_CONFIG, FEEDS_ITSELF, FEEDS_ITSELF },
	{ SUPER_WATCHDOG_LOCK, 0, EVERY_BIT } } };
const rom_operation_t	rom_clear_flag = { 1, {
	{ START_OPTIONS, 0, STARTS_THE_LOADER } } };

bool
rom_command_register(rom_command_t *out, const rom_operation_t *operation,
    unsigned step)
{
	const rom_write_t *write;

	if (step >= operation->count)
		return (false);
	write = &operation->writes[step];
	put_words(out, WRITE_REGISTER, 0,
	    (uint32_t[]){ write->address, write->value, write->mask, 0 }, 4);
	return (true);
}

/* ---- erases and writes ---------------------------------------------------------- */

/* Tells of count blocks at the address, for which whole erase units are erased. */
static void
begin(rom_command_t *out, uint32_t address, uint32_t erased, uint32_t count)
{
	put_words(out, FLASH_BEGIN, 0, (uint32_t[]){ erased, count,
	    ROM_BLOCK_BYTES, address, 0 }, 5);
}

/* A block of the count bytes at bytes, erased behind them. */
static void
write_block(rom_command_t *out, uint32_t number, const uint8_t *bytes,
    size_t count)
{
	uint8_t data[16 + ROM_BLOCK_BYTES];
	uint8_t check = 0xEF;

	memset(data, 0, 16);
	(void)put_word(data, 0, ROM_BLOCK_BYTES);
	(void)put_word(data, 4, number);
	memset(data + 16, SMLM_SLOT_ERASED_BYTE, ROM_BLOCK_BYTES);
	memcpy(data + 16, bytes, count);
	for (size_t i = 16; i < sizeof(data); i++)
		check ^= data[i];
	put_frame(out, FLASH_DATA, 0, data, sizeof(data), check);
}

/* ---- the slot ------------------------------------------------------------------- */

void
rom_header_unit(const rom_program_t *program,
    uint8_t unit[static SMLM_SLOT_ESP32S3_ERASE_BYTES])
{
	smlm_slot_header_fields_t header = { .magic = SMLM_SLOT_MAGIC,
	    .format = SMLM_SLOT_FORMAT, .length = (uint32_t)program->size };

	static_assert(sizeof(header.digest) == sizeof(program->digest),
	    "the header holds an image's SHA-256");
	memcpy(header.digest, program->digest, sizeof(header.digest));
	memset(unit, SMLM_SLOT_ERASED_BYTE, UNIT);
	smlm_slot_put_header(unit, &header);
}

bool
rom_command_change(rom_command_t *out, rom_change_t change,
    const rom_program_t *program, uint32_t block)
{
	uint8_t unit[UNIT];
	uint32_t blocks, left;

	if (change == ROM_ERASE_HEADER) {
		if (block != 0)
			return (false);
		begin(out, HEADER_AT, UNIT, 0);
		return (true);
	}
	if (program->size == 0 || program->size > CAPACITY)
		return (false);
	blocks = ((uint32_t)program->size + ROM_BLOCK_BYTES - 1) / ROM_BLOCK_BYTES;
	if (block >= (change == ROM_WRITE_IMAGE ? blocks : 1))
		return (false);
	switch (change) {
	case ROM_ERASE_HEADER:
		break;
	case ROM_ERASE_IMAGE:
		begin(out, IMAGE_AT, ((uint32_t)program->size + UNIT - 1) / UNIT *
		    UNIT, blocks);
		return (true);
	case ROM_WRITE_IMAGE:
		left = (uint32_t)program->size - block * ROM_BLOCK_BYTES;
		write_block(out, block, program->image + block * ROM_BLOCK_BYTES,
		    left < ROM_BLOCK_BYTES ? left : ROM_BLOCK_BYTES);
		return (true);
	case ROM_ERASE_FOR_HEADER:
		begin(out, HEADER_AT, UNIT, 1);
		return (true);
	case ROM_WRITE_HEADER:
		rom_header_unit(program, unit);
		write_block(out, 0, unit, ROM_BLOCK_BYTES);
		return (true);
	}
	return (false);
}

/* ---- the firmware ----------------------------------------------------------------- */

rom_firmware_t
rom_firmware_of(const uint8_t bytes[static FIRMWARE_FILE_BYTES])
{
	size_t end = FIRMWARE_FILE_BYTES;

	while (end > UNIT && bytes[end - 1] == SMLM_SLOT_ERASED_BYTE)
		end--;
	return ((rom_firmware_t){ .bytes = bytes,
	    .blocks = (uint32_t)((end - UNIT + ROM_BLOCK_BYTES - 1) /
	    ROM_BLOCK_BYTES) });
}

/* Where the range begins; each ends where the file does. */
static uint32_t
compared_from(rom_compared_t range)
{
	return (range == ROM_COMPARED_REST ? UNIT : 0);
}

void
rom_command_digest(rom_command_t *out, rom_compared_t range)
{
	const uint32_t from = compared_from(range);

	put_words(out, DIGEST_FLASH, MD5_TEXT_BYTES,
	    (uint32_t[]){ from, FIRMWARE_FILE_BYTES - from, 0, 0 }, 4);
}

void
rom_firmware_digest(const rom_firmware_t *firmware, rom_compared_t range,
    uint8_t text[static MD5_TEXT_BYTES])
{
	const uint32_t from = compared_from(range);

	md5_text(firmware->bytes + from, FIRMWARE_FILE_BYTES - from, text);
}

bool
rom_command_install(rom_command_t *out, rom_install_t step,
    const rom_firmware_t *firmware, uint32_t block)
{
	enum { FIRST_UNIT_BLOCKS = UNIT / ROM_BLOCK_BYTES };

	switch (step) {
	case ROM_ERASE_FIRST_UNIT:
		if (block != 0)
			return (false);
		begin(out, 0, UNIT, 0);
		return (true);
	case ROM_ERASE_REST:
		if (block != 0)
			return (false);
		begin(out, UNIT, FIRMWARE_FILE_BYTES - UNIT, firmware->blocks);
		return (true);
	case ROM_WRITE_REST:
		if (block >= firmware->blocks)
			return (false);
		write_block(out, block, firmware->bytes + UNIT +
		    block * ROM_BLOCK_BYTES, ROM_BLOCK_BYTES);
		return (true);
	case ROM_ERASE_FOR_FIRST_UNIT:
		if (block != 0)
			return (false);
		begin(out, 0, UNIT, FIRST_UNIT_BLOCKS);
		return (true);
	case ROM_WRITE_FIRST_UNIT:
		if (block >= FIRST_UNIT_BLOCKS)
			return (false);
		write_block(out, block, firmware->bytes + block * ROM_BLOCK_BYTES,
		    ROM_BLOCK_BYTES);
		return (true);
	}
	return (false);
}
