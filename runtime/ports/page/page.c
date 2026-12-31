/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A board that a page draws: page.h.
 *
 * Seeded faults: SMLM_PAGE_SEED_INVERTED drives a pin to the other level;
 * SMLM_PAGE_SEED_UNJUDGED loads without the verdict; SMLM_PAGE_SEED_ANY_SIZE gives
 * room for an image of any size; SMLM_PAGE_SEED_WHOLE_RUN runs past the caller's grant
 * by nine more; and SMLM_PAGE_SEED_CLOCK_BACK lets the clock decrease.
 */

#include <stddef.h>

#include "hosted/stdlib.h"
#include "light.h"
#include "page.h"
#include "page_words.h"
#include "pins.h"
#include "schemas.h"
#include "smlm_image.h"
#include "start.h"
#include "verdict.h"

enum {
	TICK_HZ = 1000000,
	/* The largest image that the board's own firmware takes. */
	IMAGE_BYTES = SMLM_SLOT_RP2040_CAPACITY,
	/*
	 * What the verdict takes beside the image: a pointer for each need, two bits
	 * for each byte of the code, one for each word of the constants, and a room of
	 * its own for the schemas.  These are parts of the image that share no byte, so
	 * an image of needs alone takes the most.  Each of its four loans is rounded up.
	 */
	JUDGING_BYTES = IMAGE_BYTES / SMLM_IMAGE_PROCESS_NEED_SIZE *
	    sizeof(void *) + SMLM_SCHEMAS_SCRATCH_BYTES +
	    4 * 2 * alignof(max_align_t),
};
static_assert(sizeof(void *) * 8 / SMLM_IMAGE_PROCESS_NEED_SIZE >= 2);

/* From this on a double skips whole numbers. */
#define	CLOCK_END	0x1p53

static_assert(SMLM_PAGE_ARENA_BYTES % SMLM_ARENA_ALIGN == 0);

/* The one app of the engine. */
static const smlm_app_id_t the_app = { .number = 1 };

/* The board: all the memory that there is. */
static struct {
	alignas(SMLM_ARENA_ALIGN) uint8_t	arena[SMLM_PAGE_ARENA_BYTES];
	alignas(max_align_t) uint8_t	judging[JUDGING_BYTES];
	alignas(SMLM_ARENA_ALIGN) uint8_t	image[IMAGE_BYTES];
	size_t		judging_used;
	uint32_t	image_bytes;	/* of the room that waits for its start */
	smlm_engine_t	*engine;	/* of the program that runs, or null */
	uint64_t	clock;		/* its last reading for this program */
	uint64_t	wake;
	smlm_page_level_t	levels[SMLM_PINS];
	smlm_page_light_t	lights[SMLM_PINS];
	uint8_t		line[SMLM_TEXT_SHOWN_BYTES];
	bool		line_cut;
	uint32_t	lines_lost;
	uint64_t	lines_told;	/* those said that the caller knows of */
} board;

/* The verdict's memory (hosted/stdlib.h), which a new verdict has whole. */
void *
smlm_page_lend(size_t count, size_t bytes)
{
	const size_t from = board.judging_used;
	size_t all;

	if (__builtin_mul_overflow(count, bytes, &all) ||
	    __builtin_add_overflow(all, alignof(max_align_t) - 1, &all))
		return (NULL);
	all -= all % alignof(max_align_t);
	if (all > sizeof(board.judging) - from)
		return (NULL);
	board.judging_used += all;
	__builtin_memset(&board.judging[from], 0, all);
	return (&board.judging[from]);
}

static uint64_t
port_now([[maybe_unused]] void *ctx)
{
	const double reading = smlm_page_clock();

#ifndef SMLM_PAGE_SEED_CLOCK_BACK
	/* What is no number compares false. */
	if (reading > (double)board.clock && reading < CLOCK_END)
#endif
		board.clock = (uint64_t)reading;
	return (board.clock);
}

