/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The pair of contacts that is the program's I2C bus, with the parts that a page has a
 * model of: a screen at each of its two addresses (ssd1306.h).  At any other address
 * nobody answers.  A board has one bus, on whichever pair the program names.
 */

#ifndef SMLM_PAGE_I2C_PAIR_H
#define	SMLM_PAGE_I2C_PAIR_H

#include <stdint.h>

/* No program is on the bus, and each part on it gets its power anew. */
void	smlm_page_i2c_clear(void);

/*
 * The dots of the screen at the address, as page.h tells of them, until the next call;
 * null where there is none.
 */
const uint8_t	*smlm_page_i2c_dots(uint32_t address);

#endif /* !SMLM_PAGE_I2C_PAIR_H */
