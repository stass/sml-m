/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio driver of the Zephyr port: what the engine's thread has of it.  The
 * devices of a board's radio are configured with all others; then
 * smlm_bluetooth_start has the driver's thread start Zephyr's Bluetooth host and
 * advertise, and hand Zephyr from then on whatever the program advertises.
 */

#ifndef SMLM_ZEPHYR_BLUETOOTH_H
#define	SMLM_ZEPHYR_BLUETOOTH_H

#include <stdbool.h>
#include <stdint.h>

#include "advertisement.h"
#include "smlm_kind_Bluetooth_advertisement.h"
#include "smlm_kinds.h"
#include "smlmicro.h"

/*
 * The entry of the advertisement in a board's table, for the radio's unit there.
 * The driver relies on that unit's check: what it is configured with fits both
 * packets, its text is text and its identifiers are whole.
 */
#define	SMLM_BLUETOOTH_ADVERTISEMENT_ENTRY(radio)			\
	{								\
		.kind = &smlm_kinds_table[				\
		    SMLM_KINDS_KIND_Bluetooth_advertisement],		\
		.calls = smlm_bluetooth_advertisement_calls,		\
		.scopes = smlm_bluetooth_advertisement_scopes,		\
		.reset = smlm_advertisement_reset,			\
		.configure = smlm_bluetooth_advertisement_configure,	\
		.state = &smlm_bluetooth_advertisement,			\
		.name = "BLUETOOTH",					\
		.admits = smlm_bluetooth_advertisement_admits,		\
		.ends = smlm_bluetooth_advertisement_ends,		\
		.end_count = SMLM_KINDS_ENDS_Bluetooth_advertisement,	\
		.unit = (radio),					\
		.places = SMLM_BLUETOOTH_ADVERTISEMENT_PLACES,		\
	}

extern smlm_advertisement_t	smlm_bluetooth_advertisement;
extern const smlm_range_t	smlm_bluetooth_advertisement_admits[];
extern const uint8_t		smlm_bluetooth_advertisement_ends[];
extern smlm_kinds_calls_Bluetooth_advertisement_t
				smlm_bluetooth_advertisement_calls;
extern smlm_kinds_scopes_Bluetooth_advertisement_t
				smlm_bluetooth_advertisement_scopes;
smlm_device_configure_t		smlm_bluetooth_advertisement_configure;

/*
 * Says, at the configuration of a characteristic, which service it is of: the 16
 * bytes stay as they are from then on.  A board that serves one can be connected to.
 * It is called once for each, and a board's table has at most
 * SMLM_BLUETOOTH_CHARACTERISTIC_PLACES of them.
 */
void	smlm_bluetooth_serves(const uint8_t *service);

/*
 * Starts the radio, or nothing on a board none of whose devices was configured.  To
 * be called once, behind the engine's start and before its first run, and never
 * waits.  A radio that does not start changes nothing for a program.
 */
void	smlm_bluetooth_start(void);

/*
 * For a report: whether Zephyr's host has started, and whether an update of the
 * advertising is outstanding, as from the start of the radio until Zephyr has taken
 * the first; never on a board none of whose devices was configured.
 */
bool	smlm_bluetooth_started(void);
bool	smlm_bluetooth_outstanding(void);

#endif /* !SMLM_ZEPHYR_BLUETOOTH_H */
