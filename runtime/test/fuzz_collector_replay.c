/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fuzz target of the collector in the gate.  Its corpus is the one that
 * make soak starts its fuzzing engine from (collector_seeds.h).  The target
 * ends the program where a promise breaks; what is tested here is that the
 * corpus gets as far as the collector: well typed programs are admitted, and
 * some hostile ones, they end in every way that a process can, and enough of
 * them are compared with a run that never collects.  Findings of a fuzzing
 * run are committed under fuzz/collector/ and replayed here.
 */

/* opendir and readdir, which glibc declares only for POSIX. */
#define	_POSIX_C_SOURCE	200809L

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "collector_seeds.h"
#include "unit.h"

#define	COUNT(array)	(sizeof(array) / sizeof((array)[0]))

/* The input that runs, which a program that ends there names. */
static char running[1024];

static void
name_running(void)
{
	if (running[0] != '\0')
		fprintf(stderr, "at input %s\n", running);
}

/* What the inputs of the corpus reached together. */
typedef struct {
	uint32_t	admitted, compared, lent, halted;
	uint64_t	collections;
	uint32_t	faults[SMLM_ISA_FAULT_COUNT + 1];
	bool		cut[SMLM_SCHED_COLLECTOR_STEP_COUNT + 1];
} reached_t;

static void
add(reached_t *all, const smlm_collector_report_t *r)
{
	all->admitted += r->admitted;
	all->compared += r->compared;
	all->lent += r->lent;
	all->collections += r->collections;
	if (r->ended && r->result == SMLM_ISA_RESULT_HALTED)
		all->halted++;
	else if (r->ended && r->result == SMLM_ISA_RESULT_FAULTED)
		all->faults[r->fault]++;
	for (size_t i = 0; i < COUNT(all->cut); i++)
		all->cut[i] |= r->cut[i];
}

static void
test_corpus_reaches_the_collector(smlm_unit_t *unit)
{
	uint8_t input[SMLM_FUZZ_COLLECTOR_MAX_INPUT];
	reached_t typed = { .admitted = 0 }, hostile = { .admitted = 0 };
	smlm_collector_report_t report;
	size_t size;

	for (uint32_t i = 0; i < COLLECTOR_SEEDS; i++) {
		size = collector_seed(i, input);
		snprintf(running, sizeof(running), "%u of the corpus",
		    (unsigned)i);
		smlm_fuzz_collector(input, size, &report);
		add((input[0] & SMLM_FUZZ_HOSTILE) != 0 ? &hostile : &typed,
		    &report);
	}
	running[0] = '\0';
	SMLM_CHECK_EQ(unit, typed.admitted, COLLECTOR_SEEDS * 3 / 4);
	SMLM_CHECK(unit, typed.compared > typed.admitted / 2);
	SMLM_CHECK(unit, typed.halted > typed.admitted / 3);
	SMLM_CHECK(unit, typed.collections > 4 * typed.admitted);
	SMLM_CHECK(unit, typed.lent > 0);
	SMLM_CHECK(unit, typed.faults[SMLM_ISA_FAULT_HEAP_LIMIT] > 0 &&
	    typed.faults[SMLM_ISA_FAULT_REGION_LIMIT] > 0 &&
	    typed.faults[SMLM_ISA_FAULT_STACK_LIMIT] > 0);
	SMLM_CHECK(unit, hostile.admitted > COLLECTOR_SEEDS / 5);
	SMLM_CHECK(unit, hostile.collections > hostile.admitted);
	SMLM_CHECK(unit, hostile.faults[SMLM_ISA_FAULT_BOUNDS] > 0);
	/* A process was ended in each phase of a collection. */
	for (size_t i = 1; i < COUNT(typed.cut); i++)
		SMLM_CHECK(unit, typed.cut[i] || hostile.cut[i]);
}

/* The longest inputs of one byte over and over: programs that repeat one or two
   statements as often as they have bytes and room for. */
static void
test_full_programs(smlm_unit_t *unit)
{
	uint8_t input[SMLM_FUZZ_COLLECTOR_MAX_INPUT];
	smlm_collector_report_t report;

	for (uint32_t byte = 0; byte <= UINT8_MAX; byte++) {
		memset(input, (int)byte, sizeof(input));
		input[0] = 0;
		snprintf(running, sizeof(running), "of bytes %u",
		    (unsigned)byte);
		smlm_fuzz_collector(input, sizeof(input), &report);
		SMLM_CHECK(unit, report.admitted);
	}
	running[0] = '\0';
}

/* No bytes, and a header alone, are inputs too. */
static void
test_short_inputs(smlm_unit_t *unit)
{
	static const uint8_t header[] = { SMLM_FUZZ_LENDS };
	smlm_collector_report_t report;

	smlm_fuzz_collector(NULL, 0, &report);
	SMLM_CHECK(unit, report.admitted && report.ended && report.compared);
	smlm_fuzz_collector(header, sizeof(header), &report);
	SMLM_CHECK(unit, report.admitted && report.ended && report.compared);
}

/* Every committed finding replays without a crash or a report. */
static void
test_findings_replay(smlm_unit_t *unit)
{
	uint8_t input[SMLM_FUZZ_COLLECTOR_MAX_INPUT];
	struct dirent *entry;
	smlm_collector_report_t report;
	FILE *file;
	DIR *dir;
	size_t size;
	int n;

	dir = opendir(SMLM_FUZZ_COLLECTOR_FINDINGS);
	SMLM_CHECK(unit, dir != NULL);
	while (dir != NULL && (entry = readdir(dir)) != NULL) {
		if (entry->d_name[0] == '.' ||
		    strcmp(entry->d_name, "README.md") == 0)
			continue;
		n = snprintf(running, sizeof(running), "%s/%s",
		    SMLM_FUZZ_COLLECTOR_FINDINGS, entry->d_name);
		file = n < 0 || (size_t)n >= sizeof(running) ? NULL :
		    fopen(running, "rb");
		if (file == NULL) {
			smlm_unit_fail(unit, __FILE__, __LINE__,
			    entry->d_name);
			continue;
		}
		size = fread(input, 1, sizeof(input), file);
		fclose(file);
		smlm_fuzz_collector(input, size, &report);
	}
	running[0] = '\0';
	if (dir != NULL)
		closedir(dir);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_corpus_reaches_the_collector),
	SMLM_UNIT_CASE(test_full_programs),
	SMLM_UNIT_CASE(test_short_inputs),
	SMLM_UNIT_CASE(test_findings_replay),
};

int
main(int argc, char *argv[])
{
	if (atexit(name_running) != 0)
		return (EXIT_FAILURE);
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
