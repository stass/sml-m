/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fuzz target of the collector: a program that admission accepts, made
 * from the input (collector_program.h), runs in a small heap that collects at
 * every collection point, or where bit 2 says so.  The first bytes of an
 * input say how:
 *
 *   byte 0, bit 0   the program is hostile
 *   byte 0, bit 1   the heap moves after every collection (object.h)
 *   byte 0, bit 2   a collection only where room is short
 *   byte 0, bit 3   the program takes bytes that two devices lend
 *   byte 0, bits 4  the entries of the mark stack: 1, 2, 3 or 32
 *     and 5
 *   byte 1          the heap: 16 words and twice so many
 *   byte 2          the words of the scratch
 *   byte 3          the stack: the largest frame and eight times so many words
 *   bytes 4 to 6    the schedule: the quantum of each call in turn; one above
 *                   128 also has the call stopped at its first poll
 *   byte 7          when the process that ran before in the same memory was
 *                   ended, in calls of the schedule
 *   then            the bytes of the program
 *
 * A byte that the input does not have reads as zero, and an input is cut to
 * SMLM_FUZZ_COLLECTOR_MAX_INPUT bytes.
 */

#ifndef FUZZ_COLLECTOR_H
#define FUZZ_COLLECTOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "interp.h"
#include "smlm_isa.h"
#include "smlm_sched.h"

#define	SMLM_FUZZ_COLLECTOR_HEADER	8
#define	SMLM_FUZZ_COLLECTOR_MAX_INPUT	1024

/* The bits of byte 0. */
#define	SMLM_FUZZ_HOSTILE	1
#define	SMLM_FUZZ_MOVES		2
#define	SMLM_FUZZ_WHEN_SHORT	4
#define	SMLM_FUZZ_LENDS		8

/*
 * What an input reached: whether its program was admitted; the end of its runs
 * in the small heap, where they ended, and the collections of the first; the
 * scoped takes; the phases in which the earlier process was ended; and
 * whether the end was compared with that of a run that never collects.
 */
typedef struct smlm_collector_report smlm_collector_report_t;

struct smlm_collector_report {
	bool			admitted;
	bool			ended;
	bool			compared;
	smlm_isa_result_t	result;
	smlm_isa_fault_t	fault;
	uint64_t		collections;
	uint32_t		lent;
	bool			cut[SMLM_SCHED_COLLECTOR_STEP_COUNT + 1];
};

/*
 * Runs the input's program as above, and ends this one with a message where a
 * promise breaks that the comment of fuzz_collector.c lists.
 */
void	smlm_fuzz_collector(const uint8_t *data, size_t size,
	    smlm_collector_report_t *report);

/* The entry point of libFuzzer and compatible engines. */
int	LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

#endif
