/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Messages between boards (ports/bluetooth/messages.h): the data of spec/bluetooth both
 * ways, repeats, the room for what waits, the moments of a message's starts, and the
 * fuzz target with its committed findings (fuzz_radio_message.h).
 */

#include <dirent.h>
#include <stdio.h>
#include <string.h>

#include "fuzz_radio_message.h"
#include "smlm_radio_message_vectors.h"
#include "unit.h"

#define	COUNT_OF(a)	(sizeof(a) / sizeof((a)[0]))

enum { GROUP = 7 };

static uint32_t
lay_text(uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES], uint32_t number, uint8_t group)
{
	const smlm_message_t message = {
		.header = { .number = number, .form = SMLM_BLUETOOTH_MESSAGE_FORM_TEXT,
		    .group = group, .parts = 1, .content_bytes = 1 },
		.content = { (uint8_t)number },
	};

	return (smlm_message_lay(&message, data));
}

static smlm_message_fate_t
hear(smlm_messages_heard_t *heard, uint32_t number)
{
	uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];

	return (smlm_messages_hear(heard, GROUP, data, lay_text(data, number, GROUP)));
}

/* Copies the oldest message that waits and drops it, or answers false. */
static bool
take(smlm_messages_heard_t *heard, smlm_message_t *message)
{
	const smlm_message_t *oldest = smlm_messages_oldest_heard(heard);

	if (oldest == NULL)
		return (false);
	*message = *oldest;
	smlm_messages_drop_heard(heard);
	return (true);
}

static void
test_data_both_ways(smlm_unit_t *unit)
{
	for (size_t i = 0; i < COUNT_OF(smlm_radio_message_vectors); i++) {
		const smlm_radio_message_vector_t *v = &smlm_radio_message_vectors[i];
		const smlm_message_header_t *want = &v->message.header;
		smlm_message_header_t got = { 0 };
		uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];

		SMLM_CHECK_EQ(unit, smlm_message_read(v->data, v->bytes, &got),
		    v->is_message);
		if (!v->is_message)
			continue;
		SMLM_CHECK_EQ(unit, got.number, want->number);
		SMLM_CHECK_EQ(unit, got.form, want->form);
		SMLM_CHECK_EQ(unit, got.group, want->group);
		SMLM_CHECK_EQ(unit, got.part, want->part);
		SMLM_CHECK_EQ(unit, got.parts, want->parts);
		SMLM_CHECK_EQ(unit, got.content_bytes, want->content_bytes);
		SMLM_CHECK_EQ(unit, smlm_message_lay(&v->message, data), v->bytes);
		SMLM_CHECK_EQ(unit, memcmp(data, v->data, v->bytes), 0);
	}
}

/*
 * A message of each form, and of each code that is none, cut or stretched to each length,
 * with each first byte, is one only whole and with as many bytes as the form has.
 */
static void
test_each_length(smlm_unit_t *unit)
{
	static const struct {
		uint32_t	least, most;
	} forms[] = { { 1, 0 }, { 0, 124 }, { 4, 4 }, { 4, 36 }, { 0, 124 },
	    { 1, 0 } };
	uint8_t data[UINT8_MAX + 1] = { 0 };
	const uint32_t whole = lay_text(data, 1, GROUP);
	smlm_message_header_t header;

	SMLM_CHECK_EQ(unit, COUNT_OF(forms), SMLM_BLUETOOTH_MESSAGE_FORM_COUNT + 2);
	for (uint32_t form = 0; form < COUNT_OF(forms); form++) {
		data[SMLM_BLUETOOTH_MESSAGE_HEADER_AT] = (uint8_t)form;
		for (uint32_t bytes = 0; bytes < sizeof(data); bytes++) {
			const bool fits = bytes >= SMLM_BLUETOOTH_MESSAGE_CONTENT_AT +
			    forms[form].least &&
			    bytes <= SMLM_BLUETOOTH_MESSAGE_CONTENT_AT + forms[form].most;

			for (uint32_t first = 0; first <= UINT8_MAX; first++) {
				data[0] = (uint8_t)first;
				SMLM_CHECK_EQ(unit, smlm_message_read(data, bytes, &header),
				    fits && first == bytes - 1);
			}
		}
	}
	SMLM_CHECK_EQ(unit, whole, SMLM_BLUETOOTH_MESSAGE_CONTENT_AT + 1);
}

