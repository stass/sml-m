/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A list of a HUB75 panel's frame for a DMA that follows links: a transfer has its
 * bytes, its words and the transfer after it.
 */

#ifndef SMLM_HUB75_LIST_H
#define	SMLM_HUB75_LIST_H

#include <stdatomic.h>

enum {
	SMLM_HUB75_LATCH = 1 << 10,
	SMLM_HUB75_DARK = 1 << 11,
};

typedef struct smlm_hub75_transfer {
	uint32_t				 control;
	const uint16_t				*words;
	_Atomic(const struct smlm_hub75_transfer *) next;
} smlm_hub75_transfer_t;

typedef struct smlm_hub75_list {
	smlm_hub75_transfer_t	transfers[SMLM_HUB75_TRANSFERS];
} smlm_hub75_list_t;

#endif /* !SMLM_HUB75_LIST_H */
