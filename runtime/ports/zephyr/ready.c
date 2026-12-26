/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The ready-made firmware of a board whose console is its own USB device.  Each
 * start takes one of two ways, decided before anything that can fail: the normal
 * one runs the program in the slot and says on the console how it fares; the
 * load mode has no engine and writes the slot with what the console brings.
 * Nothing on the normal way reaches the slot's writer, and nothing in the load mode
 * starts the radio, beside which flash is not written.
 *
 * The board's delivered loader starts a newly installed firmware by a reset by
 * software, and every reset of this firmware's own leaves a word that such a
 * start lacks.  A start that the loader brought so clears the slot and restarts.
 *
 * Whatever hangs or halts, the watchdog's reset leads to the load mode.
 *
 * SMLM_READY_BOARD is the board's name, and SMLM_READY_RELEASE the version.
 * Seeds: SMLM_ZEPHYR_SEED_NOT_INSTALLED takes no start for an installation's;
 * SMLM_ZEPHYR_SEED_FAULT stops feeding the watchdog a second after the start.
 */

#include <stdatomic.h>

#include "bluetooth.h"
#include "loader.h"
#include "pins.h"
#include "report.h"
#include "restart.h"
#include "smlm_kinds.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_port.h"
#include "smlm_zephyr_ready.h"
#include "start.h"

static_assert(SMLM_ZEPHYR_MARK_BYTES >= SMLM_SLOT_MARK_SIZE);

enum {
	/* The fuel of a pass, some milliseconds of a program that spins. */
	GRANT = 100000,
	MS_PER_S = 1000,
	/* The longest wait, after which the watchdog is fed again. */
	FEED_MS = SMLM_ZEPHYR_WATCHDOG_MS / 4,
	/* Room for the one frame that a computer sends before it waits. */
	RECEIVED_BYTES = 1024,
};

static_assert(RECEIVED_BYTES > SMLM_SLOT_FRAME_LINE_BYTES +
    SMLM_SLOT_REQUEST_LINE_BYTES);

static const char identity[] = SMLM_SLOT_IDENTITY_START " " SMLM_READY_RELEASE
    " " SMLM_READY_BOARD "\n";

/* ---- time --------------------------------------------------------------- */

static uint64_t
ticks_of(uint64_t ms)
{
	return ((ms * smlm_zephyr_tick_hz + MS_PER_S - 1) / MS_PER_S);
}

/* Waits for that time, for the doorbell or for the watchdog's next feed. */
static void
idle(uint64_t until)
{
	const uint64_t feed = smlm_zephyr_now() + ticks_of(FEED_MS);

	smlm_zephyr_idle_until(until < feed ? until : feed);
}

/* The firmware's own failure: the watchdog's reset brings the load mode. */
[[noreturn]] static void
fail(void)
{
	smlm_zephyr_wait_for_good();
}

/* ---- the console's bytes ------------------------------------------------ */

/*
 * Who reads them is settled before the console starts.  The load mode's loop
 * takes them from received, whose writer is the handler alone and which drops
 * what finds no room: the line is then damaged, and its check says so.
 */
static struct {
	bool			load;
	smlm_request_reader_t	reader;
	uint8_t			received[RECEIVED_BYTES];
	_Atomic uint32_t	put;
	_Atomic uint32_t	got;
} console;

void
smlm_zephyr_usb_received(const uint8_t *bytes, size_t count)
{
	uint32_t put;

	if (!console.load) {
		smlm_request_reader_take(&console.reader, bytes, count);
		return;
	}
	put = atomic_load_explicit(&console.put, memory_order_relaxed);
	for (size_t i = 0; i < count; i++) {
		if (put - atomic_load_explicit(&console.got,
		    memory_order_acquire) == RECEIVED_BYTES)
			break;
		console.received[put % RECEIVED_BYTES] = bytes[i];
		put++;
	}
	atomic_store_explicit(&console.put, put, memory_order_release);
	smlm_zephyr_doorbell_ring();
}

