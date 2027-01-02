/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The store's operations between the runs of a program, on a board (keep.h): a start that
 * reads the range, a first save with its erase, the saves that fill the unit, and the one
 * that goes on to the next.  The program is an image in flash that keeps a strip of color
 * LEDs at work, whose frames the DMA carries; its bytes have the same digest behind it
 * all.  The value that is saved is the firmware's own.  Nothing has to be wired, and what
 * the range held before is lost.
 *
 * It says how long a start's read takes, for how long an erase and a write kept every
 * handler off, and how deep the stack went below the call of each.
 */

#include <stdint.h>
#include <string.h>

#include "chance.h"
#include "flash.h"
#include "keep.h"
#include "rp2.h"
#include "sha256.h"
#include "smlm_kinds.h"
#include "start.h"
#include "unit_turn.h"

enum {
	STARTED = 1,
	ENDED = 2,
	GRANT = 2000,
	SAVES = SMLM_STORE_SLOTS + 1,	/* the last of them in the next unit */
	PAINT = 0xa5,
	/* Below the frame of the function that paints, for what it calls itself. */
	UNPAINTED = 64,
	/* What an operation may take, half of what the ready-made firmware leaves it. */
	STACK_BYTES = 1024,
};

const uint64_t smlm_rp2_run_deadline_us = SMLM_RP2_RUN_DEADLINE_US;

extern uint8_t smlm_rp2_stack_limit[];
extern const smlm_board_t smlm_board;

[[gnu::section(".images"), gnu::aligned(8)]] static const uint8_t program[] = {
#embed "rainbow.img"
};

static uint8_t bytes[SMLM_STORE_NUMBER_BYTES];
static smlm_store_value_t value;

/* The longest that an erase and a write kept every handler off. */
static uint32_t longest_erase, longest_write;

static void
say(const char *what, uint32_t number)
{
	char line[64], digits[10];
	size_t at = strlen(what), count = 0;

	memcpy(line, what, at);
	line[at++] = ' ';
	do
		digits[count++] = (char)('0' + number % 10);
	while ((number /= 10) != 0);
	while (count > 0)
		line[at++] = digits[--count];
	line[at] = '\0';
	smlm_rp2_run_out(line);
}

/*
 * How deep the stack goes below the frame of this function in an erase of a unit, or in a
 * write of its first page that leaves it erased: with the boot ROM's frames, which no
 * bound over the firmware's code counts.  What is counted is no less than the
 * operation's: a handler that runs behind it uses that stack too.
 */
[[gnu::noinline]] static uint32_t
depth(bool erases)
{
	static smlm_rp2_page_t page;
	uint8_t *const end = (uint8_t *)__builtin_frame_address(0) - UNPAINTED;
	const uint8_t *deepest = smlm_rp2_stack_limit;
	smlm_rp2_flash_done_t done;

	memset(&page, 0xff, sizeof(page));
	for (volatile uint8_t *p = smlm_rp2_stack_limit; p < end; p++)
		*p = PAINT;
	done = erases ? smlm_rp2_flash_erase(SMLM_RP2_FLASH_STORE, 0) :
	    smlm_rp2_flash_write(SMLM_RP2_FLASH_STORE, 0, 0, &page, 1);
	while (deepest < end && *deepest == PAINT)
		deepest++;
	return (done.end == SMLM_RP2_FLASH_DONE ?
	    (uint32_t)(end + UNPAINTED - deepest) : UINT32_MAX);
}

/* The value as the range has it, and how long the reading took. */
static uint32_t
start(void)
{
	const uint64_t from = smlm_rp2_now_us();

	memset(bytes, 0, sizeof(bytes));
	value = (smlm_store_value_t){ .key = 1, .bytes = bytes,
	    .kind = SMLM_STORE_VALUE_KIND_NUMBER,
	    .most = SMLM_STORE_NUMBER_BYTES,
	    .length = SMLM_STORE_NUMBER_BYTES };
	smlm_store_begin(&smlm_rp2_kept.store, &value, 1, SMLM_RP2_TICK_HZ,
	    SMLM_STORE_RP2040_PACE_MS);
	smlm_rp2_keep_start(&smlm_rp2_kept);
	return ((uint32_t)(smlm_rp2_now_us() - from));
}

static uint64_t spent;		/* by the program, in fuel */

