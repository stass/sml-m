/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "recording_words.h"

#include <string.h>

#include "admission.h"
#include "container.h"
#include "smlm_kinds.h"
#include "smlm_speech.h"

/* What a block takes of a heap beside its bytes: its own object's head and the list's cell. */
enum { BESIDE_A_BLOCK = 8 + 12 };

static bool
is_of_kind(const smlm_need_t *need, uint32_t kind)
{
	return (memcmp(need->kind, smlm_kinds_table[kind].identification,
	    sizeof(smlm_kinds_table[kind].identification)) == 0);
}

void
recording_image_read(recording_image_t *out, const uint8_t *image, size_t size)
{
	bool hears = false, plays = false;
	smlm_container_t container;
	smlm_sections_t sections;
	smlm_app_figures_t app;
	smlm_refusal_t refusal;
	uint32_t at = 0;

	*out = (recording_image_t){ .records = false };
	if (smlm_container_read(image, size, &container) != SMLM_CONTAINER_ACCEPTED)
		return;
	sections = smlm_image_sections(&container);
	sections.kinds = smlm_kinds_table;
	sections.kind_count = SMLM_KINDS_COUNT;
	if (!smlm_quotas_stated(&sections, &app, &refusal))
		return;
	for (uint32_t i = 0; i < container.process_classes; i++) {
		const smlm_class_t class = smlm_class_at(&sections, i);

		for (uint32_t n = 0; n < class.needs && at < app.need_count; n++, at++) {
			const smlm_need_t need = smlm_need_at(&sections, &app, at);

			plays = plays || is_of_kind(&need, SMLM_KINDS_KIND_Samples_output);
			if (hears || !is_of_kind(&need, SMLM_KINDS_KIND_Samples_input))
				continue;
			hears = true;
			out->heap_bytes = class.shares_heap ? 0 : class.heap_space_bytes;
		}
	}
	out->records = hears && plays;
}

uint32_t
recording_fits_ms(uint32_t heap_bytes)
{
	const uint64_t samples = (uint64_t)heap_bytes * SMLM_SPEECH_BLOCK_SAMPLES /
	    (SMLM_SPEECH_BLOCK_BYTES + BESIDE_A_BLOCK);

	return ((uint32_t)(samples * 1000 / SMLM_SPEECH_A_SECOND));
}

void
recording_say(sink_t to, const recording_image_t *image, const smlm_slot_report_t *was,
    const smlm_slot_report_t *report)
{
	const uint32_t heap_bytes = image->heap_bytes != 0 ? image->heap_bytes :
	    report->given_heap_bytes;

	if (!image->records || was->process_count != 0 || report->process_count == 0)
		return;
	sink_numbered(to, "Its memory would hold about ",
	    recording_fits_ms(heap_bytes) / 1000,
	    " seconds of recorded speech, if nothing else were in it.\n");
}
