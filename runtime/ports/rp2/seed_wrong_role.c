/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A board's file whose SPI bus takes its bytes in by a pad that sends them: the
 * assertion on the pads must refuse it.
 */

#include "board.h"

SMLM_RP2_SPI_PADS(18, 19, 19);
