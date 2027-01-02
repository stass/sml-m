/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "recording_words.h"

#include <string.h>

#include "admission.h"
#include "container.h"
#include "load.h"
#include "smlm_image.h"
#include "smlm_kind_Samples_input.h"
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

/* Whether the need of a microphone asks for the denser codec. */
static bool
asks_for_gsm(const smlm_need_t *need)
{
	smlm_request_t request;

	return (smlm_request_of(need, &request) &&
	    request.value_count > SMLM_KINDS_PARAMETER_Samples_input_codec &&
	    smlm_load_le(request.values + SMLM_KINDS_PARAMETER_Samples_input_codec *
	    SMLM_IMAGE_REQUEST_VALUE_SIZE + SMLM_IMAGE_REQUEST_VALUE_LOW_OFFSET,
	    SMLM_IMAGE_REQUEST_VALUE_LOW_SIZE) == SMLM_KINDS_WORD_Samples_input_codec_gsm);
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
			out->is_gsm = asks_for_gsm(&need);
		}
	}
	out->records = hears && plays;
}

uint32_t
recording_fits_ms(bool is_gsm, uint32_t heap_bytes)
{
	const uint32_t block = is_gsm ? SMLM_SPEECH_GSM_BLOCK_BYTES : SMLM_SPEECH_BLOCK_BYTES;
	const uint32_t spoken = is_gsm ? SMLM_SPEECH_GSM_BLOCK_SAMPLES : SMLM_SPEECH_BLOCK_SAMPLES;
	/* An object of the heap is whole words. */
	const uint32_t bytes = (block + 3) / 4 * 4 + BESIDE_A_BLOCK;
	const uint64_t samples = (uint64_t)heap_bytes * spoken / bytes;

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
	    recording_fits_ms(image->is_gsm, heap_bytes) / 1000,
	    " seconds of recorded speech, if nothing else were in it.\n");
}
