/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What an image asks of the radio (tools/smlm/bluetooth_words.h), read from
 * images with needs of each sort and from every change of one byte, and the words
 * for each state of a radio.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "admission.h"
#include "assembly.h"
#include "bluetooth_words.h"
#include "container.h"
#include "container_samples.h"
#include "smlm_kind_Bluetooth_advertisement.h"
#include "smlm_kinds.h"
#include "unit.h"

static char	words[1024];
static uint8_t	image[SMLM_SAMPLE_MAX];

/* The identifier of a service, behind which a name stands in a request. */
#define	SERVICE	"\1\2\3\4\5\6\7\10\11\12\13\14\15\16\17\20"

/*
 * An advertisement that lists one service and states a name of name_bytes bytes;
 * strings holds the service's identifier and the name, and values gets the
 * request's.
 */
static smlm_sample_need_t
advertisement(const char *strings, uint32_t name_bytes,
    int64_t values[static SMLM_KINDS_PARAMETERS_Bluetooth_advertisement])
{
	smlm_sample_need_t need = { .field = "advertisement",
	    .asked = "BLUETOOTH", .values = values, .end = 1,
	    .value_count = SMLM_KINDS_PARAMETERS_Bluetooth_advertisement,
	    .strings = (const uint8_t *)strings,
	    .strings_bytes = 16 + name_bytes };

	values[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_bytes] = 5;
	values[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_key] =
	    SMLM_SAMPLE_STRING(0);
	values[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_listed] =
	    SMLM_SAMPLE_STRING(16);
	values[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_name] =
	    SMLM_SAMPLE_STRING(name_bytes);
	return (need);
}

/* Lays out the image whose process has the count needs, each of its kind. */
static size_t
lay_image(smlm_sample_need_t *needs, const uint32_t *kinds, uint32_t count)
{
	/* One function at 0, of the last slot 15. */
	static const uint8_t table[] = { 0, 0, 0, 15 };
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1), .needs = count };
	smlm_asm_t code = { .size = 0 };
	size_t size;

	for (uint32_t i = 0; i < count; i++)
		memcpy(needs[i].kind, smlm_kinds_table[kinds[i]].identification,
		    sizeof(needs[i].kind));
	smlm_op_ret(&code, 0, 0);
	size = smlm_sample_devices_app(code.bytes, smlm_asm_finish(&code),
	    table, sizeof(table), &class, 1, needs, image);
	if (size == 0)
		abort();
	return (size);
}

static void
test_image(smlm_unit_t *unit)
{
	static const uint32_t pin[] = { SMLM_KINDS_KIND_Pin_output };
	static const uint32_t written[] = { SMLM_KINDS_KIND_Pin_output,
	    SMLM_KINDS_KIND_Bluetooth_characteristic };
	static const uint32_t named[] = { SMLM_KINDS_KIND_Pin_output,
	    SMLM_KINDS_KIND_Bluetooth_advertisement };
	int64_t values[SMLM_KINDS_PARAMETERS_Bluetooth_advertisement];
	smlm_sample_need_t needs[] = { { .field = "led" },
	    { .field = "level" } };
	bluetooth_image_t read;

	bluetooth_image_read(&read, image, lay_image(needs, pin, 1));
	SMLM_CHECK(unit, !read.asks);
	/* A characteristic asks for the radio and states no name. */
	bluetooth_image_read(&read, image, lay_image(needs, written, 2));
	SMLM_CHECK(unit, read.asks && read.name_untrusted[0] == '\0');

	needs[1] = advertisement(SERVICE "Color lamp", 10, values);
	bluetooth_image_read(&read, image, lay_image(needs, named, 2));
	SMLM_CHECK(unit, read.asks &&
	    strcmp(read.name_untrusted, "Color lamp") == 0);
	needs[1] = advertisement(SERVICE "Color lamp", 0, values);
	bluetooth_image_read(&read, image, lay_image(needs, named, 2));
	SMLM_CHECK(unit, read.asks && read.name_untrusted[0] == '\0');

	/* The longest name, one that is longer, and too few values. */
	needs[1] = advertisement(SERVICE "0123456789012345678901234567890", 29,
	    values);
	bluetooth_image_read(&read, image, lay_image(needs, named, 2));
	SMLM_CHECK(unit, strcmp(read.name_untrusted,
	    "01234567890123456789012345678") == 0);
	needs[1] = advertisement(SERVICE "0123456789012345678901234567890", 30,
	    values);
	bluetooth_image_read(&read, image, lay_image(needs, named, 2));
	SMLM_CHECK(unit, read.asks && read.name_untrusted[0] == '\0');
	needs[1] = advertisement(SERVICE "Color lamp", 10, values);
	needs[1].value_count = 3;
	needs[1].strings_bytes = 16;
	bluetooth_image_read(&read, image, lay_image(needs, named, 2));
	SMLM_CHECK(unit, read.asks && read.name_untrusted[0] == '\0');

	bluetooth_image_read(&read, image, 0);
	SMLM_CHECK(unit, !read.asks);
}

