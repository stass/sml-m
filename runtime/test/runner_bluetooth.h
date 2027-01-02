/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The runners' Bluetooth: what a board's radio keeps, and a phone in the place of
 * the radio.  The characteristics and the advertised data are kept by the code that
 * keeps them on a board, with what the image's requests state of them.
 *
 * The phone has no clock.  It has a list of writes, and does the next step of it
 * behind each answer that the program gets to a read or a count of a characteristic
 * that it may write: a value as long as the line lets it be; one of no bytes; one of
 * one byte; and at last two of the greatest length behind one answer, no two of the
 * same bytes.  So a program that waits for a phone's write gets each in turn, the
 * last two under one message, and what it reads begins with the first value.  A phone
 * that is told what to write (runner_phone()) writes that and nothing else.
 *
 * Openings and closes are printed as those of runner_streams.h are, and a count as a
 * call.
 */

#ifndef SMLM_RUNNER_BLUETOOTH_H
#define SMLM_RUNNER_BLUETOOTH_H

#include <stdbool.h>
#include <stdint.h>

#include "bluetooth_devices.h"
#include "runner_streams.h"
#include "smlmicro.h"

typedef struct {
	smlm_advertisement_t	kept;
	runner_device_state_t	device;
} runner_advertisement_t;

/*
 * Which device each place is, and the advertised data's, which
 * runner_devices_of() sets before the load.  One engine runs at a time, and they
 * outlive it.
 */
extern runner_device_state_t
	runner_characteristics[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];
extern runner_advertisement_t	runner_advertisement;

/* The two entries that a board has under the name BLUETOOTH. */
extern const smlm_device_t	runner_bluetooth[RUNNER_BLUETOOTH_ENTRIES];

/*
 * Tells the phone its writes, all to the image's first characteristic: bytes in lower
 * hexadecimal digits, and a comma between two, where nothing stands for no bytes; or a
 * hyphen for no write.  False for another text.
 */
bool	runner_phone(const char *writes);

/* The next of those, for a program that waits for nothing else; false once none is left. */
bool	runner_phone_writes(void);

/* A board's check of its radio, for the unit of both. */
smlm_unit_check_t		runner_bluetooth_check;

#endif /* !SMLM_RUNNER_BLUETOOTH_H */
