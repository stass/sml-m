/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The console of the board that has no cable: a Bluetooth service of the firmware's,
 * whose lines go as streams.  Its characteristics stand ahead of the program's in the
 * table, first the one that tells what the board says to whoever subscribed, which is
 * the console's opening.  The other one takes bytes, and only a load start has it.
 *
 * The radio driver (bluetooth.c) has the service among its own; the console's functions
 * of smlm_zephyr_ready.h but the start are here.
 */

#ifndef SMLM_ZEPHYR_RADIO_CONSOLE_H
#define	SMLM_ZEPHYR_RADIO_CONSOLE_H

#include <stdbool.h>
#include <stdint.h>

#include "bluetooth.h"

/*
 * Has this start serve the console, before the radio starts, on the engine thread;
 * takes says that it is a load start.  A start that serves none has no row of it.
 */
void	smlm_radio_console_serve(bool takes);

bool	smlm_radio_console_serves(void);
bool	smlm_radio_console_takes(void);

/* Whether a characteristic of the table is one of the console's. */
bool	smlm_radio_console_has(const void *characteristic);

/* Its service, of SMLM_BLUETOOTH_IDENTIFIER_BYTES. */
const uint8_t	*smlm_radio_console_service(void);

/*
 * The driver's thread: hands Zephyr the rows, of which it can refuse one, and tells what
 * the board has said.
 */
bool	smlm_radio_console_add(void);
void	smlm_radio_console_tell(void);

/*
 * Zephyr's threads.  listens: the link that listens from now on, or 0 for none.  write:
 * what a computer wrote to one of these, answered by how Bluetooth calls it.
 * link_ended: nothing of the link comes any more, and no other one has begun.
 */
void	smlm_radio_console_listens(uint32_t link);
smlm_bluetooth_answer_t	smlm_radio_console_write(const void *characteristic,
			    uint32_t offset, const uint8_t *bytes,
			    uint32_t count, bool part);
void	smlm_radio_console_link_ended(void);

#endif /* !SMLM_ZEPHYR_RADIO_CONSOLE_H */