static bool
receive(void *context, uint8_t *byte)
{
	const uint32_t got = atomic_load_explicit(&console.got,
	    memory_order_relaxed);

	(void)context;
	if (got == atomic_load_explicit(&console.put, memory_order_acquire))
		return (false);
	*byte = console.received[got % RECEIVED_BYTES];
	atomic_store_explicit(&console.got, got + 1, memory_order_release);
	return (true);
}

/* What the loader says while nobody listens is dropped. */
static size_t
send(void *context, const uint8_t *bytes, size_t count)
{
	const uint32_t opening = smlm_zephyr_usb_opening();

	(void)context;
	return (opening == 0 ? count :
	    smlm_zephyr_usb_offer(opening, bytes, count));
}

/* ---- the restart and the slot ------------------------------------------- */

static void
restart_board(void *context)
{
	(void)context;
	smlm_zephyr_restart();
}

static bool
erase_unit(void *context, uint32_t offset)
{
	(void)context;
	return (smlm_zephyr_slot_erase(offset));
}

static bool
write_blocks(void *context, uint32_t offset, const uint8_t *bytes,
    uint32_t count)
{
	(void)context;
	return (smlm_zephyr_slot_write(offset, bytes, count));
}

static bool
read_bytes(void *context, uint32_t offset, uint8_t *bytes, uint32_t count)
{
	(void)context;
	__builtin_memcpy(bytes, smlm_zephyr_slot().base + offset, count);
	return (true);
}

static uint64_t
now_ms(void *context)
{
	(void)context;
	return (smlm_zephyr_now() * MS_PER_S / smlm_zephyr_tick_hz);
}

/*
 * Whether the board's delivered loader has just put this firmware there: it
 * starts one by a reset by software, which no reset of the firmware's own is.
 */
static bool
is_installed(const smlm_zephyr_start_t *start)
{
#ifdef SMLM_ZEPHYR_SEED_NOT_INSTALLED
	(void)start;
	return (false);
#else
	return (start->software && !start->ours && !start->power &&
	    !start->pin && !start->watchdog && !start->other);
#endif
}

/* The slot may hold a program of an earlier firmware's, which nobody asked for. */
static void
clear_after_installation(void)
{
	const uint8_t *const unit = smlm_zephyr_slot().base;
	uint32_t erased = 0;

	while (erased < SMLM_SLOT_NRF52840_ERASE_BYTES &&
	    unit[erased] == SMLM_SLOT_ERASED_BYTE)
		erased++;
	if (erased == SMLM_SLOT_NRF52840_ERASE_BYTES)
		return;
	if (!smlm_zephyr_slot_erase(0))
		fail();
	smlm_zephyr_restart();
}

/* ---- the two modes ------------------------------------------------------ */

[[noreturn]] static void
load(const smlm_restart_t *restart, smlm_start_choice_t choice)
{
	static smlm_loader_port_t port;
	static smlm_loader_t loader;
	uint64_t due;

	port = (smlm_loader_port_t){ .restart = *restart, .identity = identity,
	    .unit_bytes = SMLM_SLOT_NRF52840_ERASE_BYTES,
	    .block_bytes = SMLM_SLOT_NRF52840_WRITE_BYTES,
	    .capacity = SMLM_SLOT_NRF52840_CAPACITY, .erase_first = true,
	    .erase = erase_unit, .write = write_blocks, .read = read_bytes,
	    .receive = receive, .send = send, .now = now_ms };
	console.load = true;
	if (!smlm_loader_begin(&loader, &port, choice))
		fail();
	smlm_zephyr_usb_start();
	for (;;) {
		smlm_zephyr_watchdog_feed();
		smlm_zephyr_doorbell_clear();
		due = smlm_loader_pass(&loader);
		idle(due == SMLM_NEVER ? due : ticks_of(due));
	}
}

static void
look_at_radio(smlm_ready_radio_t *now)
{
	*now = (smlm_ready_radio_t){ .started = smlm_bluetooth_started(),
	    .advertises = smlm_bluetooth_advertises(),
	    .connected = smlm_bluetooth_connected(),
	    .outstanding = smlm_bluetooth_outstanding(),
	    .refused = smlm_bluetooth_refused(),
	    .name_end = smlm_bluetooth_address_number() };
}