static void
test_repeat(smlm_unit_t *unit)
{
	smlm_messages_heard_t heard = { 0 };
	smlm_message_t message;

	SMLM_CHECK_EQ(unit, hear(&heard, 5), SMLM_MESSAGE_NEW);
	for (uint32_t i = 1; i < SMLM_BLUETOOTH_MESSAGE_TIMES; i++)
		SMLM_CHECK_EQ(unit, hear(&heard, 5), SMLM_MESSAGE_REPEAT);
	SMLM_CHECK(unit, take(&heard, &message));
	SMLM_CHECK_EQ(unit, message.header.number, 5);
	SMLM_CHECK_EQ(unit, message.content[0], 5);
	SMLM_CHECK(unit, !take(&heard, &message));
	SMLM_CHECK_EQ(unit, hear(&heard, 5), SMLM_MESSAGE_REPEAT);
}

/* A number is known until as many others have come, and none is before any has. */
static void
test_remembered(smlm_unit_t *unit)
{
	smlm_messages_heard_t heard = { 0 };
	smlm_message_t message;

	SMLM_CHECK_EQ(unit, hear(&heard, 0), SMLM_MESSAGE_NEW);
	for (uint32_t number = 1; number < SMLM_BLUETOOTH_MESSAGES_REMEMBERED; number++) {
		SMLM_CHECK(unit, take(&heard, &message));
		SMLM_CHECK_EQ(unit, hear(&heard, number), SMLM_MESSAGE_NEW);
	}
	SMLM_CHECK(unit, take(&heard, &message));
	SMLM_CHECK_EQ(unit, hear(&heard, 0), SMLM_MESSAGE_REPEAT);
	SMLM_CHECK_EQ(unit, hear(&heard, 1000), SMLM_MESSAGE_NEW);
	SMLM_CHECK_EQ(unit, hear(&heard, 1), SMLM_MESSAGE_REPEAT);
	SMLM_CHECK_EQ(unit, hear(&heard, 0), SMLM_MESSAGE_NEW);
}

/* A message that finds no room is lost, and its repeat is heard once there is some. */
static void
test_no_room(smlm_unit_t *unit)
{
	smlm_messages_heard_t heard = { 0 };
	smlm_message_t message;

	for (uint32_t number = 0; number < SMLM_BLUETOOTH_MESSAGES_IN; number++)
		SMLM_CHECK_EQ(unit, hear(&heard, number), SMLM_MESSAGE_NEW);
	SMLM_CHECK_EQ(unit, hear(&heard, 99), SMLM_MESSAGE_NO_ROOM);
	SMLM_CHECK_EQ(unit, hear(&heard, 3), SMLM_MESSAGE_REPEAT);
	SMLM_CHECK(unit, take(&heard, &message));
	SMLM_CHECK_EQ(unit, message.header.number, 0);
	SMLM_CHECK_EQ(unit, hear(&heard, 99), SMLM_MESSAGE_NEW);
	for (uint32_t number = 1; number < SMLM_BLUETOOTH_MESSAGES_IN; number++) {
		SMLM_CHECK(unit, take(&heard, &message));
		SMLM_CHECK_EQ(unit, message.header.number, number);
	}
	SMLM_CHECK(unit, take(&heard, &message));
	SMLM_CHECK_EQ(unit, message.header.number, 99);
}

