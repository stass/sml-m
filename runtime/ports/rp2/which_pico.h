/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The Raspberry Pi Pico and the Pico W, which one firmware serves: the pinout is
 * the same, and what differs is seen at the start (which_pico.c).
 */

#ifndef SMLM_RP2040_WHICH_PICO_H
#define	SMLM_RP2040_WHICH_PICO_H

#include <stdbool.h>
#include <stdint.h>

#include "smlmicro.h"

/* The Pico W's table; smlm_board is the Pico's. */
extern const smlm_board_t	smlm_board_pico_w;

/*
 * Whether the board is a Pico W, whose wireless chip is held without power from
 * then on.  Called once, before an engine starts, for a millisecond: it takes GPIO
 * 25 and 29 and the converter, and leaves them as a reset does.
 */
bool		smlm_rp2040_is_pico_w(void);

#endif /* !SMLM_RP2040_WHICH_PICO_H */
