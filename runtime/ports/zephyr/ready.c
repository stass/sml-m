/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The start of the ready-made firmware of a board, and its load mode.  Each start
 * takes one of two ways, decided before anything that can fail: the normal one
 * (serve.c) runs the program in the slot and says on the console how it fares; the
 * load mode has no engine and writes the slot with what the console brings.  Only this
 * source reaches the slot's writer, and nothing in it starts the radio, beside which
 * flash is not written.
 *
 * Where the board has a loader of its own, that starts a newly installed firmware by
 * a reset by software, and every reset of this firmware's own leaves a word that such
 * a start lacks.  A start that the loader brought so clears the slot and restarts.
 *
 * Whatever hangs or halts, the watchdog's reset leads to the load mode, but where the
 * slot is RAM: the board then counts every start as one by software, so that the mark
 * alone says which way it takes.  There a hand on the button opens the load mode, the
 * console is the radio's, and flash is written by nothing.
 *
 * SMLM_READY_BOARD is the board's name, and SMLM_READY_RELEASE the version.
 * Seeds: SMLM_ZEPHYR_SEED_NOT_INSTALLED takes no start for an installation's, and
 * SMLM_ZEPHYR_SEED_LINK_KEEPS_TRANSFER leaves the loader untold of a link's end.
 */

#include <stdatomic.h>

#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
#include "bluetooth.h"
#include "hand.h"
#endif
#include "loader.h"
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
#include "radio_console.h"
#endif
#include "restart.h"
#include "serve.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_ready.h"
#include "smlmicro.h"

static_assert(SMLM_ZEPHYR_MARK_BYTES >= SMLM_SLOT_MARK_SIZE);

enum {
	/* The longest wait, after which the watchdog is fed again. */
	FEED_MS = SMLM_ZEPHYR_WATCHDOG_MS / 4,
	/* Room for the one frame that a computer sends before it waits. */
	RECEIVED_BYTES = 1024,
};

static_assert(RECEIVED_BYTES > SMLM_SLOT_FRAME_LINE_BYTES +
    SMLM_SLOT_REQUEST_LINE_BYTES);

const char smlm_ready_identity[] = SMLM_SLOT_IDENTITY_START " " SMLM_READY_RELEASE
    " " SMLM_READY_BOARD "\n";

/* ---- time --------------------------------------------------------------- */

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

/* ---- the console's bytes ------------------------------------------------ */

/*
 * Who reads them is settled before the console starts.  The load mode's loop
 * takes them from received, whose writer is the handler alone and which drops
 * what finds no room: the line is then damaged, and its check says so.
 */
static struct {
	bool			load;
	uint8_t			received[RECEIVED_BYTES];
	_Atomic uint32_t	put;
	_Atomic uint32_t	got;
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	/* The links that have ended, and what was put before the last end. */
	_Atomic uint32_t	ends;
	_Atomic uint32_t	cut;
	uint32_t		ends_seen;	/* by the load mode's loop */
#endif
} console;

