/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 */

/*
 * The qualification of the floating-point helpers that a build of the runtime
 * links: the walk over their vectors, which every build shares, and what it asks of
 * the firmware around it, one for each kind of QEMU machine.
 */

#ifndef SMLM_QUALIFY_FLOAT_HELPERS_H
#define	SMLM_QUALIFY_FLOAT_HELPERS_H

/* Applies every row, reports each helper, and says whether every row matched. */
bool	smlm_qualify_helpers(void);

/* The firmware's: writes a text that ends in a zero byte to the console. */
void	smlm_qualify_write(const char *text);

#endif /* !SMLM_QUALIFY_FLOAT_HELPERS_H */
