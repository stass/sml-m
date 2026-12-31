/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A list of a HUB75 panel's planes (hub75_block.h) as the page's port has it: the words
 * of each transfer in their order, and the list that follows.  Bit i of a halfword is
 * the line on pad i of the drawn board's socket.
 */

#ifndef SMLM_HUB75_LIST_H
#define	SMLM_HUB75_LIST_H

#include <stdatomic.h>
#include <stdint.h>

#include "rp2350/panel_socket.h"

enum {
	SMLM_HUB75_LATCH = 1 << SMLM_PANEL_LATCH,
	SMLM_HUB75_DARK = 1 << SMLM_PANEL_DARK,
};
static_assert(SMLM_HUB75_RED == 1 << SMLM_PANEL_RED &&
    SMLM_HUB75_ADDRESS_SHIFT == SMLM_PANEL_ADDRESS, "bit i is the line on pad i");

typedef struct smlm_hub75_list {
	const uint16_t				*planes[SMLM_HUB75_TRANSFERS];
	_Atomic(const struct smlm_hub75_list *)	 next;
} smlm_hub75_list_t;

#endif /* !SMLM_HUB75_LIST_H */