/* Nothing interrupts a run: a timer that falls due in one is served at the next. */
static void
port_alarm([[maybe_unused]] void *ctx, [[maybe_unused]] uint64_t at)
{
}

static void
set_level(uint32_t pin, smlm_page_level_t level)
{
	board.levels[pin] = level;
	smlm_page_light_set(&board.lights[pin], level == SMLM_PAGE_LEVEL_HIGH,
	    port_now(NULL));
}

void
smlm_pin_release(uint32_t pin)
{
	set_level(pin, SMLM_PAGE_LEVEL_RELEASED);
}

void
smlm_pin_drive(uint32_t pin, bool high)
{
#ifdef SMLM_PAGE_SEED_INVERTED
	high = !high;
#endif
	set_level(pin, high ? SMLM_PAGE_LEVEL_HIGH : SMLM_PAGE_LEVEL_LOW);
}

/* The board as it is with no program and no room given. */
static void
clear(void)
{
	board.engine = NULL;
	board.image_bytes = 0;
	board.wake = SMLM_NEVER;
	__builtin_memset(board.levels, 0, sizeof(board.levels));
	__builtin_memset(board.lights, 0, sizeof(board.lights));
	board.line_cut = false;
	board.lines_lost = 0;
	board.lines_told = 0;
}

static void
end_program(void)
{
	if (board.engine != NULL)
		smlm_reset_devices(board.engine);
	clear();
}

void
smlm_page_stop(void)
{
	end_program();
	smlm_page_words_clear();
}

uint8_t *
smlm_page_room_for(uint32_t bytes)
{
	smlm_page_stop();
#ifndef SMLM_PAGE_SEED_ANY_SIZE
	if (bytes > IMAGE_BYTES)
		return (NULL);
#endif
	board.image_bytes = bytes;
	return (bytes == 0 ? NULL : board.image);
}

/* Whether the engine may see the image; its answer where it may not is at *out. */
static bool
judged(const smlm_image_t *image, smlm_page_start_t *out)
{
	image_verdict_t verdict;

#ifdef SMLM_PAGE_SEED_UNJUDGED
	return (true);
#endif
	board.judging_used = 0;
	verdict = image_judge(SMLM_ISA_ROLE_APP, smlm_kinds_table,
	    SMLM_KINDS_COUNT, image->bytes, image->size);
	*out = verdict.kind == IMAGE_UNJUDGED ? SMLM_PAGE_START_UNJUDGED :
	    SMLM_PAGE_START_REFUSED;
	return (verdict.kind == IMAGE_ADMITTED);
}

/* An engine for the one app in an arena of null bytes, or null; *config is its own. */
static smlm_engine_t *
new_engine(uint32_t chance, smlm_config_t *config)
{
	const smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL,
	    .base = board.arena, .bytes = sizeof(board.arena) };
	const smlm_port_t port = { .now = port_now, .alarm = port_alarm,
	    .tick_hz = TICK_HZ, .chance = chance };
	smlm_engine_t *engine;

	__builtin_memset(board.arena, 0, sizeof(board.arena));
	if (!smlm_ready_config(sizeof(board.arena), smlm_kinds_table,
	    SMLM_KINDS_COUNT, &smlm_board, config) ||
	    smlm_init(&engine, &arena, 1, config, &port) != SMLM_OK)
		return (NULL);
	return (engine);
}

/* The program's time begins: its clock, and what each light is asked for. */
static void
begin_time(void)
{
	uint64_t now;

	board.clock = 0;
	now = port_now(NULL);
	for (uint32_t pin = 0; pin < SMLM_PINS; pin++)
		board.lights[pin] = (smlm_page_light_t){ .began = now,
		    .changed = now };
}

static smlm_page_start_t
answer_of(smlm_err loaded)
{
	switch (loaded) {
	case SMLM_OK:
		return (SMLM_PAGE_START_STARTED);
	case SMLM_ERR_CATALOG:
		return (SMLM_PAGE_START_NO_DEVICE);
	case SMLM_ERR_MEMORY:
		return (SMLM_PAGE_START_NO_MEMORY);
	default:
		return (SMLM_PAGE_START_NOT_LOADED);
	}
}

