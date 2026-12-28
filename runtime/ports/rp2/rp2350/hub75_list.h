/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's form of a list of a HUB75 panel's frame (hub75_block.h).  Two DMA channels
 * take it, with no work of the processor.  The sending channel sends one plane's
 * halfwords, to a state machine that puts one on the lines at each clock and makes the
 * clock itself.  The reading channel hands it the next transfer of the list.  A list ends
 * in its link, a transfer of one word: the list to send next, into the place that the
 * reading channel reads from.
 *
 * Bit i of a halfword is the line on pad i; the clock's bit is ignored.
 */

#ifndef SMLM_HUB75_LIST_H
#define	SMLM_HUB75_LIST_H

#include <stdatomic.h>
#include <stdint.h>

#include "dma_channels.h"

enum {
	SMLM_HUB75_LATCH = 1 << 12,
	SMLM_HUB75_DARK = 1 << 13,
};

/* The panel's clocks in a second, and the first of the two channels, for a test. */
#define	SMLM_HUB75_CLOCK_HZ	10000000u
enum { SMLM_HUB75_CHANNEL = SMLM_RP2_CHANNEL_PANEL_SENDS };

/* A transfer, in the order of the sending channel's registers. */
typedef struct smlm_hub75_transfer {
	const void	*from;
	volatile void	*to;
	uint32_t	 count;
	uint32_t	 control;
} smlm_hub75_transfer_t;

/* A list, whose link sends the word next. */
typedef struct smlm_hub75_list {
	smlm_hub75_transfer_t			planes[SMLM_HUB75_TRANSFERS];
	smlm_hub75_transfer_t			link;
	_Atomic(const smlm_hub75_transfer_t *)	next;
} smlm_hub75_list_t;

#endif /* !SMLM_HUB75_LIST_H */
