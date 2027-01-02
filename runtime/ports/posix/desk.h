/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a desk has in the place of a chip's parts, for each device of its table
 * that is no pin, and runs without a test's doing anything: a program that is
 * tried there finds what it would find on a board that nobody has touched.
 *
 * The thermometer is a fake, to which a test gives a script and a log before the
 * engine starts (smlm_fake.h); without a script it reads 0.  So is the strip of
 * color LEDs, which an engine plays in the storage of its place, a fake and four
 * bytes for each pixel: without a script it takes every color and every frame, and
 * its length is 0.
 *
 * A characteristic and the advertised data are kept by the code that keeps them on
 * a board, and there is no phone and no radio.  A test plays both, on the engine's
 * thread between two runs: it writes and reads through the phone's side of
 * characteristic.h, and finds what the program advertises in the advertisement's
 * wanted data.  The desk knows nothing else of what a board would advertise, so no
 * packet is made of it.
 *
 * A kept value has its first value in every run of the desk, and what the program sets
 * lasts until the run ends: nothing is kept on the computer.  Whoever starts a second
 * engine in one process opens smlm_desk_store before it, and a test that plays the memory
 * carries its operations out too, as a port does (store_devices.h).
 */

#ifndef SMLM_DESK_H
#define	SMLM_DESK_H

#include "advertisement.h"
#include "characteristic.h"
#include "smlm_bluetooth.h"
#include "smlm_fake.h"
#include "store_devices.h"

extern smlm_fake_t	smlm_desk_temperature;
extern smlm_fake_t	smlm_desk_strip;

/*
 * What each place has in its storage, in the order in which an app's needs take
 * them: null until an engine configures the place, and no more to be followed once
 * that engine has ended.
 */
extern smlm_characteristic_t
	*smlm_desk_characteristics[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];
extern smlm_ready_t
	smlm_desk_written[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];

extern smlm_advertisement_t	smlm_desk_advertisement;
extern smlm_store_devices_t	smlm_desk_store;

#endif /* !SMLM_DESK_H */
