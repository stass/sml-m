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
#define	smlm_process_again	uncounted_process_again
#include "recorded_interp.c"
#undef smlm_interpret
#undef smlm_process_again

#include "counted_interp.h"

smlm_call_t	smlm_interpret(smlm_process_t *process, smlm_fuel_t quantum,
		    const smlm_stop_reader_t *stop);
void		smlm_process_again(smlm_process_t *p);

/*
 * One engine runs in a process of the host, with one image.  Its processes add
 * to the same counts, but whether the next step resumes an instruction is each
 * process's own: another may run between two steps of one instruction.
 */
static uint64_t	*counts;
static uint32_t	 units;
static bool	*resuming;	/* by slot */
static uint32_t	 slots;

/* The record of the process in slot; that of a slot not seen before is false. */
static bool *
resuming_of(uint32_t slot)
{
	if (slot >= slots) {
		resuming = realloc(resuming, (slot + 1) * sizeof(*resuming));
		if (resuming == NULL)
			abort();
		while (slots <= slot)
			resuming[slots++] = false;
	}
	return (&resuming[slot]);
}

smlm_call_t
smlm_interpret(smlm_process_t *process, smlm_fuel_t quantum,
    const smlm_stop_reader_t *stop)
{
	smlm_pc_counts_t own;
	smlm_call_t call;

	if (counts == NULL) {
		units = smlm_code_length(process->code).raw;
		counts = calloc(units, sizeof(*counts));
		if (counts == NULL)
			abort();
	}
	own = (smlm_pc_counts_t){ .counts = counts, .units = units,
	    .resuming = *resuming_of(process->slot) };
	call = smlm_interpret_by(SMLM_DISPATCH_SWITCH, process, quantum, stop,
	    NULL, &own);
	*resuming_of(process->slot) = own.resuming;
	return (call);
}

/* The process before p in its slot may have ended within an instruction. */
void
smlm_process_again(smlm_process_t *p)
{
	uncounted_process_again(p);
	*resuming_of(p->slot) = false;
}

void
print_starts(void)
{
	for (uint32_t pc = 0; pc < units; pc++)
		if (counts[pc] != 0)
			printf("started %" PRIu32 " %" PRIu64 "\n", pc,
			    counts[pc]);
	free(counts);
	free(resuming);
	counts = NULL;
	resuming = NULL;
	units = slots = 0;
}
