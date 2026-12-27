/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A seeded fault: a second statement of assembly in the loop's source. */

void	keep(const void *place);

void
keep(const void *place)
{
	__asm__ ("" : : "r"(place));
	__asm__ ("nop");
}