/* Writes what the console has room for, one report at most. */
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

/* The engine for the program in the slot, with all the memory that is left. */
static smlm_engine_t *
engine_of(const smlm_zephyr_range_t *range, const smlm_config_t *config)
{
	const smlm_arena_t arena = { .base = range->base, .bytes = range->bytes,
	    .memory_class = SMLM_MEMORY_NORMAL };
	smlm_engine_t *engine;

	if (smlm_zephyr_init(&engine, &arena, 1, config) != SMLM_OK)
		fail();
	return (engine);
}

[[noreturn]] static void
run(const smlm_restart_t *restart, uint32_t number)
{
	static smlm_ready_report_t report;
	static char result[SMLM_SLOT_ANSWER_LINE_BYTES];
	const smlm_zephyr_range_t slot = smlm_zephyr_slot();
	const smlm_zephyr_range_t arena = smlm_zephyr_arena();
	const char *opening = identity;
	smlm_engine_t *engine = NULL;
	smlm_err err = SMLM_OK;
	smlm_ready_start_t start;
	smlm_config_t config;
	uint64_t now, wake, later;

	if (number != SMLM_SLOT_NO_NUMBER) {
		if (!smlm_loader_result_line(identity, number, result))
			fail();
		opening = result;
	}
	smlm_request_reader_begin(&console.reader, restart, number);
	smlm_zephyr_usb_start();
	if (!smlm_ready_config(arena.bytes, smlm_kinds_table,
	    SMLM_KINDS_COUNT, &smlm_board, &config))
		fail();
	start = smlm_ready_start(slot.base, SMLM_SLOT_NRF52840_ERASE_BYTES,
	    slot.base + SMLM_SLOT_NRF52840_ERASE_BYTES,
	    SMLM_SLOT_NRF52840_CAPACITY);
	smlm_zephyr_watchdog_feed();
	if (start.image.bytes != NULL) {
		engine = engine_of(&arena, &config);
		err = smlm_ready_load(engine, &start.image);
	}
	smlm_ready_report_begin(&report, opening, &config,
	    smlm_zephyr_tick_hz / 2, &start, engine, err);
	smlm_ready_report_radio(&report, look_at_radio);
	if (err != SMLM_OK)
		engine = NULL;
	else
		smlm_bluetooth_start();
	for (;;) {
#ifdef SMLM_ZEPHYR_SEED_FAULT
		if (smlm_zephyr_now() > smlm_zephyr_tick_hz)
			fail();
#endif
		smlm_zephyr_watchdog_feed();
		smlm_zephyr_doorbell_clear();
		wake = engine == NULL ? SMLM_NEVER :
		    smlm_run(engine, GRANT, SMLM_NEVER).wake;
		now = smlm_zephyr_now();
		say(&report, now);
		later = smlm_ready_report_wake(&report, now);
		idle(later < wake ? later : wake);
	}
}

void
smlm_zephyr_main(void)
{
	const smlm_zephyr_start_t why = smlm_zephyr_board_start();
	const smlm_restart_t restart = { .mark = smlm_zephyr_mark(),
	    .reset = restart_board };
	const smlm_start_choice_t choice = smlm_restart_choose(&restart,
	    (smlm_reset_record_t){ .power = why.power, .pin = why.pin,
	    .watchdog = why.watchdog, .software = why.software,
	    .other = why.other });

	if (!smlm_zephyr_watchdog_start())
		fail();
	if (is_installed(&why))
		clear_after_installation();
	if (choice.mode == SMLM_SLOT_START_MODE_LOAD)
		load(&restart, choice);
	run(&restart, choice.number);
}

/* The console holds the firmware's lines alone, and the watchdog follows. */
void
smlm_zephyr_fault_record(const smlm_zephyr_fault_t *fault)
{
	(void)fault;
}
