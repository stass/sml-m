/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fuzz target of the reader of a snapshot: fuzz_snapshot.h.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fuzz_snapshot.h"
#include "smlm_image.h"
#include "smlm_isa.h"
#include "smlmicro.h"
#include "snapshot.h"

/* Without it a sanitizer or a libFuzzer build has its own. */
int	LLVMFuzzerTestOneInput(const uint8_t *input, size_t size);

#define	CODE_BYTES	40u
#define	CODE_SUM	0x12345678u
#define	NAMES		"app.sml" "main" "lo\\op" "list.sml" "nth"

/* Runs: the byte of the code and the place.  Then the places, the ends of names. */
static const uint32_t debug_words[] = {
	3, 3, 5,
	0, 0,  10, 1,  20, 2,
	0, SMLM_IMAGE_DEBUG_SOURCE_PROGRAM, 1, 30, 1, 0,
	0, SMLM_IMAGE_DEBUG_SOURCE_PROGRAM, 2, 12, 3, 0,
	3, SMLM_IMAGE_DEBUG_SOURCE_LIBRARY, 4, 7, 5, 2,
	7, 11, 16, 24, 27,
};

snapshot_image_t
smlm_fuzz_snapshot_image(void)
{
	static uint8_t debug[sizeof(debug_words) + sizeof(NAMES) - 1];
	snapshot_image_t image = { .path_untrusted = "app\x1b.img",
		.code_bytes = CODE_BYTES, .code_sum = CODE_SUM };

	for (size_t i = 0; i < sizeof(debug_words) / 4; i++)
		smlm_snapshot_put_le(debug + 4 * i, debug_words[i], 4);
	memcpy(debug + sizeof(debug_words), NAMES, sizeof(NAMES) - 1);
	image.source.has_debug = source_map_read(&image.source.lines, debug,
	    sizeof(debug));
	if (!image.source.has_debug)
		abort();
	return (image);
}

/* Gives each record its checksum: the bytes behind a mark, as far as they go. */
static void
reseal(uint8_t *bytes, size_t size)
{
	size_t record;
	uint64_t mark;

	for (size_t at = 0; size - at >= 4; at += record) {
		mark = smlm_snapshot_get_le(bytes + at, 4);
		record = 1;
		if (mark == (SMLM_SNAPSHOT_MARK |
		    SMLM_SNAPSHOT_RECORD_KIND_ENGINE))
			record = SMLM_SNAPSHOT_ENGINE_SIZE;
		else if (mark == (SMLM_SNAPSHOT_MARK |
		    SMLM_SNAPSHOT_RECORD_KIND_APP))
			record = SMLM_SNAPSHOT_APP_SIZE;
		else if (mark == (SMLM_SNAPSHOT_MARK |
		    SMLM_SNAPSHOT_RECORD_KIND_PROCESS))
			record = SMLM_SNAPSHOT_PROCESS_SIZE;
		if (record > size - at)
			record = 1;
		if (record > 1)
			smlm_snapshot_put_le(bytes + at + record - 4,
			    smlm_snapshot_sum(bytes + at, record - 4), 4);
	}
}

static size_t
put_process(uint8_t *out, smlm_snapshot_process_fields_t v,
    const uint32_t *callers, const uint32_t *fault_callers)
{
	v.kind = SMLM_SNAPSHOT_MARK | SMLM_SNAPSHOT_RECORD_KIND_PROCESS;
	for (size_t i = 0; callers != NULL && callers[i] != 0; i++)
		smlm_snapshot_put_le(v.callers + 4 * i, callers[i], 4);
	for (size_t i = 0; fault_callers != NULL && fault_callers[i] != 0; i++)
		smlm_snapshot_put_le(v.fault_callers + 4 * i,
		    fault_callers[i], 4);
	smlm_snapshot_put_process(out, &v);
	return (SMLM_SNAPSHOT_PROCESS_SIZE);
}

static size_t
put_app(uint8_t *out, smlm_snapshot_app_fields_t v)
{
	v.kind = SMLM_SNAPSHOT_MARK | SMLM_SNAPSHOT_RECORD_KIND_APP;
	smlm_snapshot_put_app(out, &v);
	return (SMLM_SNAPSHOT_APP_SIZE);
}

