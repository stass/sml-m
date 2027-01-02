/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The ready-made firmware: it runs the program in the app slot of the board's
 * flash and says on the console how the program fares.  At its start it decides
 * from the slot's bytes, and nothing it does changes them; a board whose slot
 * holds no program that runs is as healthy as one that has it.  With SMLM_READY_KEEPS
 * it also keeps the program's values without power, in a range of the flash that is
 * none of the slot's: an operation on it takes its turn between two runs (keep.h).
 *
 * It has no run deadline, so each pass of its loop feeds the watchdog, and the
 * mark that startup leaves goes on standing: a failure of the firmware itself
 * ends in the chip's loader.  A program that never yields comes back to the loop
 * at the end of its grant; and the host's request for the loader is answered in
 * the USB handler, whatever runs.  The console is written as it has room, and
 * nothing that it receives is read.
 *
 * SMLM_READY_BOARD is the board's name, and SMLM_READY_RELEASE the version.  With
 * SMLM_READY_PICOS the firmware serves the Raspberry Pi Pico and the Pico W: the
 * line in its flash has the words that their names share, and the reports name the
 * one that it runs on.
 * Seeds: SMLM_READY_SEED_FAULT faults a second after its start; the link check
 * refuses SMLM_READY_SEED_READS, which takes what the console has received,
 * SMLM_READY_SEED_WAITS, whose writer waits for the console's reader, and
 * SMLM_READY_SEED_IDENTITY, whose identity line is none; the stack bound refuses
 * SMLM_READY_SEED_RECHECKS, which checks the slot again in an interrupt, and
 * SMLM_READY_SEED_SELDOM_ELSEWHERE, whose device interrupt does USB's work.  With
 * SMLM_READY_WATCH_PIN the firmware leaves in the witness how often the pin's
 * level has changed since the start, for a board with nothing wired to it, and as
 * its progress the bytes that an app can have.
 */

#include "chance.h"
#include "drivers.h"
#include "image_kinds.h"
#ifdef SMLM_READY_KEEPS
#include "keep.h"
#endif
#include "pin_level.h"
#include "pins.h"
#include "report.h"
#include "rp2.h"
#include "start_record.h"
#include "start.h"
#ifdef SMLM_READY_PICOS
#include "which_pico.h"
#endif

enum {
	/* The fuel of a pass, some milliseconds of a program that spins. */
	GRANT = 2000,
	/* Between two reports of a change. */
	PAUSE_US = SMLM_RP2_TICK_HZ / 2,
	SEED_FAULT_US = SMLM_RP2_TICK_HZ,
};

const uint64_t smlm_rp2_run_deadline_us = SMLM_RP2_RUN_DEADLINE_US;

/* What an identity line says after its first word: the version and the board. */
#define	RUNS_ON(board)	" " SMLM_READY_RELEASE " " board "\n"

/*
 * The identity line for whoever reads the flash, and for the console unless the
 * firmware serves two boards.
 */
[[gnu::section(".identity"), gnu::used,
    gnu::retain]] static const char identity[] =
#ifndef SMLM_READY_SEED_IDENTITY
    SMLM_SLOT_IDENTITY_START
#endif
    RUNS_ON(SMLM_READY_BOARD);

#if !defined(SMLM_READY_SEED_SLOT_HEADER) && \
    !defined(SMLM_READY_SEED_REACHES_SLOT)
/* The first byte of an empty slot; the link fills the header's unit with it. */
[[gnu::section(".slot_header"), gnu::used,
    gnu::retain]] static const unsigned char no_program =
    SMLM_SLOT_ERASED_BYTE;
#endif

static smlm_ready_report_t report;

/* The board that the firmware runs on: its table, and the line that names it. */
typedef struct here {
	const smlm_board_t	*board;
	const char		*identity;
} here_t;

static here_t
find_board(void)
{
#ifdef SMLM_READY_PICOS
	if (smlm_rp2040_is_pico_w())
		return ((here_t){ &smlm_board_pico_w, SMLM_SLOT_IDENTITY_START
		    RUNS_ON("Raspberry Pi Pico W") });
	return ((here_t){ &smlm_board, SMLM_SLOT_IDENTITY_START
	    RUNS_ON("Raspberry Pi Pico") });
#else
	return ((here_t){ &smlm_board, identity });
#endif
}

/*
 * The arena for the one image that is loaded, of null bytes for none.  With
 * SMLM_READY_TAKES_DRIVERS it has the SRAM of the drivers' code that the image has no
 * use for, and the code that it has a use for is there from now on; and where the firmware
 * keeps values, the room for those is there too if the image names one.
 */
static smlm_arena_t
arena_for([[maybe_unused]] const smlm_image_t *image)
{
#ifdef SMLM_READY_TAKES_DRIVERS
	static_assert(SMLM_KINDS_COUNT <= SMLM_IMAGE_KINDS_MAX);
	const uint32_t named = smlm_image_kinds(image, smlm_kinds_table,
	    SMLM_KINDS_COUNT);

#ifdef SMLM_READY_KEEPS
	return (smlm_rp2_keep_take(named));
#else
	return (smlm_rp2_take_drivers(named));
#endif
#else
	return (smlm_rp2_arena());
#endif
}

/* The engine for the program in the slot, with all the memory that is left. */
static smlm_engine_t *
engine_of(const smlm_arena_t *arena, const smlm_config_t *config)
{
	smlm_engine_t *engine;

	/* The firmware's own fault: the board goes to its loader. */
	if (smlm_rp2_init_in(&engine, arena, config, smlm_rp2_chance()) !=
	    SMLM_OK)
		smlm_rp2_force_reset();
	return (engine);
}

