/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a test has the port hear of an SPI bus (no_spi.c) and of a recorder (no_pulses.c)
 * on which nothing is ever asked: that a turn is under way there.
 */

#ifndef SMLM_NO_BUSES_H
#define	SMLM_NO_BUSES_H

#include <stdbool.h>

extern bool	no_spi_at_work;
extern bool	no_pulses_at_work;

#endif /* !SMLM_NO_BUSES_H */
