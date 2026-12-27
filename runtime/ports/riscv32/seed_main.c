/* SPDX-License-Identifier: BSD-2-Clause */

/* The main of a firmware that holds one of the stack bound's seeds. */

#include "seed_stack.h"
#include "virt.h"

int
smlm_virt_main(void)
{
	return (smlm_seed_value() == 0);
}
