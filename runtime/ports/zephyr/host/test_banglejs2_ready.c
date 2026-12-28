/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the Bangle.js 2 gives the ready-made firmware (glue/boards/banglejs2_ready.c):
 * a slot in RAM that nothing is written beside, a mark, and a start whose way and whose
 * program (ram_start.c) are those of the tables' rows, for each mark and each content
 * of the slot.
 */

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_image.h"
#include "banglejs2.h"
#include "fake_banglejs2.h"
#include "loader.h"
#include "ram_start.h"
#include "restart.h"
#include "sha256.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_ready.h"

enum {
	SLOT_BYTES = SMLM_SLOT_BANGLEJS2_ERASE_BYTES +
	    SMLM_SLOT_BANGLEJS2_CAPACITY,
	UNIT = SMLM_SLOT_BANGLEJS2_ERASE_BYTES,
	IMAGE_BYTES = 300,
	NUMBER = 0x1234,
	PATTERN = 0x5A,
};

static const uint8_t own[] = { 1, 2, 3 };
static uint8_t copy[SLOT_BYTES];
static uint32_t feeds, barriers;
static jmp_buf reset_vector;

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	exit(1);
}

/* ---- what the glue and the start use ---- */

bool
smlm_banglejs2_feed(void)
{
	feeds++;
	return (feeds % 2 != 0);
}

/* What neither the slot nor the start uses: the motor, and a number drawn. */
NRF_GPIO_Type *
smlm_fake_pads(void)
{
	abort();
}

uint32_t
sys_rand32_get(void)
{
	abort();
}

void
__DSB(void)
{
	barriers++;
}

void
smlm_zephyr_reset_now(void)
{
	CHECK(barriers != 0);
	longjmp(reset_vector, 1);
}

smlm_image_t
smlm_zephyr_app_image(void)
{
	return ((smlm_image_t){ .bytes = own, .size = sizeof(own) });
}

/* ---- the slot's memory ---- */

static void
fill(uint8_t value)
{
	memset(copy, value, SLOT_BYTES);
	CHECK(smlm_zephyr_slot_write(0, copy, SLOT_BYTES));
}

static bool
is_copy(void)
{
	return (memcmp(smlm_zephyr_slot().base, copy, SLOT_BYTES) == 0);
}

static void
test_slot(void)
{
	const smlm_zephyr_slot_t slot = smlm_zephyr_slot();
	const uint8_t bytes[7] = { 1, 2, 3, 4, 5, 6, 7 };

	CHECK(slot.unit_bytes == UNIT && slot.block_bytes == 1);
	CHECK(slot.capacity == SLOT_BYTES - UNIT && !slot.erase_first);
	fill(PATTERN);
	CHECK(smlm_zephyr_slot_erase(0));
	memset(copy, SMLM_SLOT_ERASED_BYTE, UNIT);
	CHECK(is_copy());
	CHECK(smlm_zephyr_slot_erase(SLOT_BYTES - UNIT));
	memset(copy + SLOT_BYTES - UNIT, SMLM_SLOT_ERASED_BYTE, UNIT);
	CHECK(is_copy());
	CHECK(smlm_zephyr_slot_write(UNIT + 1, bytes, sizeof(bytes)));
	memcpy(copy + UNIT + 1, bytes, sizeof(bytes));
	CHECK(smlm_zephyr_slot_write(SLOT_BYTES - sizeof(bytes), bytes,
	    sizeof(bytes)));
	memcpy(copy + SLOT_BYTES - sizeof(bytes), bytes, sizeof(bytes));
	CHECK(is_copy());

	/* One byte past the end, and offsets whose end is past every number. */
	CHECK(!smlm_zephyr_slot_erase(SLOT_BYTES - UNIT + 1));
	CHECK(!smlm_zephyr_slot_erase(UINT32_MAX - 1));
	CHECK(!smlm_zephyr_slot_write(SLOT_BYTES - sizeof(bytes) + 1, bytes,
	    sizeof(bytes)));
	CHECK(!smlm_zephyr_slot_write(UINT32_MAX - 1, bytes, sizeof(bytes)));
	CHECK(!smlm_zephyr_slot_write(1, bytes, SIZE_MAX));
	CHECK(is_copy());
}

/* ---- the start ---- */

static void
reset(void *context)
{
	(void)context;
	smlm_zephyr_restart();
}

/* The way of a start that finds this mark, or none for a kind of 0. */
static smlm_start_choice_t
start_with(smlm_slot_mark_kind_t kind)
{
	const smlm_restart_t restart = { .mark = smlm_zephyr_mark(),
	    .reset = reset };
	const smlm_zephyr_start_t why = smlm_zephyr_board_start();

	memset(restart.mark, PATTERN, SMLM_ZEPHYR_MARK_BYTES);
	barriers = 0;
	if (kind != 0 && setjmp(reset_vector) == 0)
		smlm_restart_with_mark(&restart, kind, NUMBER);
	return (smlm_restart_choose(&restart, (smlm_reset_record_t){
	    .power = why.power, .pin = why.pin, .watchdog = why.watchdog,
	    .software = why.software, .other = why.other }));
}