smlm_page_start_t
smlm_page_start(uint32_t chance)
{
	const smlm_image_t image = { .bytes = board.image,
	    .size = board.image_bytes };
	smlm_page_start_t answer;
	smlm_config_t config;
	smlm_err loaded;

	if (image.size == 0)
		return (SMLM_PAGE_START_NO_PROGRAM);
	board.image_bytes = 0;
	if (!judged(&image, &answer))
		return (answer);
	begin_time();
	board.engine = new_engine(chance, &config);
	if (board.engine == NULL)
		return (SMLM_PAGE_START_NOT_LOADED);
	loaded = smlm_ready_load(board.engine, &image);
	smlm_page_words_begin(&config, board.engine, &image, loaded);
	if (loaded != SMLM_OK)
		end_program();
	else
		board.wake = 0;
	return (answer_of(loaded));
}

uint32_t
smlm_page_run(uint32_t fuel)
{
	smlm_result_t result;

	if (board.engine == NULL)
		return (0);
	result = smlm_run(board.engine, fuel, SMLM_NEVER);
#ifdef SMLM_PAGE_SEED_WHOLE_RUN
	for (uint32_t more = 0; result.reason == SMLM_RUN_GRANT && more < 9; more++)
		result = smlm_run(board.engine, fuel, SMLM_NEVER);
#endif
	board.wake = result.wake;
	return (result.reason);
}

double
smlm_page_wake_time(void)
{
	return (board.wake == SMLM_NEVER ? __builtin_inf() : (double)board.wake);
}

smlm_page_level_t
smlm_page_level(uint32_t pin)
{
	return (pin < SMLM_PINS ? board.levels[pin] : SMLM_PAGE_LEVEL_RELEASED);
}

double
smlm_page_brightness(uint32_t pin)
{
	if (pin >= SMLM_PINS)
		return (0);
	return (smlm_page_light_share(&board.lights[pin], port_now(NULL)));
}

int32_t
smlm_page_next_line(void)
{
	smlm_text_item_t item;
	uint64_t before, lost;

	board.line_cut = false;
	board.lines_lost = 0;
	if (board.engine == NULL ||
	    !smlm_text_next(board.engine, the_app, &item) ||
	    item.kind == SMLM_TEXT_NOTHING)
		return (SMLM_PAGE_NO_LINE);
	before = item.kind == SMLM_TEXT_RECORD ? item.number : item.said;
	lost = before - board.lines_told;
	board.lines_lost = lost < UINT32_MAX ? (uint32_t)lost : UINT32_MAX;
	if (item.kind != SMLM_TEXT_RECORD) {
		board.lines_told = before;
		(void)smlm_text_release(board.engine, the_app, before);
		return (SMLM_PAGE_NO_LINE);
	}
	__builtin_memcpy(board.line, item.first, item.first_bytes);
	__builtin_memcpy(&board.line[item.first_bytes], item.second,
	    item.second_bytes);
	board.line_cut = item.cut;
	board.lines_told = before + 1;
	(void)smlm_text_release(board.engine, the_app, before + 1);
	return ((int32_t)(item.first_bytes + item.second_bytes));
}

const uint8_t *
smlm_page_line_address(void)
{
	return (board.line);
}

uint32_t
smlm_page_lines_lost(void)
{
	return (board.lines_lost);
}

bool
smlm_page_line_cut(void)
{
	return (board.line_cut);
}

uint32_t
smlm_page_words(void)
{
	smlm_text_item_t item;

	if (board.engine != NULL &&
	    smlm_text_next(board.engine, the_app, &item) &&
	    item.kind != SMLM_TEXT_NOTHING)
		return (0);
	return (smlm_page_words_make(port_now(NULL)));
}
