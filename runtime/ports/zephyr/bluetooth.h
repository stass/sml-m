/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio driver of the Zephyr port: what the engine's thread has of it.  The
 * devices of a board's radio are configured with all others; then
 * smlm_bluetooth_start has the driver's thread register the table that the
 * characteristics make, start Zephyr's Bluetooth host and advertise.  From then on
 * Zephyr serves a phone from the characteristics in its own threads, and the
 * driver's hands it whatever the program advertises and owes the phone.
 */

#ifndef SMLM_ZEPHYR_BLUETOOTH_H
#define	SMLM_ZEPHYR_BLUETOOTH_H

#include <stdbool.h>
#include <stdint.h>

#include "advertisement.h"
#include "characteristic.h"
#include "smlm_kind_Bluetooth_advertisement.h"
#include "smlm_kind_Bluetooth_characteristic.h"
#include "smlm_kinds.h"
#include "smlmicro.h"

/*
 * The entries of the two kinds in a board's table, for the radio's unit there.  The
 * driver relies on that unit's check: what it is configured with fits both packets,
 * its text is text, and an identifier is one that its place may have.
 */
#define	SMLM_BLUETOOTH_CHARACTERISTIC_ENTRY(radio)			\
	{								\
		.kind = &smlm_kinds_table[				\
		    SMLM_KINDS_KIND_Bluetooth_characteristic],		\
		.calls = smlm_bluetooth_characteristic_calls,		\
		.scopes = smlm_bluetooth_characteristic_scopes,		\
		.reset = smlm_characteristic_reset,			\
		.configure = smlm_bluetooth_characteristic_configure,	\
		.state = smlm_bluetooth_characteristics,		\
		.ready = smlm_bluetooth_written,			\
		.name = "BLUETOOTH",					\
		.admits = smlm_bluetooth_characteristic_admits,		\
		.ends = smlm_bluetooth_characteristic_ends,		\
		.end_count = SMLM_KINDS_ENDS_Bluetooth_characteristic,	\
		.unit = (radio),					\
		.places = SMLM_BLUETOOTH_CHARACTERISTIC_PLACES,		\
		.place_bytes = sizeof(smlm_bluetooth_characteristic_t),	\
	}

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

/*
 * A place of a characteristic: what programs and phones do with it, first, so that
 * the device's state is that too; and its rows of the table as the binding has them.
 */
typedef struct smlm_bluetooth_characteristic {
	smlm_characteristic_t	store;
	uint8_t			service[SMLM_BLUETOOTH_IDENTIFIER_BYTES];
	uint8_t			identifier[SMLM_BLUETOOTH_IDENTIFIER_BYTES];
	uint8_t			description[SMLM_BLUETOOTH_DESCRIPTION_BYTES];
	uint32_t		description_bytes;
	uint32_t		place;		/* among those of its service */
} smlm_bluetooth_characteristic_t;

extern smlm_bluetooth_characteristic_t	smlm_bluetooth_characteristics[];
extern smlm_ready_t		smlm_bluetooth_written[];
extern const smlm_range_t	smlm_bluetooth_characteristic_admits[];
extern const uint8_t		smlm_bluetooth_characteristic_ends[];
extern smlm_kinds_calls_Bluetooth_characteristic_t
				smlm_bluetooth_characteristic_calls;
extern smlm_kinds_scopes_Bluetooth_characteristic_t
				smlm_bluetooth_characteristic_scopes;
smlm_device_configure_t		smlm_bluetooth_characteristic_configure;

extern smlm_advertisement_t	smlm_bluetooth_advertisement;
extern const smlm_range_t	smlm_bluetooth_advertisement_admits[];
extern const uint8_t		smlm_bluetooth_advertisement_ends[];
extern smlm_kinds_calls_Bluetooth_advertisement_t
				smlm_bluetooth_advertisement_calls;
extern smlm_kinds_scopes_Bluetooth_advertisement_t
				smlm_bluetooth_advertisement_scopes;
smlm_device_configure_t		smlm_bluetooth_advertisement_configure;

/*
 * Starts the radio, or nothing on a board none of whose devices was configured.  To
 * be called once for each engine, behind its start and before its first run, and never
 * waits.  A radio that does not start, as where Zephyr refuses a part of the
 * table, changes nothing for a program.
 */
void	smlm_bluetooth_start(void);

/*
 * The radio's share of making the port quiet, for an engine that is run no more,
 * whether or not the radio was started for it.  The driver's thread ends what it
 * sends, stops the advertising, drops a phone's link, takes the table back and
 * forgets the devices, then rings the engine's doorbell and ends.  quiet tells whether
 * it has: from then on nothing of the radio's reaches what the devices were bound to,
 * and they can be configured and the radio started again.
 */
void	smlm_bluetooth_quiesce(void);
bool	smlm_bluetooth_quiet(void);

/*
 * For a report:
 * - whether the radio has started, with Zephyr's host and the board's name;
 * - whether the board advertises;
 * - whether a phone has the one connection, which it has until Zephyr has the
 *   connection's storage back, and for that moment also where the connection failed;
 *   in the moments between a connection and the advertising neither holds;
 * - whether an update of the advertising is outstanding, as from the start of the radio
 *   until Zephyr has taken the first, and never on a board none of whose devices was
 *   configured;
 * - how many attempts to tell a phone Zephyr has refused, each of which was dropped;
 * - the last two bytes of a started radio's address, which a default name shows, as a
 *   number.
 */
bool		smlm_bluetooth_started(void);
bool		smlm_bluetooth_advertises(void);
bool		smlm_bluetooth_connected(void);
bool		smlm_bluetooth_outstanding(void);
uint32_t	smlm_bluetooth_refused(void);
uint32_t	smlm_bluetooth_address_number(void);

#endif /* !SMLM_ZEPHYR_BLUETOOTH_H */