/* Writes what the console has room for. */
static void
say(uint64_t now)
{
	const uint32_t opening = smlm_rp2_console_opening();
	const char *bytes;
	size_t count, taken;

	do {
		bytes = smlm_ready_report_next(&report, now, opening, &count);
		if (bytes == NULL)
			return;
#ifndef SMLM_READY_SEED_WAITS
		taken = smlm_rp2_console_offer(opening, bytes, count);
#else
		smlm_rp2_console_write(bytes, count);
		taken = count;
#endif
		smlm_ready_report_took(&report, taken);
	} while (taken == count);
}

#ifdef SMLM_READY_WATCH_PIN
/* Counts the changes of the level that the pin is driven to. */
static void
watch(void)
{
	static bool high;
	const bool is = (smlm_rp2_pin_levels() >> SMLM_READY_WATCH_PIN &
	    1u) != 0;

	if (is != high)
		smlm_rp2040_witness.value++;
	high = is;
}
#endif

#ifdef SMLM_READY_SEED_RECHECKS
/* Seeded fault: an interrupt that runs what the build leaves in flash. */
void
smlm_rp2_device_irq(void)
{
	(void)smlm_ready_start(
	    (const uint8_t *)SMLM_CHIP_SLOT(HEADER_ADDRESS),
	    SMLM_CHIP_SLOT(ERASE_BYTES),
	    (const uint8_t *)SMLM_CHIP_SLOT(IMAGE_ADDRESS),
	    SMLM_CHIP_SLOT(CAPACITY));
}
#endif

#ifdef SMLM_READY_SEED_SELDOM_ELSEWHERE
/* Seeded fault: an interrupt other than USB's that does what USB's alone may. */
void
smlm_rp2_device_irq(void)
{
	smlm_rp2_usb();
}
#endif

/*
 * A grant of the program, and in front of it an operation on what it keeps, if one is due;
 * the instant at which either has more to do.
 */
static uint64_t
run(smlm_engine_t *engine)
{
#ifdef SMLM_READY_KEEPS
	if (smlm_rp2_kept != NULL)
		return (smlm_rp2_keep_run(smlm_rp2_kept, engine, GRANT).wake);
#endif
	return (smlm_run(engine, GRANT, SMLM_NEVER).wake);
}

/* One pass: what the program has to do, if one runs, and what there is to say. */
static void
pass(smlm_engine_t *engine)
{
	uint64_t now, later, wake = SMLM_NEVER;

	smlm_rp2_feed();
	smlm_rp2_doorbell_clear();
	if (engine != NULL)
		wake = run(engine);
#ifdef SMLM_READY_WATCH_PIN
	watch();
#endif
	now = smlm_rp2_now_us();
#ifdef SMLM_READY_SEED_FAULT
	/* Seeded fault: a load from an odd address, which HardFault takes. */
	if (now > SEED_FAULT_US)
		(void)*(volatile uint32_t *)((uintptr_t)&report + 1);
#endif
	say(now);
	later = smlm_ready_report_wake(&report, now);
	smlm_rp2_idle_until(later < wake ? later : wake);
}

/*
 * If the program has a value to keep: what the board kept is the value's before the first
 * run, where err says that the program runs, and the report says how the board saves.
 */
static void
begin_kept([[maybe_unused]] smlm_err err)
{
#ifdef SMLM_READY_KEEPS
	if (smlm_rp2_kept == NULL)
		return;
	if (err == SMLM_OK)
		smlm_rp2_keep_start(smlm_rp2_kept);
	smlm_ready_report_store(&report, &smlm_rp2_kept->store,
	    SMLM_STORE_RP2040_PACE_MS);
#endif
}

/*
 * Loads the program in the slot, if it holds one, and prepares the reports; null
 * where none runs.  Never inlined: a caller that took it in would keep its frame
 * under every run.
 */
[[gnu::noinline]] static smlm_engine_t *
begin(void)
{
	const uint8_t *const header =
	    (const uint8_t *)SMLM_CHIP_SLOT(HEADER_ADDRESS);
	const uint8_t *const image =
	    (const uint8_t *)SMLM_CHIP_SLOT(IMAGE_ADDRESS);
	smlm_engine_t *engine = NULL;
	smlm_err err = SMLM_OK;
	smlm_ready_start_t start;
	smlm_config_t config;
	smlm_arena_t arena;
	here_t here;

	start = smlm_ready_start(header, SMLM_CHIP_SLOT(ERASE_BYTES), image,
	    SMLM_CHIP_SLOT(CAPACITY));
	smlm_rp2_feed();
	arena = arena_for(&start.image);
	here = find_board();
	if (!smlm_ready_config(arena.bytes, smlm_kinds_table,
	    SMLM_KINDS_COUNT, here.board, &config))
		smlm_rp2_force_reset();
#ifdef SMLM_READY_WATCH_PIN
	smlm_rp2_progress(config.normal_bytes);
#endif
	if (start.image.bytes != NULL) {
		engine = engine_of(&arena, &config);
		err = smlm_ready_load(engine, &start.image);
	}
	smlm_ready_report_begin(&report, here.identity, &config, PAUSE_US, &start,
	    engine, err);
	begin_kept(err);
	return (err == SMLM_OK ? engine : NULL);
}

void
smlm_rp2_main(void)
{
	smlm_engine_t *engine;

	smlm_chip_record_value(0);
	smlm_rp2_console_init();
#ifdef SMLM_READY_SEED_READS
	smlm_rp2_console_discard();
#endif
	engine = begin();
	for (;;)
		pass(engine);
}
