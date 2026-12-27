/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a test firmware of the chip says of the chip: a line of a name and a number,
 * and whether that is what it must be.  For the one source file of a firmware.
 */

#ifndef SMLM_FACTS_H
#define	SMLM_FACTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rp2040.h"

static bool every_fact_holds = true;

/* Writes a line of a name and a number, in hexadecimal and in decimal. */
static void
say(const char *name, uint32_t value)
{
	char text[64];
	size_t at = 0;
	uint32_t place = 1000000000;

	while (*name != '\0' && at < 40)
		text[at++] = *name++;
	text[at++] = ' ';
	text[at++] = '0';
	text[at++] = 'x';
	for (uint32_t i = 0; i < 8; i++)
		text[at++] = "0123456789abcdef"[value >> (28 - 4 * i) & 15];
	text[at++] = ' ';
	while (place > 1 && value / place == 0)
		place /= 10;
	for (; place > 0; place /= 10)
		text[at++] = (char)('0' + value / place % 10);
	text[at] = '\0';
	smlm_rp2040_run_out(text);
}

/* Says a fact, and whether it is what it must be. */
static void
hold(const char *name, uint32_t value, bool holds)
{
	say(name, value);
	if (!holds) {
		every_fact_holds = false;
		smlm_rp2040_run_out("  is not what it must be");
	}
}

#endif /* !SMLM_FACTS_H */
