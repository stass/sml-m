/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The normal mode of the ready-made firmware: the engine with the program in the
 * slot, the radio that the program asked for, in a firmware with the radio's driver,
 * SMLM_ZEPHYR_BLUETOOTH, and the report on the console, which is read for the one line
 * that asks for the load mode.  Where the slot is RAM, SMLM_ZEPHYR_SLOT_IN_RAM, the
 * program can be the firmware's own instead (ram_start.h), nothing is read, a hold of
 * the button asks for that mode (hand.h), and only the start behind a load has a
 * console, the radio's, whatever the program is and also where it was refused.
 *
 * With SMLM_ZEPHYR_ROM_LOADER a loader in the chip's ROM writes the slot, so nothing is
 * read and no start answers a command (rom_ready.c).
 *
 * Seeds: a second after the start, SMLM_ZEPHYR_SEED_FAULT has the loop hang and
 * SMLM_ZEPHYR_SEED_HALT has the processor fault.
 */

#ifdef SMLM_ZEPHYR_BLUETOOTH
#include "bluetooth.h"
#endif
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
#include "hand.h"
#endif
#include "loader.h"
#include "pins.h"
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
#include "radio_console.h"
#include "ram_start.h"
#endif
#include "report.h"
#include "serve.h"
#include "smlm_kinds.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_port.h"
#include "smlm_zephyr_ready.h"
#include "start.h"

#if !defined(SMLM_ZEPHYR_SLOT_IN_RAM) && !defined(SMLM_ZEPHYR_ROM_LOADER)
#define	HEARS_REQUEST
#endif

enum {
	/* The fuel of a pass, some milliseconds of a program that spins. */
	GRANT = 100000,
	/* The longest wait, after which the watchdog is fed again. */
	FEED_MS = SMLM_ZEPHYR_WATCHDOG_MS / 4,
};

void
smlm_ready_idle(uint64_t until)
{
	const uint64_t feed = smlm_zephyr_now() + smlm_ready_ticks(FEED_MS);

	smlm_zephyr_idle_until(until < feed ? until : feed);
}

[[noreturn]] void
smlm_ready_fail(void)
{
	smlm_zephyr_wait_for_good();
}

/* The console holds the firmware's lines alone, and the watchdog follows. */
void
smlm_zephyr_fault_record(const smlm_zephyr_fault_t *fault)
{
	(void)fault;
}

#ifdef HEARS_REQUEST
static smlm_request_reader_t	reader;

void
smlm_ready_serve_received(const uint8_t *bytes, size_t count)
{
	smlm_request_reader_take(&reader, bytes, count);
}
#endif

#ifdef SMLM_ZEPHYR_BLUETOOTH
static void
look_at_radio(smlm_ready_radio_t *now)
{
	const bool started = smlm_bluetooth_started();

	*now = (smlm_ready_radio_t){ .started = started,
	    .advertises = smlm_bluetooth_advertises(),
	    .connected = smlm_bluetooth_connected(),
	    .outstanding = smlm_bluetooth_outstanding(),
	    .refused = smlm_bluetooth_refused(),
	    .name_end = started ? smlm_bluetooth_address_number() : 0 };
}
#endif

/* Writes what the console has room for. */
static void
say(smlm_ready_report_t *report, uint64_t now)
{
	const uint32_t opening = smlm_zephyr_usb_opening();
	const char *bytes;
	size_t count, taken;

	do {
		bytes = smlm_ready_report_next(report, now, opening, &count);
		if (bytes == NULL)
			return;
		taken = smlm_zephyr_usb_offer(opening, (const uint8_t *)bytes,
		    count);
		smlm_ready_report_took(report, taken);
	} while (taken == count);
}

/* The engine for the program of this start, with all the memory that is left. */
static smlm_engine_t *
engine_of(const smlm_zephyr_range_t *range, const smlm_config_t *config)
{
	const smlm_arena_t arena = { .base = range->base, .bytes = range->bytes,
	    .memory_class = SMLM_MEMORY_NORMAL };
	smlm_engine_t *engine;

	if (smlm_zephyr_init(&engine, &arena, 1, config) != SMLM_OK)
		smlm_ready_fail();
	return (engine);
}

