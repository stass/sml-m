/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a start on the ESP32-S3 decides from the chip's record of its reset and from the
 * identity of the board's flash.
 */

#include "esp32s3/chip_start.h"
#include "smlm_slot.h"
#include "unit.h"

enum {
	MB = 1024 * 1024,
	SLOT_END = SMLM_SLOT_ESP32S3_IMAGE_ADDRESS + SMLM_SLOT_ESP32S3_CAPACITY,
};

/* Every reason that the manual's table of resets has a number for. */
static void
test_reasons(smlm_unit_t *unit)
{
	static const struct {
		uint32_t	reason;
		bool		failed;
	} table[] = {
		{ 0x01, false },	/* power */
		{ 0x03, false },	/* software, the digital part */
		{ 0x05, false },	/* the end of a deep sleep */
		{ 0x07, false },	/* main watchdog 0, the digital part */
		{ 0x08, true },		/* main watchdog 1, the digital part */
		{ 0x09, false },	/* the RTC's watchdog, the digital part */
		{ 0x0B, false },	/* main watchdog 0, a processor */
		{ 0x0C, false },	/* software, a processor */
		{ 0x0D, false },	/* the RTC's watchdog, a processor */
		{ 0x0F, false },	/* low supply */
		{ 0x10, false },	/* the RTC's watchdog, the RTC too */
		{ 0x11, false },	/* main watchdog 1, a processor */
		{ 0x12, false },	/* the super watchdog */
		{ 0x13, false },	/* a glitch of the clock */
		{ 0x14, false },	/* an eFuse that reads wrong */
		{ 0x15, false },	/* the USB port's lines */
		{ 0x16, false },	/* the debug port */
		{ 0x17, false },	/* a glitch of the supply */
	};

	for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); i++)
		SMLM_CHECK_EQ(unit, smlm_esp32s3_failed(table[i].reason),
		    table[i].failed);
	SMLM_CHECK(unit, !smlm_esp32s3_failed(0) && !smlm_esp32s3_failed(0x108));
}

/* A maker's parts of 1, 2, 8 and 32 MB, and one of 64 whose digits go on. */
static void
test_flash(smlm_unit_t *unit)
{
	SMLM_CHECK(unit, !smlm_esp32s3_flash_reaches(0xC84014, SLOT_END));
	SMLM_CHECK(unit, smlm_esp32s3_flash_reaches(0xC84014, MB));
	SMLM_CHECK(unit, !smlm_esp32s3_flash_reaches(0xC84014, MB + 1));
	SMLM_CHECK(unit, smlm_esp32s3_flash_reaches(0xC84015, SLOT_END));
	SMLM_CHECK(unit, smlm_esp32s3_flash_reaches(0xC84017, SLOT_END));
	SMLM_CHECK(unit, !smlm_esp32s3_flash_reaches(0xC84017, 8 * MB + 1));
	SMLM_CHECK(unit, smlm_esp32s3_flash_reaches(0xC84019, 32 * MB));
	SMLM_CHECK(unit, smlm_esp32s3_flash_reaches(0xC84020, 64 * MB));
	SMLM_CHECK(unit, !smlm_esp32s3_flash_reaches(0xC84020, 64 * MB + 1));
}

/* A part that did not answer, and numbers that state no size that a word holds. */
static void
test_no_flash(smlm_unit_t *unit)
{
	SMLM_CHECK(unit, !smlm_esp32s3_flash_reaches(0, 1));
	SMLM_CHECK(unit, !smlm_esp32s3_flash_reaches(0xFFFFFF, 1));
	SMLM_CHECK(unit, !smlm_esp32s3_flash_reaches(0xC80000, 1));
	SMLM_CHECK(unit, !smlm_esp32s3_flash_reaches(0xC84026, 1));
	SMLM_CHECK(unit, !smlm_esp32s3_flash_reaches(0xC840FE, 1));
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_reasons),
	SMLM_UNIT_CASE(test_flash),
	SMLM_UNIT_CASE(test_no_flash),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
