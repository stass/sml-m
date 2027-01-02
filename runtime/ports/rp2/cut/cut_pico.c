/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The firmware of the Pico whose power is cut (README.md).  It does what the computer
 * asks over the serial line, one thing at a time, and decides nothing: which operation
 * falls on which pages, and what they then have to hold, is known off this board.
 *
 * A command that did not arrive as its CRC-32 says is answered "garbled" and not done.
 * Its numbers have a fixed count of digits to the base 16:
 *
 *   l CC        the bytes of CC pages follow, in frames; answers their CRC-32
 *   w UU PP CC  a write of the first CC of those pages to unit UU from page PP on
 *   e UU        an erase of unit UU
 *   t NN        NN readings of the range: a line of each unit with the CRC-32 of each
 *               of its pages in the first, and a line for each page that reads
 *               otherwise in a later one; then the units in front of the range and behind
 *               it; and "ended" with the count of these lines
 *   p UU PP     a page's bytes
 *   g           a digest of every block of 64 KiB of the flash, without the range, and
 *               "ended" as above
 *   b           the boot ROM's loader
 *
 * An operation is marked on the line before, at its beginning and at its end (wire.h).
 * Every reading is past the flash's cache.
 */

#include <stdint.h>
#include <string.h>

#include "flash.h"
#include "pico_block.h"
#include "rp2.h"
#include "wire.h"

const uint64_t smlm_rp2_run_deadline_us = SMLM_RP2_RUN_DEADLINE_US;

enum {
	UNIT_BYTES = SMLM_RP2_FLASH_PAGES * SMLM_RP2_FLASH_PAGE_BYTES,
	BLOCK_BYTES = 0x10000,
	RANGE_END = PICO_RANGE + SMLM_RP2_FLASH_STORE_UNITS * UNIT_BYTES,
};

/* The pages to write, and what a unit reads as. */
static smlm_rp2_page_t loaded[SMLM_RP2_FLASH_PAGES];
static smlm_rp2_page_t seen[SMLM_RP2_FLASH_PAGES];
static uint32_t first[SMLM_RP2_FLASH_STORE_UNITS][SMLM_RP2_FLASH_PAGES];

/* The lines of the answer that is being given. */
static uint32_t said;

static uint32_t
crc_over(uint32_t crc, const volatile void *bytes, size_t count)
{
	static const uint32_t of_nibble[16] = {
		0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac,
		0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
		0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c,
		0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c,
	};
	const volatile uint8_t *from = bytes;

	crc = ~crc;
	while (count-- > 0) {
		crc ^= *from++;
		crc = crc >> 4 ^ of_nibble[crc & 0xf];
		crc = crc >> 4 ^ of_nibble[crc & 0xf];
	}
	return (~crc);
}

static void
mark(uint8_t which)
{
	cut_wire_send(&which, 1);
}

/* Sends a line, and its CRC-32 behind it. */
static void
say(const char *from, const char *to)
{
	char check[10], *end = check;

	*end++ = ' ';
	end = cut_put_hex(end, crc_over(0, from, (size_t)(to - from)), 8);
	*end++ = '\n';
	cut_wire_send(from, (size_t)(to - from));
	cut_wire_send(check, (size_t)(end - check));
	said++;
}

static void
say_text(const char *text)
{
	say(text, text + strlen(text));
}

static void
say_ended(void)
{
	char line[16], *end;

	end = cut_put_text(line, "ended ");
	end = cut_put_hex(end, said, 8);
	say(line, end);
}

/* Waits for a whole frame.  What a silence follows before it is whole was none. */
static void
take_frame(uint8_t frame[static CUT_FRAME_BYTES])
{
	bool lost = false, is_silent = false;
	uint64_t since = 0;

	for (uint32_t have = 0; have < CUT_FRAME_BYTES; ) {
		const int32_t byte = cut_wire_take(&lost);

		if (byte >= 0) {
			frame[have++] = (uint8_t)byte;
			is_silent = false;
			continue;
		}
		smlm_rp2_feed();
		if (!is_silent)
			since = smlm_rp2_now_us();
		else if (smlm_rp2_now_us() - since >= CUT_SILENCE_US)
			have = 0;
		is_silent = true;
	}
}

/* Answers the CRC-32 of what arrived, by which a byte that was lost is seen. */
static void
load(uint32_t count)
{
	char line[16], *end;

	for (uint32_t at = 0; at < count * sizeof(loaded[0]);
	    at += CUT_FRAME_BYTES)
		take_frame((uint8_t *)loaded + at);
	end = cut_put_text(line, "l ");
	end = cut_put_hex(end, crc_over(0, loaded, count * sizeof(loaded[0])), 8);
	say(line, end);
}

/* Erases unit, or writes count of the loaded pages to it, marked, and answers the end. */
static void
operate(bool erases, uint32_t unit, uint32_t page, uint32_t count)
{
	static const char *const ends[] = {
		[SMLM_RP2_FLASH_DONE] = "done ",
		[SMLM_RP2_FLASH_REFUSED] = "refused ",
		[SMLM_RP2_FLASH_DIFFERS] = "differs ",
	};
	smlm_rp2_flash_done_t done;
	char line[24], *end;

#ifdef SMLM_RP2_SEED_CUT_SPILLS
	/* The seed: a byte of the page behind those of a write is written too. */
	memset(seen, 0xff, sizeof(seen[0]));
	seen[0].bytes[0] = 0;
	if (!erases)
		(void)smlm_rp2_flash_write(SMLM_RP2_FLASH_STORE, unit,
		    page + count, seen, 1);
#endif
	mark(CUT_MARK_LEAD);
	cut_wait(CUT_LEAD_US);
	mark(CUT_MARK_BEGINS);
	done = erases ? smlm_rp2_flash_erase(SMLM_RP2_FLASH_STORE, unit) :
	    smlm_rp2_flash_write(SMLM_RP2_FLASH_STORE, unit, page, loaded,
	    count);
	mark(CUT_MARK_ENDED);
	end = cut_put_text(line, ends[done.end]);
	end = cut_put_hex(end, done.masked_us, 8);
	say(line, end);
}