size_t
smlm_fuzz_snapshot_sample(uint8_t *out)
{
	const uint32_t callers[] = { 12, 5, 0 }, fault_callers[] = { 12, 0 };
	const uint32_t bytes = SMLM_SNAPSHOT_BYTES(2, 3);
	uint8_t *const snapshot = out + SMLM_FUZZ_SNAPSHOT_HEAD;
	size_t at = SMLM_SNAPSHOT_ENGINE_SIZE;

	out[0] = 0;
	smlm_snapshot_put_engine(snapshot, &(smlm_snapshot_engine_fields_t){
	    .kind = SMLM_SNAPSHOT_MARK | SMLM_SNAPSHOT_RECORD_KIND_ENGINE,
	    .format = SMLM_SNAPSHOT_FORMAT,
	    .instructions = SMLM_IMAGE_MINOR_VERSION,
	    .bytes = bytes, .whole = bytes, .clock = 2500000,
	    .tick_hz = 1000000, .apps = 2 });
	at += put_app(snapshot + at, (smlm_snapshot_app_fields_t){ .app = 1,
	    .state = SMLM_APP_RUNNING, .processes = 2, .quiet = 1,
	    .code_bytes = CODE_BYTES, .code_sum = CODE_SUM });
	at += put_process(snapshot + at, (smlm_snapshot_process_fields_t){
	    .app = 1, .process = 0, .class_index = 0,
	    .activity = SMLM_SNAPSHOT_ACTIVITY_WAITS,
	    .operation = SMLM_ISA_OPCODE_RECV, .place = 21, .frames = 5,
	    .due = 2750000, .stack_used = 18, .stack_words = 64,
	    .heap_used = 30, .heap_words = 128, .collections = 1,
	    .mailbox_words = 16, .registrations = 2, .fired = 1,
	    .oldest = 4000, .restarts = 0 }, callers, NULL);
	at += put_process(snapshot + at, (smlm_snapshot_process_fields_t){
	    .app = 1, .process = 1, .class_index = 1,
	    .activity = SMLM_SNAPSHOT_ACTIVITY_RESTARTING,
	    .operation = SMLM_SNAPSHOT_NO_OPERATION, .due = 2501000,
	    .oldest = SMLM_NEVER, .restarts = 1, .faults = 2,
	    .end = SMLM_END_FAULTED, .fault = SMLM_ISA_FAULT_DIVIDE_BY_ZERO,
	    .fault_place = 25 }, NULL, fault_callers);
	at += put_app(snapshot + at, (smlm_snapshot_app_fields_t){ .app = 2,
	    .state = SMLM_APP_STOPPED, .processes = 1,
	    .code_bytes = CODE_BYTES + 1, .code_sum = CODE_SUM });
	at += put_process(snapshot + at, (smlm_snapshot_process_fields_t){
	    .app = 2, .process = 0, .class_index = 3,
	    .activity = SMLM_SNAPSHOT_ACTIVITY_STOPPED,
	    .operation = SMLM_SNAPSHOT_NO_OPERATION, .due = SMLM_NEVER,
	    .oldest = SMLM_NEVER, .end = SMLM_END_RETURNED, .discarded = 3 },
	    NULL, NULL);
	reseal(snapshot, at);
	return (SMLM_FUZZ_SNAPSHOT_HEAD + at);
}

bool
smlm_fuzz_snapshot(const uint8_t *input, size_t size)
{
	const snapshot_image_t image = smlm_fuzz_snapshot_image();
	snapshot_told_t told;
	size_t text_size = 0;
	char *text = NULL;
	uint8_t *bytes;
	FILE *to;

	if (size < SMLM_FUZZ_SNAPSHOT_HEAD)
		return (false);
	size -= SMLM_FUZZ_SNAPSHOT_HEAD;
	bytes = malloc(size + (size == 0));
	to = open_memstream(&text, &text_size);
	if (bytes == NULL || to == NULL)
		abort();
	memcpy(bytes, input + SMLM_FUZZ_SNAPSHOT_HEAD, size);
	if ((input[0] & 1) != 0)
		reseal(bytes, size);
	told = snapshot_text(to, bytes, size, &image, 1);
	if (fclose(to) != 0)
		abort();
	if ((text_size == 0) != (told == SNAPSHOT_NONE ||
	    told == SNAPSHOT_OF_ANOTHER_FORMAT))
		abort();
	for (size_t i = 0; i < text_size; i++)
		if (text[i] != '\n' && (text[i] < 0x20 || text[i] > 0x7e))
			abort();
	free(text);
	free(bytes);
	return (told == SNAPSHOT_TOLD);
}

int
LLVMFuzzerTestOneInput(const uint8_t *input, size_t size)
{
	(void)smlm_fuzz_snapshot(input, size);
	return (0);
}
