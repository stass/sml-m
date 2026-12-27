/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fault of an undefined instruction on an Xtensa core.  The
 * label is global, so the ELF's symbol table gives the instruction's address,
 * which the case compares with the record's.
 */

#include "fault_cases.h"

void
smlm_fault_provoke(void)
{
	__asm__ volatile (
	    ".globl smlm_fault_undefined\n"
	    "smlm_fault_undefined:\n\t"
	    "ill");
}
