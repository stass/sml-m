/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The two kinds of device that are Bluetooth's, over a characteristic's state
 * and the advertised data: what a board's table states of an entry of each kind,
 * the same on every board.  An entry's state is its first place's, a
 * smlm_characteristic_t or the smlm_advertisement_t, and its reset is that
 * state's own.
 */

#ifndef SMLM_BLUETOOTH_DEVICES_H
#define	SMLM_BLUETOOTH_DEVICES_H

#include "advertisement.h"
#include "characteristic.h"
#include "smlm_kind_Bluetooth_advertisement.h"
#include "smlm_kind_Bluetooth_characteristic.h"

/* All that a kind has of each of its parameters, and its one end policy. */
extern const smlm_range_t smlm_characteristic_admits[
    SMLM_KINDS_PARAMETERS_Bluetooth_characteristic];
extern const smlm_range_t smlm_advertisement_admits[
    SMLM_KINDS_PARAMETERS_Bluetooth_advertisement];
extern const uint8_t smlm_characteristic_ends[
    SMLM_KINDS_ENDS_Bluetooth_characteristic];
extern const uint8_t smlm_advertisement_ends[
    SMLM_KINDS_ENDS_Bluetooth_advertisement];

extern smlm_kinds_calls_Bluetooth_characteristic_t smlm_characteristic_calls;
extern smlm_kinds_scopes_Bluetooth_characteristic_t smlm_characteristic_scopes;
extern smlm_kinds_calls_Bluetooth_advertisement_t smlm_advertisement_calls;
extern smlm_kinds_scopes_Bluetooth_advertisement_t smlm_advertisement_scopes;

/*
 * Makes characteristic what a binding states, as the engine hands it to a
 * driver's configure, with its first value and nothing written yet; ready is the
 * flag of its place in the table.  Of the binding's strings it keeps the first
 * value alone: the identifiers, the description and the place among the lines of
 * a service are for whoever serves the characteristic to a phone.
 */
void	smlm_characteristic_configure(smlm_characteristic_t *characteristic,
	    smlm_ready_t *ready, const int64_t parameters[],
	    const uint8_t strings[]);

#endif /* !SMLM_BLUETOOTH_DEVICES_H */