/* The loop's feed of the watchdog, and by when the button wants the next one. */
static uint64_t
feed(const smlm_restart_t *restart)
{
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	return (smlm_ready_hand_pass(restart));
#if defined(SMLM_ZEPHYR_SPI) || defined(SMLM_ZEPHYR_PULSES)
#error "the loop of a slot in RAM does not look for an exchange that does not end"
#endif
#else
	(void)restart;
#ifdef SMLM_ZEPHYR_SPI
	/* An exchange that does not end is this firmware's failure, which a reset ends. */
	if (smlm_zephyr_spi_stands())
		return (SMLM_NEVER);
#endif
#ifdef SMLM_ZEPHYR_PULSES
	if (smlm_zephyr_recorder_stands())
		return (SMLM_NEVER);
#endif
	smlm_zephyr_watchdog_feed();
	return (SMLM_NEVER);
#endif
}

[[noreturn]] void
smlm_ready_serve(const smlm_restart_t *restart, uint32_t number)
{
	static smlm_ready_report_t report;
#ifndef SMLM_ZEPHYR_ROM_LOADER
	static char result[SMLM_SLOT_ANSWER_LINE_BYTES];
	const smlm_zephyr_slot_t slot = smlm_zephyr_slot();
#else
	smlm_ready_withheld_t why = { 0 };
#endif
	const smlm_zephyr_range_t arena = smlm_zephyr_arena();
	const char *opening = smlm_ready_identity;
	smlm_engine_t *engine = NULL;
	smlm_err err = SMLM_OK;
	smlm_ready_start_t start;
	smlm_config_t config;
	uint64_t now, wake, later, look;

#ifndef SMLM_ZEPHYR_ROM_LOADER
	if (number != SMLM_SLOT_NO_NUMBER) {
		if (!smlm_loader_result_line(smlm_ready_identity, number,
		    result))
			smlm_ready_fail();
		opening = result;
	}
#else
	(void)number;
#endif
#ifdef HEARS_REQUEST
	smlm_request_reader_begin(&reader, restart, number);
#endif
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	if (number != SMLM_SLOT_NO_NUMBER)
		smlm_radio_console_serve(false);
#else
	smlm_zephyr_usb_start();
#endif
	if (!smlm_ready_config(arena.bytes, smlm_kinds_table,
	    SMLM_KINDS_COUNT, &smlm_board, &config))
		smlm_ready_fail();
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	start = smlm_ready_ram_start(&slot, number);
#elif defined(SMLM_ZEPHYR_ROM_LOADER)
	start = smlm_ready_rom_start(&why);
#else
	start = smlm_ready_start(slot.base, slot.unit_bytes,
	    slot.base + slot.unit_bytes, slot.capacity);
#endif
#ifndef SMLM_ZEPHYR_SLOT_IN_RAM
	/* There no code feeds before the loop, which this start may not come to. */
	smlm_zephyr_watchdog_feed();
#endif
	if (start.image.bytes != NULL) {
		engine = engine_of(&arena, &config);
		err = smlm_ready_load(engine, &start.image);
	}
	smlm_ready_report_begin(&report, opening, &config,
	    smlm_zephyr_tick_hz / 2, &start, engine, err);
#ifndef SMLM_ZEPHYR_SEED_NO_REPEAT
	/* Seeded fault: without this, who opens a UART later hears no report. */
	smlm_ready_report_repeat(&report,
	    (uint32_t)smlm_ready_ticks(smlm_zephyr_usb_repeat_ms));
#endif
#ifdef SMLM_ZEPHYR_ROM_LOADER
	smlm_ready_report_withheld(&report, why);
#endif
	if (err != SMLM_OK)
		engine = NULL;
#ifdef SMLM_ZEPHYR_BLUETOOTH
	smlm_ready_report_radio(&report, look_at_radio);
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	if (err == SMLM_OK || number != SMLM_SLOT_NO_NUMBER)
		smlm_bluetooth_start();
#else
	if (err == SMLM_OK)
		smlm_bluetooth_start();
#endif
#endif
	for (;;) {
#ifdef SMLM_ZEPHYR_SEED_FAULT
		if (smlm_zephyr_now() > smlm_zephyr_tick_hz)
			smlm_ready_fail();
#endif
#ifdef SMLM_ZEPHYR_SEED_HALT
		if (smlm_zephyr_now() > smlm_zephyr_tick_hz)
			__builtin_trap();
#endif
		look = feed(restart);
		smlm_zephyr_doorbell_clear();
		wake = engine == NULL ? SMLM_NEVER :
		    smlm_run(engine, GRANT, SMLM_NEVER).wake;
		now = smlm_zephyr_now();
		say(&report, now);
		later = smlm_ready_earlier(look,
		    smlm_ready_report_wake(&report, now));
		smlm_ready_idle(later < wake ? later : wake);
	}
}
