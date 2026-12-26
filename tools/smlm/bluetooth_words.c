/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio of an image and of a report (bluetooth_words.h).  The name in the
 * image goes through the escaping funnel.
 */

#include <inttypes.h>
#include <string.h>

#include "admission.h"
#include "bluetooth_words.h"
#include "container.h"
#include "load.h"
#include "section_file.h"
#include "smlm_image.h"
#include "smlm_kind_Bluetooth_advertisement.h"
#include "smlm_kinds.h"

/* ---- the image -------------------------------------------------------------- */

static bool
is_of_kind(const smlm_need_t *need, uint32_t kind)
{
	return (memcmp(need->kind, smlm_kinds_table[kind].identification,
	    SMLM_KIND_IDENTIFICATION) == 0);
}

/*
 * Takes the name that an advertisement's request states: the bytes of the
 * strings stand in the order of the values, each of which is its length.  A
 * name that is longer than a board has is refused by the board, and none here.
 */
static void
take_name(bluetooth_image_t *out, const smlm_need_t *need)
{
	enum { NAME = SMLM_KINDS_PARAMETER_Bluetooth_advertisement_name };
	const uint8_t *value, *string;
	smlm_request_t request;
	uint32_t length = 0, left;

	if (!smlm_request_of(need, &request) || request.value_count <= NAME)
		return;
	string = request.strings;
	left = request.strings_bytes;
	for (uint32_t i = 0; i <= NAME; i++) {
		string += length;
		left -= length;
		value = request.values + (size_t)i * SMLM_IMAGE_REQUEST_VALUE_SIZE;
		length = 0;
		if (smlm_load_le(value + SMLM_IMAGE_REQUEST_VALUE_HIGH_OFFSET,
		    SMLM_IMAGE_REQUEST_VALUE_HIGH_SIZE) ==
		    SMLM_IMAGE_STRING_VALUE)
			length = smlm_load_le(value +
			    SMLM_IMAGE_REQUEST_VALUE_LOW_OFFSET,
			    SMLM_IMAGE_REQUEST_VALUE_LOW_SIZE);
		if (length > left)
			return;
	}
	if (length < sizeof(out->name_untrusted))
		memcpy(out->name_untrusted, string, length);
}

void
bluetooth_needs_read(bluetooth_image_t *out, const uint8_t *section,
    size_t size, uint32_t class_count, bool settings)
{
	const smlm_sections_t sections = { .quotas = section,
	    .quotas_bytes = size, .class_count = class_count,
	    .settings = settings, .kinds = smlm_kinds_table,
	    .kind_count = SMLM_KINDS_COUNT };
	smlm_app_figures_t app;
	smlm_refusal_t refusal;
	smlm_need_t need;

	*out = (bluetooth_image_t){ .asks = false };
	if (!smlm_quotas_stated(&sections, &app, &refusal))
		return;
	for (uint32_t i = 0; i < app.need_count; i++) {
		need = smlm_need_at(&sections, &app, i);
		if (is_of_kind(&need, SMLM_KINDS_KIND_Bluetooth_advertisement)) {
			out->asks = true;
			take_name(out, &need);
		} else if (is_of_kind(&need,
		    SMLM_KINDS_KIND_Bluetooth_characteristic)) {
			out->asks = true;
		}
	}
}

void
bluetooth_image_read(bluetooth_image_t *out, const uint8_t *image, size_t size)
{
	smlm_container_t container;
	smlm_sections_t sections;

	*out = (bluetooth_image_t){ .asks = false };
	if (smlm_container_read(image, size, &container) !=
	    SMLM_CONTAINER_ACCEPTED)
		return;
	sections = smlm_image_sections(&container);
	bluetooth_needs_read(out, sections.quotas, sections.quotas_bytes,
	    sections.class_count, sections.settings);
}

/* ---- the report ------------------------------------------------------------- */

bool
bluetooth_is_settled(const smlm_slot_radio_t *radio)
{
	return (radio->link != 0);
}

/* The name that a phone shows, in quotes. */
static void
say_name(FILE *to, const bluetooth_image_t *image,
    const smlm_slot_radio_t *radio)
{
	fputc('"', to);
	if (image->name_untrusted[0] == '\0')
		fprintf(to, SMLM_BLUETOOTH_DEFAULT_NAME_START "%04" PRIX32,
		    radio->name_end);
	else
#ifdef SMLM_BOARD_SEED_RAW_RADIO_NAME
		fputs(image->name_untrusted, to);
#else
		put_untrusted(to, (untrusted_text_t){ image->name_untrusted });
#endif
	fputc('"', to);
}

void
bluetooth_say(FILE *to, const bluetooth_image_t *image,
    const smlm_slot_radio_t *radio, bool ended)
{
	const char *const still = ended ? "still " : "";
	const char *const nobody = ended ?
	    ", and what it writes reaches no program.\n" : ".\n";

	if (radio->state == 0) {
		fputs("The board has not said what became of its radio.\n", to);
	} else if (radio->state == SMLM_SLOT_LINE_KIND_SILENT) {
		fputs("The board's radio did not start, so no phone finds the "
		    "board. The board gives no reason. Unplug it, plug it in and "
		    "run this again.\n", to);
	} else if (radio->link == SMLM_SLOT_LINE_KIND_ADVERTISES) {
		fprintf(to, "A phone %sfinds the board as ", still);
		say_name(to, image, radio);
		fputs(nobody, to);
	} else if (radio->link == SMLM_SLOT_LINE_KIND_CONNECTED) {
		fprintf(to, "A phone is %sconnected to the board, whose name is ",
		    still);
		say_name(to, image, radio);
		fputs(nobody, to);
	} else {
		fputs("The board's radio started, but the board does not "
		    "advertise, so no phone finds it. Unplug it, plug it in and "
		    "run this again.\n", to);
	}
	if (ended && radio->outstanding)
		fputs("The radio has not yet taken the last change of what the "
		    "board advertises.\n", to);
}
