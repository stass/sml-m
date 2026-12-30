/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A source of chance that a test on a host plays: the functions of a chip's
 * chance_block.h, in whose place it stands.
 */

#ifndef SMLM_RP2_CHANCE_BLOCK_H
#define	SMLM_RP2_CHANCE_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

enum { CHANCE_BLOCK_READS = 256, CHANCE_BLOCK_APART_US = 10 };

void		chance_block_begin(void);
bool		chance_block_ready(void);
uint32_t	chance_block_read(uint32_t number);
void		chance_block_end(void);

#endif /* !SMLM_RP2_CHANCE_BLOCK_H */