/* The section on needs in a block of its own, so a read past it is seen. */
static void
test_changes(smlm_unit_t *unit)
{
	static const uint32_t named[] = {
	    SMLM_KINDS_KIND_Bluetooth_advertisement };
	int64_t values[SMLM_KINDS_PARAMETERS_Bluetooth_advertisement];
	smlm_sample_need_t need = advertisement(SERVICE "Color lamp", 10,
	    values);
	const size_t size = lay_image(&need, named, 1);
	smlm_container_t container;
	smlm_sections_t sections;
	bluetooth_image_t read;
	size_t asks = 0;
	uint8_t *copy;

	SMLM_CHECK_EQ(unit, smlm_container_read(image, size, &container),
	    SMLM_CONTAINER_ACCEPTED);
	sections = smlm_image_sections(&container);
	copy = malloc(sections.quotas_bytes);
	SMLM_CHECK(unit, copy != NULL);
	for (size_t at = 0; at < sections.quotas_bytes; at++) {
		for (unsigned value = 0; value <= UINT8_MAX; value++) {
			memcpy(copy, sections.quotas, sections.quotas_bytes);
			copy[at] = (uint8_t)value;
			bluetooth_needs_read(&read, copy, sections.quotas_bytes,
			    sections.class_count, sections.settings);
			SMLM_CHECK(unit, read.asks ||
			    read.name_untrusted[0] == '\0');
			asks += read.asks;
		}
	}
	SMLM_CHECK(unit, asks > sections.quotas_bytes &&
	    asks < sections.quotas_bytes * 256);
	free(copy);
	for (size_t cut = 0; cut < sections.quotas_bytes; cut++) {
		copy = malloc(cut + 1);
		SMLM_CHECK(unit, copy != NULL);
		memcpy(copy, sections.quotas, cut);
		bluetooth_needs_read(&read, copy, cut, sections.class_count,
		    sections.settings);
		SMLM_CHECK(unit, !read.asks);
		free(copy);
	}
}

/* Whether the words for a radio in that state are these. */
static bool
says(const char *name, smlm_slot_radio_t radio, bool ended, const char *text)
{
	bluetooth_image_t asked = { .asks = true };
	FILE *const f = tmpfile();

	if (f == NULL)
		return (false);
	snprintf(asked.name_untrusted, sizeof(asked.name_untrusted), "%s",
	    name);
	bluetooth_say(f, &asked, &radio, ended);
	memset(words, 0, sizeof(words));
	rewind(f);
	(void)fread(words, 1, sizeof(words) - 1, f);
	fclose(f);
	if (strcmp(words, text) == 0)
		return (true);
	fprintf(stderr, "said: %s", words);
	return (false);
}

static void
test_words(smlm_unit_t *unit)
{
	const smlm_slot_radio_t advertises = {
	    .state = SMLM_SLOT_LINE_KIND_STARTED, .name_end = 0xA2F,
	    .link = SMLM_SLOT_LINE_KIND_ADVERTISES };
	smlm_slot_radio_t radio = advertises;

	SMLM_CHECK(unit, says("K\xc3\xbc" "che\x1b[2J", advertises, false,
	    "A phone finds the board as \"K\\xc3\\xbcche\\x1b[2J\".\n"));
	SMLM_CHECK(unit, says("", advertises, false,
	    "A phone finds the board as \"SMLMicro-0A2F\".\n"));
	SMLM_CHECK(unit, says("Lamp", advertises, true,
	    "A phone still finds the board as \"Lamp\", and what it writes "
	    "reaches no program.\n"));
	radio.link = SMLM_SLOT_LINE_KIND_CONNECTED;
	radio.outstanding = true;
	SMLM_CHECK(unit, bluetooth_is_settled(&radio));
	SMLM_CHECK(unit, says("Lamp", radio, false,
	    "A phone is connected to the board, whose name is \"Lamp\".\n"));
	SMLM_CHECK(unit, says("Lamp", radio, true,
	    "A phone is still connected to the board, whose name is \"Lamp\", "
	    "and what it writes reaches no program.\nThe radio has not yet "
	    "taken the last change of what the board advertises.\n"));
	radio.link = 0;
	SMLM_CHECK(unit, !bluetooth_is_settled(&radio));
	SMLM_CHECK(unit, says("Lamp", radio, false,
	    "The board's radio started, but the board does not advertise, so no "
	    "phone finds it. Unplug it, plug it in and run this again.\n"));
	radio = (smlm_slot_radio_t){ .state = SMLM_SLOT_LINE_KIND_SILENT };
	SMLM_CHECK(unit, !bluetooth_is_settled(&radio));
	SMLM_CHECK(unit, says("Lamp", radio, false,
	    "The board's radio did not start, so no phone finds the board. The "
	    "board gives no reason. Unplug it, plug it in and run this "
	    "again.\n"));
	radio = (smlm_slot_radio_t){ .state = 0 };
	SMLM_CHECK(unit, !bluetooth_is_settled(&radio));
	SMLM_CHECK(unit, says("Lamp", radio, false,
	    "The board has not said what became of its radio.\n"));
}

static const smlm_unit_case_t	cases[] = {
	SMLM_UNIT_CASE(test_image),
	SMLM_UNIT_CASE(test_changes),
	SMLM_UNIT_CASE(test_words),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