void
smlm_zephyr_usb_received(const uint8_t *bytes, size_t count)
{
	uint32_t put;

	if (!console.load) {
#ifndef SMLM_ZEPHYR_SLOT_IN_RAM
		smlm_ready_serve_received(bytes, count);
#endif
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

#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
/*
 * Called when the last write of the old link is done and before there can be a new one,
 * so that the cut is behind all of the one and ahead of all of the other.
 */
void
smlm_ready_link_ended(void)
{
	atomic_store_explicit(&console.cut, atomic_load_explicit(&console.put,
	    memory_order_relaxed), memory_order_relaxed);
	atomic_fetch_add_explicit(&console.ends, 1, memory_order_release);
	smlm_zephyr_doorbell_ring();
}

static bool
has_unseen_end(void)
{
	return (atomic_load_explicit(&console.ends, memory_order_acquire) !=
	    console.ends_seen);
}

/*
 * Drops what came over links that have ended, and has the loader do the same.  Nothing
 * is taken past an end that this has not seen, so the cut is never behind.  An end that
 * comes in between is seen again.
 */
static void
look_for_end(smlm_loader_t *loader)
{
	const uint32_t ends = atomic_load_explicit(&console.ends,
	    memory_order_acquire);

	if (ends == console.ends_seen)
		return;
	console.ends_seen = ends;
	atomic_store_explicit(&console.got, atomic_load_explicit(&console.cut,
	    memory_order_relaxed), memory_order_release);
#ifndef SMLM_ZEPHYR_SEED_LINK_KEEPS_TRANSFER
	smlm_loader_link_ended(loader);
#else
	(void)loader;
#endif
}
#endif

static bool
receive(void *context, uint8_t *byte)
{
	const uint32_t got = atomic_load_explicit(&console.got,
	    memory_order_relaxed);

	(void)context;
	if (got == atomic_load_explicit(&console.put, memory_order_acquire))
		return (false);
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	/* Looked at behind the bytes: with no end since, they are of one link. */
	if (has_unseen_end())
		return (false);
#endif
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
	return (smlm_zephyr_now() * SMLM_READY_MS_PER_S / smlm_zephyr_tick_hz);
}

/* The slot may hold a program of an earlier firmware's, which nobody asked for. */
static void
clear_after_installation(void)
{
	const smlm_zephyr_slot_t slot = smlm_zephyr_slot();
	uint32_t erased = 0;

	while (erased < slot.unit_bytes &&
	    slot.base[erased] == SMLM_SLOT_ERASED_BYTE)
		erased++;
	if (erased == slot.unit_bytes)
		return;
	if (!smlm_zephyr_slot_erase(0))
		smlm_ready_fail();
	smlm_zephyr_restart();
}

/* ---- the load mode, and the start --------------------------------------- */

[[noreturn]] static void
load(const smlm_restart_t *restart, smlm_start_choice_t choice)
{
	static smlm_loader_port_t port;
	static smlm_loader_t loader;
	const smlm_zephyr_slot_t slot = smlm_zephyr_slot();
	uint64_t due;

	port = (smlm_loader_port_t){ .restart = *restart,
	    .identity = smlm_ready_identity, .unit_bytes = slot.unit_bytes,
	    .block_bytes = slot.block_bytes, .capacity = slot.capacity,
	    .erase_first = slot.erase_first,
	    .erase = erase_unit, .write = write_blocks, .read = read_bytes,
	    .receive = receive, .send = send, .now = now_ms };
	console.load = true;
	if (!smlm_loader_begin(&loader, &port, choice))
		smlm_ready_fail();
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	smlm_radio_console_serve(true);
	smlm_bluetooth_start();
#else
	smlm_zephyr_usb_start();
#endif
	for (;;) {
		smlm_zephyr_watchdog_feed();
		smlm_zephyr_doorbell_clear();
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
		look_for_end(&loader);
#endif
		due = smlm_loader_pass(&loader);
		due = due == SMLM_NEVER ? due : smlm_ready_ticks(due);
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
		due = smlm_ready_earlier(due,
		    smlm_ready_listening_pass(smlm_bluetooth_started()));
#endif
		smlm_ready_idle(due);
	}
}

void
smlm_zephyr_main(void)
{
	const smlm_zephyr_start_t why = smlm_zephyr_board_start();
#ifdef SMLM_ZEPHYR_SEED_NOT_INSTALLED
	const bool installed = false;
#else
	const bool installed = why.installed;
#endif
	const smlm_restart_t restart = { .mark = smlm_zephyr_mark(),
	    .reset = restart_board };
	const smlm_start_choice_t choice = smlm_restart_choose(&restart,
	    (smlm_reset_record_t){ .power = why.power, .pin = why.pin,
	    .watchdog = why.watchdog, .software = why.software,
	    .other = why.other });

	if (!smlm_zephyr_watchdog_start())
		smlm_ready_fail();
	if (installed)
		clear_after_installation();
	if (choice.mode == SMLM_SLOT_START_MODE_LOAD)
		load(&restart, choice);
	smlm_ready_serve(&restart, choice.number);
}

/* The console holds the firmware's lines alone, and the watchdog follows. */
void
smlm_zephyr_fault_record(const smlm_zephyr_fault_t *fault)
{
	(void)fault;
}
