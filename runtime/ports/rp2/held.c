/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * For how long no handler ran (unit_turn.h).  A file of its own, so that a firmware has it
 * that holds the handlers off, or that has a driver which asks, and no other.
 */

#include "unit_turn.h"

uint64_t smlm_rp2_held_us;
