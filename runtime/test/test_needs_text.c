/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The reader of an image's section on needs (tools/smlm-inspect/needs_text.h),
 * on the sample of its fuzz target: its text, line for line; every cut of it
 * and a byte more refused; and every byte of it changed to each other value, one
 * at a time, through the fuzz target.
 */

#include <stdio.h>
#include <string.h>

#include "fuzz_needs.h"
#include "needs_text.h"
#include "unit.h"

static void
test_text(smlm_unit_t *unit)
{
	static const char want[] =
	    "text queue: 512 bytes\n"
	    "needs: 2\n"
	    "need 0: class 1 \"level\", kind a1a1a1a1a1a1a1a1\n"
	    "  asks \"RADIO\", end policy 3\n"
	    "  value 0: -2\n"
	    "  value 1: 2 bytes 180f\n"
	    "need 1: setting \"na\\x00m\\x22\", kind 0000000000000000\n";
	static uint8_t input[SMLM_FUZZ_NEEDS_MAX_INPUT];
	const size_t size = smlm_fuzz_needs_sample(input);
	const needs_section_t section = {
	    .bytes = input + SMLM_FUZZ_NEEDS_HEAD,
	    .size = size - SMLM_FUZZ_NEEDS_HEAD, .class_count = 2,
	    .settings = true, .speaks = true };
	char got[sizeof(want) + 1] = "";
	const char *what;
	FILE *out = tmpfile();

	SMLM_CHECK(unit, out != NULL);
	SMLM_CHECK(unit, needs_text(&section, out, &what));
	rewind(out);
	SMLM_CHECK(unit, fread(got, 1, sizeof(got) - 1, out) ==
	    sizeof(want) - 1);
	fclose(out);
	SMLM_CHECK(unit, strcmp(got, want) == 0);
}

static void
test_cuts(smlm_unit_t *unit)
{
	static uint8_t input[SMLM_FUZZ_NEEDS_MAX_INPUT];
	const size_t size = smlm_fuzz_needs_sample(input);

	SMLM_CHECK(unit, smlm_fuzz_needs(input, size));
	SMLM_CHECK(unit, !smlm_fuzz_needs(input, size + 1));
	for (size_t cut = 0; cut < size; cut++)
		SMLM_CHECK(unit, !smlm_fuzz_needs(input, cut));
}

static void
test_changes(smlm_unit_t *unit)
{
	static uint8_t input[SMLM_FUZZ_NEEDS_MAX_INPUT];
	const size_t size = smlm_fuzz_needs_sample(input);
	size_t read = 0;

	for (size_t at = 0; at < size; at++) {
		const uint8_t kept = input[at];

		for (unsigned value = 0; value <= UINT8_MAX; value++) {
			input[at] = (uint8_t)value;
			read += smlm_fuzz_needs(input, size);
		}
		input[at] = kept;
	}
	/* Some changes are of a name or a number, and some of the layout. */
	SMLM_CHECK(unit, read > size && read < size * UINT8_MAX);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_text),
	SMLM_UNIT_CASE(test_cuts),
	SMLM_UNIT_CASE(test_changes),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
