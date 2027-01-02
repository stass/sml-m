/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* About how long a program can record (tools/smlm/recording_words.h), on images laid out here. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "admission.h"
#include "assembly.h"
#include "container.h"
#include "container_samples.h"
#include "file_sink.h"
#include "recording_words.h"
#include "smlm_kind_Samples_input.h"
#include "smlm_kinds.h"
#include "unit.h"

enum { HEAP = 48000 };

static uint8_t	image[SMLM_SAMPLE_MAX];

/*
 * Reads the image whose process states that heap and has the count needs, each of its kind, the
 * first with a value for its parameter where value is not null.
 */
static recording_image_t
read_image(const uint32_t *kinds, uint32_t count, const int64_t *value)
{
	static const uint8_t table[] = { 0, 0, 0, 15 };
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = HEAP,
	    SMLM_STARTS(1), .needs = count };
	smlm_sample_need_t needs[] = { { .field = "one",
	    .asked = value != NULL ? "MICROPHONE" : NULL, .values = value,
	    .value_count = value != NULL ? 1 : 0 }, { .field = "two" } };
	smlm_asm_t code = { .size = 0 };
	recording_image_t read;
	size_t size;

	for (uint32_t i = 0; i < count; i++)
		memcpy(needs[i].kind, smlm_kinds_table[kinds[i]].identification,
		    sizeof(needs[i].kind));
	smlm_op_ret(&code, 0, 0);
	size = smlm_sample_devices_app(code.bytes, smlm_asm_finish(&code), table,
	    sizeof(table), &class, 1, needs, image);
	if (size == 0)
		abort();
	recording_image_read(&read, image, size);
	return (read);
}

static void
test_image(smlm_unit_t *unit)
{
	static const uint32_t both[] = { SMLM_KINDS_KIND_Samples_input,
	    SMLM_KINDS_KIND_Samples_output };
	static const uint32_t played[] = { SMLM_KINDS_KIND_Pin_output,
	    SMLM_KINDS_KIND_Samples_output };
	static const int64_t codecs[] = { SMLM_KINDS_WORD_Samples_input_codec_adpcm,
	    SMLM_KINDS_WORD_Samples_input_codec_gsm };
	recording_image_t read = read_image(both, 2, NULL);

	SMLM_CHECK(unit, read.records);
	SMLM_CHECK_EQ(unit, read.heap_bytes, HEAP);
	SMLM_CHECK(unit, !read.is_gsm);
	SMLM_CHECK(unit, read_image(both, 2, &codecs[1]).is_gsm);
	SMLM_CHECK(unit, !read_image(both, 2, &codecs[0]).is_gsm);
	SMLM_CHECK(unit, !read_image(both, 1, NULL).records);
	SMLM_CHECK(unit, !read_image(played, 2, NULL).records);
	recording_image_read(&read, image, 0);
	SMLM_CHECK(unit, !read.records);
}

/* A block of 241 samples has 124 bytes and 20 beside them, and one of 320 takes 68 and 20. */
static void
test_seconds(smlm_unit_t *unit)
{
	SMLM_CHECK_EQ(unit, recording_fits_ms(false, 0), 0);
	SMLM_CHECK_EQ(unit, recording_fits_ms(false, 144 * 8000), 241 * 1000);
	SMLM_CHECK_EQ(unit, recording_fits_ms(false, UINT32_MAX) / 1000, 898513);
	SMLM_CHECK_EQ(unit, recording_fits_ms(true, 88 * 8000), 320 * 1000);
}

static const char *
said(const recording_image_t *read, uint32_t were, uint32_t are, uint32_t given)
{
	static char words[256];
	FILE *const to = fmemopen(words, sizeof(words), "w");

	recording_say(file_sink(to), read, &(smlm_slot_report_t){ .process_count = were },
	    &(smlm_slot_report_t){ .process_count = are, .given_heap_bytes = given });
	(void)fputc('\0', to);
	(void)fclose(to);
	return (words);
}

static void
test_words(smlm_unit_t *unit)
{
	static const char *const ten =
	    "Its memory would hold about 10 seconds of recorded speech, if nothing else were in it.\n";

	SMLM_CHECK(unit, strcmp(said(&(recording_image_t){ .records = true,
	    .heap_bytes = HEAP }, 0, 2, 9), ten) == 0);
	SMLM_CHECK(unit, strcmp(said(&(recording_image_t){ .records = true }, 0, 2, HEAP),
	    ten) == 0);
	SMLM_CHECK(unit, strstr(said(&(recording_image_t){ .records = true, .is_gsm = true },
	    0, 2, HEAP), "about 21 seconds") != NULL);
	SMLM_CHECK(unit, said(&(recording_image_t){ .records = true }, 2, 2, HEAP)[0] == '\0');
	SMLM_CHECK(unit, said(&(recording_image_t){ .records = true }, 0, 0, HEAP)[0] == '\0');
	SMLM_CHECK(unit, said(&(recording_image_t){ .records = false }, 0, 2, HEAP)[0] == '\0');
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_image),
		SMLM_UNIT_CASE(test_seconds),
		SMLM_UNIT_CASE(test_words),
	};

	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv));
}