/* A pass; for how long an operation in it kept every handler off, 0 without one. */
static uint32_t
pass(smlm_engine_t *engine)
{
	const uint64_t held = smlm_rp2_held_us;
	uint32_t held_us;
	smlm_result_t result;

	smlm_rp2_feed();
	smlm_rp2_doorbell_clear();
	result = smlm_rp2_keep_run(&smlm_rp2_kept, engine, GRANT);
	spent += result.spent;
	held_us = (uint32_t)(smlm_rp2_held_us - held);
	smlm_rp2_idle_until(result.wake);
	return (held_us);
}

static uint32_t
greater(uint32_t a, uint32_t b)
{
	return (a > b ? a : b);
}

static smlm_engine_t *
engine_of_the_program(void)
{
	const smlm_image_t image = { .bytes = program, .size = sizeof(program) };
	const smlm_arena_t arena = smlm_rp2_arena();
	smlm_engine_t *engine;
	smlm_config_t config;

	if (!smlm_ready_config(arena.bytes, smlm_kinds_table, SMLM_KINDS_COUNT,
	    &smlm_board, &config) || smlm_rp2_init_in(&engine, &arena, &config,
	    smlm_rp2_chance()) != SMLM_OK || smlm_ready_load(engine, &image) !=
	    SMLM_OK)
		return (NULL);
	return (engine);
}

/* One save, which is a write, behind an erase where erases says so. */
static bool
save(smlm_engine_t *engine, bool erases)
{
	const uint32_t operations = erases ? 2 : 1;
	/* Another number than the range has, whatever that is. */
	const uint8_t number[SMLM_STORE_NUMBER_BYTES] = {
	    (uint8_t)(bytes[0] + 1) };
	uint32_t held_us[2], count = 0;

	smlm_store_change(&smlm_rp2_kept.store, 0, number, sizeof(number),
	    smlm_rp2_now_us());
	while (smlm_store_wake(&smlm_rp2_kept.store) != SMLM_NEVER) {
		const uint32_t us = pass(engine);

		if (us != 0 && count++ < operations)
			held_us[count - 1] = us;
	}
	if (count != operations || smlm_rp2_kept.store.state != SMLM_STORE_SAVING)
		return (false);
	longest_write = greater(longest_write, held_us[count - 1]);
	if (erases)
		longest_erase = greater(longest_erase, held_us[0]);
	return (true);
}

static const char *
saves(smlm_engine_t *engine)
{
	smlm_process_health_t health;
	uint8_t last;

	for (uint32_t i = 0; i < SAVES; i++) {
		const uint64_t before = spent;

		if (!save(engine, i % SMLM_STORE_SLOTS == 0))
			return ("a save took other operations than it needs");
		/* The value rests for longer than the program between two frames. */
		if (spent == before)
			return ("the program stood still");
		smlm_rp2_run_out("a save has ended");
	}
	if (!smlm_health_process(engine, (smlm_app_id_t){ 1 }, 0, &health) ||
	    health.faults != 0)
		return ("the program has failed");
	last = bytes[0];
	start();
	if (bytes[0] != last)
		return ("a start does not read the last save");
	return (NULL);
}

static const char *
run(void)
{
	uint8_t before[SMLM_SHA256_BYTES], after[SMLM_SHA256_BYTES];
	smlm_engine_t *engine;
	const char *wrong;
	uint32_t erase, write;

	smlm_sha256(program, sizeof(program), before);
	erase = depth(true);
	write = depth(false);
	if (erase == UINT32_MAX || write == UINT32_MAX)
		return ("an operation failed");
	say("stack below an erase, bytes", erase);
	say("stack below a write, bytes", write);
	if (erase > STACK_BYTES || write > STACK_BYTES)
		return ("an operation takes more of the stack than it may");
	engine = engine_of_the_program();
	if (engine == NULL)
		return ("no engine");
	say("a start reads the range, us", start());
	wrong = saves(engine);
	if (wrong != NULL)
		return (wrong);
	smlm_sha256(program, sizeof(program), after);
	if (memcmp(before, after, sizeof(before)) != 0)
		return ("the image has changed");
	say("longest erase, us", longest_erase);
	say("longest write, us", longest_write);
	return (NULL);
}

void
smlm_rp2_main(void)
{
	const char *wrong;

	smlm_rp2_console_init();
	smlm_rp2_run_begin(SMLM_RP2_BUILD);
	smlm_rp2_progress(STARTED);
	wrong = run();
	if (wrong != NULL)
		smlm_rp2_run_out(wrong);
	smlm_rp2_run_end(wrong == NULL ? SMLM_RUN_RESULT_PASSED :
	    SMLM_RUN_RESULT_FAILED, 0);
	smlm_rp2_progress(ENDED);
}