/* A program that says its bytes' digest, as a load leaves it. */
static void
put_program(void)
{
	smlm_slot_header_fields_t header = { .magic = SMLM_SLOT_MAGIC,
	    .format = SMLM_SLOT_FORMAT, .length = IMAGE_BYTES };
	uint8_t image[IMAGE_BYTES], unit[SMLM_SLOT_HEADER_SIZE];

	for (size_t i = 0; i < IMAGE_BYTES; i++)
		image[i] = (uint8_t)i;
	smlm_sha256(image, sizeof(image), header.digest);
	smlm_slot_put_header(unit, &header);
	fill(SMLM_SLOT_ERASED_BYTE);
	CHECK(smlm_zephyr_slot_write(UNIT, image, sizeof(image)));
	CHECK(smlm_zephyr_slot_write(0, unit, sizeof(unit)));
}

/* What a start with this number runs of the slot as it stands. */
static smlm_slot_program_source_t
runs(uint32_t number, smlm_slot_slot_state_t state)
{
	const smlm_zephyr_slot_t slot = smlm_zephyr_slot();
	const smlm_ready_start_t start = smlm_ready_ram_start(&slot, number);

	CHECK(start.slot == (number == SMLM_SLOT_NO_NUMBER ?
	    SMLM_SLOT_SLOT_STATE_NONE : state) && "what the start runs");
	if (start.image.bytes == own)
		return (SMLM_SLOT_PROGRAM_SOURCE_FIRMWARE);
	if (start.image.bytes == slot.base + UNIT &&
	    start.image.size == IMAGE_BYTES)
		return (SMLM_SLOT_PROGRAM_SOURCE_SLOT);
	return (SMLM_SLOT_PROGRAM_SOURCE_NOTHING);
}

/* A start by one row of the tables, over every content of the slot. */
static void
check_row(smlm_slot_ram_start_t row, smlm_slot_mark_kind_t kind)
{
	const smlm_start_choice_t choice = start_with(kind);
	smlm_slot_ram_start_info_t info;

	CHECK(smlm_slot_ram_start_lookup(row, &info));
	CHECK(choice.mode == info.mode);
	CHECK(choice.number == (info.numbered ? NUMBER : SMLM_SLOT_NO_NUMBER));
	/* The mark serves one start. */
	for (size_t i = 0; i < SMLM_SLOT_MARK_SIZE; i++)
		CHECK(smlm_zephyr_mark()[i] == 0);
	if (info.mode == SMLM_SLOT_START_MODE_LOAD)
		return;

	put_program();
	CHECK(runs(choice.number, SMLM_SLOT_SLOT_STATE_PRESENT) == info.loads);
	/* A damaged one is still the program of a start that reads the slot. */
	CHECK(smlm_zephyr_slot_write(UNIT, own, 1));
	CHECK(runs(choice.number, SMLM_SLOT_SLOT_STATE_PRESENT) ==
	    (info.numbered ? SMLM_SLOT_PROGRAM_SOURCE_NOTHING : info.loads));
	fill(PATTERN);
	CHECK(runs(choice.number, SMLM_SLOT_SLOT_STATE_FOREIGN) ==
	    SMLM_SLOT_PROGRAM_SOURCE_FIRMWARE);
	fill(SMLM_SLOT_ERASED_BYTE);
	CHECK(runs(choice.number, SMLM_SLOT_SLOT_STATE_NONE) ==
	    SMLM_SLOT_PROGRAM_SOURCE_FIRMWARE);
}

static void
test_starts(void)
{
	check_row(SMLM_SLOT_RAM_START_NO_MARK, (smlm_slot_mark_kind_t)0);
	check_row(SMLM_SLOT_RAM_START_DONE, SMLM_SLOT_MARK_KIND_DONE);
	check_row(SMLM_SLOT_RAM_START_LOAD, SMLM_SLOT_MARK_KIND_LOAD);
}
static_assert(SMLM_SLOT_RAM_START_COUNT == 3);

/* ---- the load mode over it, and the watchdog ---- */

static bool
erase(void *context, uint32_t offset)
{
	(void)context;
	return (smlm_zephyr_slot_erase(offset));
}

static bool
write_bytes(void *context, uint32_t offset, const uint8_t *bytes, uint32_t count)
{
	(void)context;
	return (smlm_zephyr_slot_write(offset, bytes, count));
}

static uint64_t
now(void *context)
{
	(void)context;
	return (0);
}

/* The loader writes in the units of this slot. */
static void
test_loader_takes_slot(void)
{
	static smlm_loader_t loader;
	const smlm_zephyr_slot_t slot = smlm_zephyr_slot();
	const smlm_loader_port_t port = { .identity = SMLM_SLOT_IDENTITY_START " 0.1 board\n",
	    .unit_bytes = slot.unit_bytes, .block_bytes = slot.block_bytes,
	    .capacity = slot.capacity, .erase_first = slot.erase_first,
	    .erase = erase, .write = write_bytes, .now = now };

	CHECK(smlm_loader_begin(&loader, &port,
	    start_with(SMLM_SLOT_MARK_KIND_LOAD)));
}

int
main(void)
{
	test_slot();
	test_starts();
	test_loader_takes_slot();
	CHECK(smlm_zephyr_watchdog_start() && feeds == 0);
	smlm_zephyr_watchdog_feed();
	CHECK(feeds == 1);
	return (0);
}
