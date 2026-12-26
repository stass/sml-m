/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The interpreter of the runners (recorded_interp.c), in the build that counts,
 * whose entry counts the instructions that the processes of an engine start.
 */

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#define	smlm_interpret		uncounted_interpret
#include "recorded_interp.c"
#undef smlm_interpret

#include "counted_interp.h"

smlm_call_t	smlm_interpret(smlm_process_t *process, smlm_fuel_t quantum,
		    const smlm_stop_reader_t *stop);

/* One engine runs in a process of the host, with one image. */
static smlm_pc_counts_t counts;

smlm_call_t
smlm_interpret(smlm_process_t *process, smlm_fuel_t quantum,
    const smlm_stop_reader_t *stop)
{
	if (counts.counts == NULL) {
		counts.units = smlm_code_length(process->code).raw;
		counts.counts = calloc(counts.units, sizeof(*counts.counts));
		if (counts.counts == NULL)
			abort();
	}
	return (smlm_interpret_by(SMLM_DISPATCH_SWITCH, process, quantum, stop,
	    NULL, &counts));
}

void
print_starts(void)
{
	for (uint32_t pc = 0; pc < counts.units; pc++)
		if (counts.counts[pc] != 0)
			printf("started %" PRIu32 " %" PRIu64 "\n", pc,
			    counts.counts[pc]);
	free(counts.counts);
	counts = (smlm_pc_counts_t){ .counts = NULL };
}
