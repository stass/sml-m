/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the ready-made firmware needs of a board under Zephyr beside
 * smlm_zephyr.h: why the board started, a restart, the loader that installs the
 * firmware, the slot of a loaded program, a watchdog, and a console that is a USB
 * device of the firmware's own.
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
 * clears them.  watchdog is that, or a core that locked up; ours says that
 * smlm_zephyr_restart made the last one.
 */
typedef struct smlm_zephyr_start {
	bool	power;
	bool	pin;
	bool	watchdog;
	bool	software;
	bool	other;
	bool	ours;
} smlm_zephyr_start_t;

smlm_zephyr_start_t	smlm_zephyr_board_start(void);

/* Resets the board by software: the one function that does, from any context. */
[[noreturn]] void	smlm_zephyr_restart(void);

/*
 * Has the board start the loader that installs its firmware.  From a thread of the
 * kernel's, whatever the engine does.  It returns where the reset takes a moment.
 */
void	smlm_zephyr_open_loader(void);

/* Bytes that such a reset keeps and that nothing but the caller writes. */
#define	SMLM_ZEPHYR_MARK_BYTES	16
uint8_t	*smlm_zephyr_mark(void);

/*
 * The slot's range, its header's unit first.  erase erases the unit at offset, a
 * multiple of its size; write writes count bytes, whole blocks, at a block's
 * offset.  Each returns once it has taken hold, or false when it failed.
 */
smlm_zephyr_range_t	smlm_zephyr_slot(void);
bool	smlm_zephyr_slot_erase(uint32_t offset);
bool	smlm_zephyr_slot_write(uint32_t offset, const uint8_t *bytes,
	    size_t count);

/*
 * The watchdog, which resets the board SMLM_ZEPHYR_WATCHDOG_MS after its last
 * feed, whatever runs or waits.  False when it cannot be started.
 */
#define	SMLM_ZEPHYR_WATCHDOG_MS	8000
bool	smlm_zephyr_watchdog_start(void);
void	smlm_zephyr_watchdog_feed(void);

/*
 * The USB console.  start has the device brought up, in a thread of the
 * kernel's, whose failure is the firmware's.  opening counts how often a program
 * on the computer opened it, and is 0 while none has it open; each change rings
 * the doorbell.  offer takes up to count bytes for the opening that the caller
 * goes by and gives how many: none for one that is over.  The doorbell rings when
 * there is room again.  A computer that sets the console to 1200 baud has the board
 * open its loader.
 */
void		smlm_zephyr_usb_start(void);
uint32_t	smlm_zephyr_usb_opening(void);
size_t		smlm_zephyr_usb_offer(uint32_t opening, const uint8_t *bytes,
		    size_t count);

/* ---- what the glue calls ---- */

/* The console's next bytes, in a thread of the kernel's above the engine's. */
void	smlm_zephyr_usb_received(const uint8_t *bytes, size_t count);

#endif /* !SMLM_ZEPHYR_READY_H */
