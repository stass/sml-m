/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The console of a board's own test on a host: what it says, and once a run is over its
 * verdict for the program's.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "smlm_zephyr.h"

void
smlm_zephyr_put(char byte)
{
	static char said[256];
	static size_t count;

	putchar(byte);
	said[count++] = byte;
	if (byte != '\n' && count < sizeof(said) - 1)
		return;
	said[count] = '\0';
	count = 0;
	if (strstr(said, ": PASSED") != NULL)
		exit(EXIT_SUCCESS);
	if (strstr(said, ": FAILED") != NULL)
		exit(EXIT_FAILURE);
}
