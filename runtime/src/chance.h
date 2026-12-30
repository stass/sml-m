/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The number that a process draws, as a function of what the host handed the
 * engine, the process's name and how many numbers it drew before.  It is not
 * for secrets: who has seen enough of a row can find the start.
 */

#ifndef SMLM_CHANCE_H
#define	SMLM_CHANCE_H

#include <stdint.h>

/*
 * The number that the process of app number app, in slot slot of it at
 * generation generation, draws behind count others in an engine that was
 * handed start.  Every argument may be any word, and each call does the same
 * work.
 */
uint32_t	smlm_chance_draw(uint32_t start, uint32_t app, uint32_t slot,
		    uint32_t generation, uint32_t count);

#endif /* !SMLM_CHANCE_H */
