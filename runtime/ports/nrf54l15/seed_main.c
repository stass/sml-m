/* SPDX-License-Identifier: BSD-2-Clause */

/* The main of a firmware that holds one of the stack bound's seeds. */

#include "nrf54l15.h"
#include "seed_stack.h"
#include "smlm_run.h"

void
smlm_nrf54l15_main(void)
{
	smlm_nrf54l15_run_end(SMLM_RUN_RESULT_PASSED, smlm_seed_value());
}
