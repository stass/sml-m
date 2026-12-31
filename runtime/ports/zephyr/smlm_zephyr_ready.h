/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the ready-made firmware needs of a board under Zephyr beside
 * smlm_zephyr.h: why the board started, a restart, the loader that installs the
 * firmware, the slot of a loaded program, a watchdog, and the console: a USB device
 * of the firmware's own, a serial line to a chip that is one, or a service over
 * Bluetooth.
 */

#ifndef SMLM_ZEPHYR_READY_H
#define	SMLM_ZEPHYR_READY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "smlm_zephyr.h"

/* ---- what the glue gives, on the engine thread ---- */

/*
 * Every reason that the chip recorded for its resets since the last call, which
 * clears them.  watchdog is a failure of this firmware's: that, or a core that locked
 * up, and not one that another firmware left in a record that adds up; installed says
 * that a loader of the board's has just put the firmware there and started it.
 */
typedef struct smlm_zephyr_start {
	bool	power;
	bool	pin;
	bool	watchdog;
	bool	software;
	bool	other;
	bool	installed;
} smlm_zephyr_start_t;

smlm_zephyr_start_t	smlm_zephyr_board_start(void);

/* Resets the board by software: the one function that does, from any context. */
[[noreturn]] void	smlm_zephyr_restart(void);

/*
 * Has the board start the loader that installs its firmware.  From a thread of the
 * kernel's, whatever the engine does.  It returns where the reset takes a moment.
 * Only a console over USB asks for it, and a board with another has none.
 */
void	smlm_zephyr_open_loader(void);

/* The speed of the console's port that asks for that loader, as on Arduino's boards. */
#define	SMLM_ZEPHYR_LOADER_SPEED	1200

/* Bytes that such a reset keeps and that nothing but the caller writes. */
#define	SMLM_ZEPHYR_MARK_BYTES	16
uint8_t	*smlm_zephyr_mark(void);

/*
 * The slot, at base: the header's unit, and capacity bytes for the image behind it.
 * erase erases the unit at offset, a multiple of its size, which a memory with
 * erase_first needs before it is written; write writes count bytes, whole blocks, at a
 * block's offset.  Each returns once it has taken hold, or false when it failed.
 *
 * With SMLM_ZEPHYR_SLOT_IN_RAM the slot and the mark are RAM that the kernel's start
 * leaves as it finds it, and whose content after a reset nobody vouches for: the slot is
 * read in the start behind a load alone, and app_image.h gives the program of every
 * other.
 */
typedef struct smlm_zephyr_slot {
	const uint8_t	*base;
	uint32_t	 unit_bytes;
	uint32_t	 block_bytes;
	uint32_t	 capacity;
	bool		 erase_first;
} smlm_zephyr_slot_t;

smlm_zephyr_slot_t	smlm_zephyr_slot(void);

#ifdef SMLM_ZEPHYR_ROM_LOADER
/*
 * A chip whose loader in ROM writes the slot: there is no restart, no mark, no
 * board_start, and no erase or write.  In their place: the number that the chip has for the
 * reason of its last reset, and the identity of the board's flash part.
 */
uint32_t	smlm_zephyr_reset_reason(void);
uint32_t	smlm_zephyr_flash_identity(void);

/*
 * The board's own start, once, before there is an engine: when it returns, what is wired
 * to the chip has its supply and the pads that are the firmware's have their levels.
 */
void		smlm_zephyr_start_parts(void);
#endif

bool	smlm_zephyr_slot_erase(uint32_t offset);
bool	smlm_zephyr_slot_write(uint32_t offset, const uint8_t *bytes,
	    size_t count);

/*
 * The watchdog, which resets the board SMLM_ZEPHYR_WATCHDOG_MS after its last
 * feed, whatever runs or waits.  False when it cannot be started.  A board whose
 * watchdog runs before the firmware does says that one's period in its build, and its
 * feed may decline.
 */
#ifndef SMLM_ZEPHYR_WATCHDOG_MS
#define	SMLM_ZEPHYR_WATCHDOG_MS	8000
#endif
bool	smlm_zephyr_watchdog_start(void);
void	smlm_zephyr_watchdog_feed(void);

#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
/*
 * The hand on the board's button.  feed_released is the feed, and answers whether it
 * fed: the button is then released, and held otherwise.  motor has it run or stand
 * still.  draw gives a number drawn at random, any one.
 */
bool		smlm_zephyr_feed_released(void);
void		smlm_zephyr_motor(bool runs);
uint32_t	smlm_zephyr_draw(void);
#endif

/*
 * The console, whatever carries it to the computer.  start has it brought up, whose
 * failure is the firmware's.  opening counts how often a program on the computer opened
 * it, and is 0 while none has it open.  Each change rings the doorbell.  A serial line
 * does not see an opening and counts one, at the start; there repeat_ms is the time from
 * the end of a report to the next without a cause, and 0 elsewhere.  offer
 * takes up to count bytes for the opening that the caller goes by and gives how many:
 * none for one that is over.  The doorbell rings when there is room again.  A computer
 * that sets a console over USB to 1200 baud has the board open its loader.
 */
extern const uint32_t	smlm_zephyr_usb_repeat_ms;
void		smlm_zephyr_usb_start(void);
uint32_t	smlm_zephyr_usb_opening(void);
size_t		smlm_zephyr_usb_offer(uint32_t opening, const uint8_t *bytes,
		    size_t count);

/* ---- what the glue calls ---- */

/*
 * The console's next bytes, in a thread of the kernel's above the engine's or in a
 * handler.
 */
void	smlm_zephyr_usb_received(const uint8_t *bytes, size_t count);

#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
/*
 * Where the console has links that end: the bytes received so far came over links that
 * are over, and the next ones come over another.
 */
void	smlm_ready_link_ended(void);

/*
 * The watchdog's period by which the firmware feeds, SMLM_ZEPHYR_WATCHDOG_MS as it was
 * compiled.  No firmware for a slot in flash has it, so that one does not link with the
 * glue of a board whose slot is RAM.
 */
extern const uint32_t	smlm_ready_watchdog_ms;
#endif

#endif /* !SMLM_ZEPHYR_READY_H */
