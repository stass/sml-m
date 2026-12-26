/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a desk has in the place of a chip's parts: a fake for each device of its
 * table that is no pin.  A test gives one a script and a log before the engine
 * starts (smlm_fake.h); without a script a thermometer reads 0, no phone has
 * written, and what lends declines.
 */

#ifndef SMLM_DESK_H
#define	SMLM_DESK_H

#include "smlm_bluetooth.h"
#include "smlm_fake.h"

extern smlm_fake_t	smlm_desk_temperature;

/* One for each place, in the order in which an app's needs take them. */
extern smlm_fake_t
	smlm_desk_characteristics[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];
extern smlm_ready_t
	smlm_desk_written[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];

extern smlm_fake_t	smlm_desk_advertisement;

#endif /* !SMLM_DESK_H */
