/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A board's file that lists a pad which sends among those that receive: the assertion
 * on the pad must refuse it.
 */

#include "board.h"

#define	READERS(ROW)	ROW(GP4, "GP4", 4)
enum { READERS(SMLM_RP2_SERIAL_NUMBER) };

extern const smlm_unit_t seed_units[];
const smlm_unit_t seed_units[] = { READERS(SMLM_RP2_READER_UNIT) };
