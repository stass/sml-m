/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The one rule that places the parts: which part a device of a program gets, by its
 * kind, by what its project file states for it, and by the libraries that the file
 * names.  The tables are of spec/page.
 */

#ifndef SMLM_PAGE_PLACE_H
#define	SMLM_PAGE_PLACE_H

#include <stdint.h>

#include "smlm_page.h"

/* A device that a program holds. */
typedef struct smlm_page_held {
	smlm_page_kind_t	 kind;
	uint8_t			 address;	/* on its bus, or 0 */
	const char		*entry;		/* of the board's table, by its name */
} smlm_page_held_t;

/*
 * The part of the device, in a program that holds of_kind devices of its kind and
 * whose project file names libraries, each a bit at its code.  No part, where a
 * library would draw another part than the kind does and nothing says which device
 * it drives.
 */
[[nodiscard]] smlm_page_part_t	smlm_page_part_of(const smlm_page_held_t *held,
				    uint32_t of_kind, uint32_t libraries);

#endif /* !SMLM_PAGE_PLACE_H */
