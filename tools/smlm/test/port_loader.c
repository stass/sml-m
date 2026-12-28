/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The loader of the boards on a port, over smlm's tables.  Those have the words of
 * every board and the watch's hold too, which makes the source the watch's loader.
 */

#include "smlm_slot.h"

#undef	SMLM_SLOT_HOLD_MS

#include "loader.c"