/* A unit's pages in this reading: all of them in the first, and the changed ones later. */
static void
tell_unit(uint32_t unit, bool is_first)
{
	char line[8 + SMLM_RP2_FLASH_PAGES * 9], *end;
	uint32_t *const known = first[unit];

	(void)smlm_rp2_flash_read(SMLM_RP2_FLASH_STORE, unit, 0, seen,
	    SMLM_RP2_FLASH_PAGES);
	end = cut_put_text(line, "t ");
	end = cut_put_hex(end, unit, 2);
	for (uint32_t page = 0; page < SMLM_RP2_FLASH_PAGES; page++) {
		const uint32_t crc = crc_over(0, &seen[page], sizeof(seen[page]));

		if (is_first) {
			known[page] = crc;
			*end++ = ' ';
			end = cut_put_hex(end, crc, 8);
		} else if (crc != known[page]) {
			char other[24], *at;

			at = cut_put_text(other, "d ");
			at = cut_put_hex(at, unit, 2);
			*at++ = ' ';
			at = cut_put_hex(at, page, 2);
			*at++ = ' ';
			at = cut_put_hex(at, crc, 8);
			say(other, at);
		}
	}
	if (is_first)
		say(line, end);
}

static void
tell_rest(const char *name, uint32_t offset, uint32_t bytes)
{
	char line[32], *end;

	smlm_rp2_feed();
	end = cut_put_text(line, name);
	end = cut_put_hex(end, offset, 6);
	*end++ = ' ';
	end = cut_put_hex(end, crc_over(0, pico_block_past_cache(offset), bytes), 8);
	say(line, end);
}

static void
tell_range(uint32_t readings)
{
	said = 0;
	for (uint32_t i = 0; i < readings; i++)
		for (uint32_t unit = 0; unit < SMLM_RP2_FLASH_STORE_UNITS; unit++) {
			smlm_rp2_feed();
			tell_unit(unit, i == 0);
		}
	tell_rest("o ", PICO_RANGE - UNIT_BYTES, UNIT_BYTES);
	tell_rest("o ", RANGE_END, UNIT_BYTES);
	say_ended();
}

/* The blocks that the range lies in are told in the pieces around it. */
static void
tell_flash(void)
{
	said = 0;
	for (uint32_t block = 0; block < PICO_FLASH_BYTES; block += BLOCK_BYTES) {
		const uint32_t end = block + BLOCK_BYTES;

		if (end <= PICO_RANGE || block >= RANGE_END) {
			tell_rest("g ", block, BLOCK_BYTES);
			continue;
		}
		if (block < PICO_RANGE)
			tell_rest("g ", block, PICO_RANGE - block);
		if (end > RANGE_END)
			tell_rest("g ", RANGE_END, end - RANGE_END);
	}
	say_ended();
}

static void
tell_page(uint32_t unit, uint32_t page)
{
	char line[2 * SMLM_RP2_FLASH_PAGE_BYTES + 8], *end;

	if (!smlm_rp2_flash_read(SMLM_RP2_FLASH_STORE, unit, page, seen, 1)) {
		say_text("refused");
		return;
	}
	end = cut_put_text(line, "p ");
	for (uint32_t i = 0; i < SMLM_RP2_FLASH_PAGE_BYTES; i++)
		end = cut_put_hex(end, seen[0].bytes[i], 2);
	say(line, end);
}

/* Which firmware this is, and whether the chip has been without its supply. */
static void
greet(void)
{
	char line[40], *end;

	end = cut_put_text(line, "hello ");
	end = cut_put_hex(end, SMLM_RP2_BUILD, 8);
	end = cut_put_text(end, pico_block_had_power_on() ? " power" : " other");
	say(line, end);
}

static void
obey(const uint8_t *frame)
{
	uint32_t a = 0, b = 0, c = 0, check;
	const bool one = cut_hex(frame + 2, 2, &a);
	const bool two = one && cut_hex(frame + 5, 2, &b);
	const bool three = two && cut_hex(frame + 8, 2, &c);

	if (!cut_hex(frame + CUT_TEXT_BYTES, 8, &check) ||
	    check != crc_over(0, frame, CUT_TEXT_BYTES)) {
		say_text("garbled");
		return;
	}
	switch (frame[0]) {
	case 'l':
		if (!one || a > SMLM_RP2_FLASH_PAGES)
			break;
		load(a);
		return;
	case 'w':
		if (!three)
			break;
		operate(false, a, b, c);
		return;
	case 'e':
		if (!one)
			break;
		operate(true, a, 0, 0);
		return;
	case 't':
		if (!one)
			break;
		tell_range(a);
		return;
	case 'p':
		if (!two)
			break;
		tell_page(a, b);
		return;
	case 'g':
		tell_flash();
		return;
	case 'b':
		smlm_rp2_force_reset();
	default:
		break;
	}
	say_text("no such command");
}

void
smlm_rp2_main(void)
{
	uint8_t frame[CUT_FRAME_BYTES];

	cut_wire_begin();
	uart_block_give(CUT_SENDS);
	cut_wait(CUT_SETTLE_US);
	/* Ends what the line read as while nothing drove it. */
	cut_wire_send("\n", 1);
	greet();
	for (;;) {
		take_frame(frame);
		obey(frame);
	}
}
