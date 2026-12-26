/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the runner that counts prints behind a run (counted_interp.c). */

#ifndef SMLM_COUNTED_INTERP_H
#define SMLM_COUNTED_INTERP_H

/*
 * Prints for each instruction that a process has started the line "started", its
 * place in the image's code and how often, and starts anew.
 */
void	print_starts(void);

#endif /* !SMLM_COUNTED_INTERP_H */
