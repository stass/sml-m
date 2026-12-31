/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The passes over a schema section (schemas.h), which this file compiles
 * with a load that counts: a pass takes every word of a table once, so no two
 * decisions of it can rest on two values of one word, and no table takes more
 * than two passes, which bounds the time of a load.  What the passes admit is
 * compared with the specification by schema_admission.rb.  The committed
 * findings of the fuzz target run here too.
 */

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "admission.h"
#include "load.h"

/* The section whose loads are counted, by its words. */
static const uint8_t *counted_section;
static uint32_t counted_loads[128];

static uint32_t
counted_load(const uint8_t *bytes, uint32_t count)
{
	if (counted_section != NULL && bytes >= counted_section &&
	    bytes < counted_section + sizeof(counted_loads))
		counted_loads[(bytes - counted_section) / 4]++;
	return (smlm_load_le(bytes, count));
}

/*
 * The shapes that the tables below name, in place of an image's: shape n is a
 * vector whose elements take n slots, and ELEMENTS + n its array.
 */
enum { ELEMENTS = 100 };

static bool
shape_of_slots(const smlm_code_t *code, smlm_shape_id_t id, smlm_shape_t *shape)
{
	const bool array = id.raw > ELEMENTS;

	(void)code;
	*shape = array ? (smlm_shape_t){ .kind = SMLM_IMAGE_SHAPE_KIND_ARRAY,
	    .slots = id.raw - ELEMENTS } :
	    (smlm_shape_t){ .kind = SMLM_IMAGE_SHAPE_KIND_VECTOR,
	    .link = ELEMENTS + id.raw };
	return (true);
}

static uint32_t
bitmap_of_scalars(const smlm_code_t *code, smlm_shape_id_t id, uint32_t index)
{
	(void)code;
	(void)id;
	(void)index;
	return (0);
}

#define	smlm_code_shape		shape_of_slots
#define	smlm_code_shape_bitmap	bitmap_of_scalars
#define	smlm_load_le		counted_load
#define	smlm_schemas_admitted	counted_schemas_admitted
#include "../src/schemas.c"
#undef	smlm_load_le
#undef	smlm_code_shape_bitmap
#undef	smlm_code_shape

#include "fuzz_tables.h"
#include "unit.h"

/* A word of a run. */
#define	RUN_WORD(kind, repr, leaves, unused, names)			\
	((uint32_t)(kind) | (uint32_t)(repr) << 4 | (uint32_t)(leaves) << 6 | \
	    (uint32_t)(unused) << 8 | (uint32_t)(names) << 16)
