/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 */

/*
 * The firmware that qualifies the core's floating-point helpers on this machine.
 * A fault in one ends the run by the port's own entry.
 */

#include "qualify_float_helpers.h"
#include "virt.h"

void
smlm_qualify_write(const char *text)
{
	smlm_virt_puts(text);
}

int
smlm_virt_main(void)
{
	return (smlm_qualify_helpers() ? SMLM_VIRT_EXIT_PASS :
	    SMLM_VIRT_EXIT_FAIL);
}