/* Another group's takes no room, and its number is not noted. */
static void
test_other_group(smlm_unit_t *unit)
{
	smlm_messages_heard_t heard = { 0 };
	uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];
	const uint32_t bytes = lay_text(data, 5, GROUP + 1);

	SMLM_CHECK_EQ(unit, smlm_messages_hear(&heard, GROUP, data, bytes),
	    SMLM_MESSAGE_OTHER_GROUP);
	SMLM_CHECK_EQ(unit, heard.count, 0);
	SMLM_CHECK_EQ(unit, hear(&heard, 5), SMLM_MESSAGE_NEW);
}

/* Each start is in its own part of the spread, whatever chance says. */
static void
test_moments(smlm_unit_t *unit)
{
	static const uint32_t chances[] = { 0, 1, 32, 33, 1000, UINT32_MAX };
	const uint32_t part = SMLM_BLUETOOTH_MESSAGE_SPREAD_MS /
	    SMLM_BLUETOOTH_MESSAGE_TIMES;
	bool differs = false;

	for (uint32_t start = 0; start < SMLM_BLUETOOTH_MESSAGE_TIMES; start++) {
		for (size_t i = 0; i < COUNT_OF(chances); i++) {
			const uint32_t at = smlm_message_moment(start, chances[i]);

			SMLM_CHECK(unit, at >= start * part && at < (start + 1) * part);
			differs |= at != start * part;
		}
	}
	SMLM_CHECK(unit, differs);
}

/* What the fuzz target starts from keeps its promises, each byte of it changed. */
static void
test_vectors_fuzz(smlm_unit_t *unit)
{
	(void)unit;
	for (size_t i = 0; i < COUNT_OF(smlm_radio_message_vectors); i++) {
		const smlm_radio_message_vector_t *v = &smlm_radio_message_vectors[i];
		uint8_t input[sizeof(v->data) + 2] = { (uint8_t)v->bytes };

		for (uint32_t at = 0; at < v->bytes; at++) {
			memcpy(&input[1], v->data, v->bytes);
			input[1 + at] ^= 1;
			smlm_fuzz_radio_message(input, v->bytes + 2);
		}
	}
}

/* Every committed finding of the fuzz target replays without an abort. */
static void
test_findings_replay(smlm_unit_t *unit)
{
	static uint8_t input[1u << 12];
	struct dirent *entry;
	DIR *dir = opendir(SMLM_FUZZ_RADIO_MESSAGE_FINDINGS);

	SMLM_CHECK(unit, dir != NULL);
	while ((entry = readdir(dir)) != NULL) {
		char path[1024];
		FILE *file;
		size_t size;
		int n;

		if (entry->d_name[0] == '.' || strcmp(entry->d_name, "README.md") == 0)
			continue;
		n = snprintf(path, sizeof(path), "%s/%s", SMLM_FUZZ_RADIO_MESSAGE_FINDINGS,
		    entry->d_name);
		if (n < 0 || (size_t)n >= sizeof(path) ||
		    (file = fopen(path, "rb")) == NULL) {
			smlm_unit_fail(unit, __FILE__, __LINE__, entry->d_name);
			continue;
		}
		size = fread(input, 1, sizeof(input), file);
		fclose(file);
		/* One that fills the room may have been cut. */
		if (size == sizeof(input))
			smlm_unit_fail(unit, __FILE__, __LINE__, entry->d_name);
		smlm_fuzz_radio_message(input, size);
	}
	closedir(dir);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_data_both_ways),
	SMLM_UNIT_CASE(test_each_length),
	SMLM_UNIT_CASE(test_repeat),
	SMLM_UNIT_CASE(test_remembered),
	SMLM_UNIT_CASE(test_no_room),
	SMLM_UNIT_CASE(test_other_group),
	SMLM_UNIT_CASE(test_moments),
	SMLM_UNIT_CASE(test_vectors_fuzz),
	SMLM_UNIT_CASE(test_findings_replay),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT_OF(cases), argc, argv));
}