#define	LEAF_WORD(name)							\
	RUN_WORD(SMLM_IMAGE_RUN_KIND_LEAF, 0, 0, 0,			\
	    SMLM_IMAGE_TABLE_LEAF_##name)

enum { RECORD_WORDS = 3, HEAD_WORDS = 1, LIMIT = 64 };

/*
 * Two descriptors: a u8 alone, and a flat datatype of a u8 or of nothing
 * beside a byte string, which grows evenly.
 */
static const uint32_t two_tables[] = {
	2,
	7, 0x00000001, 0x00010001,
	8, 0x00110105, 0x01fe0005,
	LEAF_WORD(U8),
	RUN_WORD(SMLM_IMAGE_RUN_KIND_DATATYPE,
	    SMLM_IMAGE_TABLE_REPRESENTATION_FLAT, 0, 0, 7),
	2u << 16 | 2,
	0,
	1u << 3 | SMLM_IMAGE_TABLE_ALTERNATIVE_EMPTY,
	5u << 3 | SMLM_IMAGE_TABLE_ALTERNATIVE_RUN,
	LEAF_WORD(U8),
	RUN_WORD(SMLM_IMAGE_RUN_KIND_END, 0, SMLM_IMAGE_TABLE_LEAVING_INLINE,
	    0, 0),
	LEAF_WORD(BYTES),
};

/*
 * The section of one descriptor, vectors vectors in a row: the elements of
 * the nth, from one, are n u8, so no two of them grow alike.  Its length in
 * words.
 */
static uint32_t
vectors_of_u8(uint32_t *section, uint32_t vectors)
{
	const uint32_t start = HEAD_WORDS + RECORD_WORDS;
	uint32_t at = start;

	for (uint32_t n = 1; n <= vectors; n++) {
		const uint32_t entry = at - start;

		section[at++] = RUN_WORD(SMLM_IMAGE_RUN_KIND_VECTOR, 0, 0, 0,
		    entry + n + 3);
		section[at++] = RUN_WORD(SMLM_IMAGE_RUN_KIND_OBJECT, 0, 0, 0, n);
		for (uint32_t i = 0; i < n; i++)
			section[at++] = LEAF_WORD(U8);
		section[at++] = RUN_WORD(SMLM_IMAGE_RUN_KIND_END, 0,
		    SMLM_IMAGE_TABLE_LEAVING_ELEMENT, 0, entry);
	}
	/*
	 * A header and a count of four bytes for each vector; the rest of the limit, and
	 * of the 128 words, at a word for a byte.
	 */
	section[0] = 1;
	section[1] = start;
	section[2] = vectors | vectors << 8 |
	    (vectors + LIMIT - 4 * vectors) << 16;
	section[3] = 4 * vectors |
	    (4 * vectors + SMLM_CODEC_TABLE_SLOTS - vectors) << 16;
	return (at);
}

/* Admits the section of words words, whose loads are then counted. */
static bool
admitted(const uint32_t *words, uint32_t count)
{
	_Alignas(uint64_t) uint8_t scratch[SMLM_SCHEMAS_SCRATCH_BYTES];
	_Alignas(uint64_t) static const unsigned char no_code[
	    sizeof(smlm_code_storage_t)];
	static uint8_t section[sizeof(counted_loads)];
	smlm_refusal_t refusal = { .kind = SMLM_REFUSAL_FORM };
	bool passes;

	for (size_t i = 0; i < 4 * (size_t)count; i++)
		section[i] = (uint8_t)(words[i / 4] >> 8 * (i % 4));
	memset(counted_loads, 0, sizeof(counted_loads));
	counted_section = section;
	passes = counted_schemas_admitted(
	    (const smlm_code_t *)(const void *)no_code, section,
	    4 * (size_t)count, LIMIT, scratch, &refusal);
	counted_section = NULL;
	return (passes);
}

static void
test_each_word_loaded_once_a_pass(smlm_unit_t *unit)
{
	enum { WORDS = sizeof(two_tables) / sizeof(two_tables[0]) };

	SMLM_CHECK(unit, admitted(two_tables, WORDS));
	SMLM_CHECK_EQ(unit, counted_loads[0], 1);
	/* A record's words: the start, then three figures and two. */
	for (uint32_t n = 0; n < 2; n++) {
		const uint32_t *row = counted_loads + HEAD_WORDS +
		    n * RECORD_WORDS;

		SMLM_CHECK_EQ(unit, row[0], 1);
		SMLM_CHECK_EQ(unit, row[1], 3);
		SMLM_CHECK_EQ(unit, row[2], 2);
	}
	for (uint32_t i = HEAD_WORDS + 2 * RECORD_WORDS; i < WORDS; i++)
		SMLM_CHECK_EQ(unit, counted_loads[i], 1);
}

/* However many growths a table has, it is passed over twice. */
static void
test_two_passes_at_most(smlm_unit_t *unit)
{
	uint32_t section[sizeof(counted_loads) / sizeof(counted_loads[0])];

	for (uint32_t vectors = 1; vectors <= SMLM_CODEC_DECODED_OBJECTS;
	    vectors++) {
		const uint32_t count = vectors_of_u8(section, vectors);

		SMLM_CHECK(unit, admitted(section, count));
		for (uint32_t i = HEAD_WORDS + RECORD_WORDS; i < count; i++)
			SMLM_CHECK_EQ(unit, counted_loads[i], 2);
	}
}

/* Every committed finding of the fuzz target replays without a crash. */
static void
test_findings_replay(smlm_unit_t *unit)
{
	static uint8_t input[1 << 16];
	DIR *dir = opendir(SMLM_FUZZ_TABLES_FINDINGS);
	struct dirent *entry;
	char path[1024];
	FILE *file;
	int n;

	SMLM_CHECK(unit, dir != NULL);
	if (dir == NULL)
		return;
	while ((entry = readdir(dir)) != NULL) {
		if (entry->d_name[0] == '.' ||
		    strcmp(entry->d_name, "README.md") == 0)
			continue;
		n = snprintf(path, sizeof(path), "%s/%s",
		    SMLM_FUZZ_TABLES_FINDINGS, entry->d_name);
		if (n < 0 || (size_t)n >= sizeof(path) ||
		    (file = fopen(path, "rb")) == NULL) {
			smlm_unit_fail(unit, __FILE__, __LINE__,
			    entry->d_name);
			continue;
		}
		(void)LLVMFuzzerTestOneInput(input,
		    fread(input, 1, sizeof(input), file));
		fclose(file);
	}
	closedir(dir);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_each_word_loaded_once_a_pass),
	SMLM_UNIT_CASE(test_two_passes_at_most),
	SMLM_UNIT_CASE(test_findings_replay),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
