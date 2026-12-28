/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The fuzz target of needs_text(), and an input of it; see fuzz_needs.h. */

#include "fuzz_needs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "needs_text.h"
#include "smlm_image.h"

bool
smlm_fuzz_needs(const uint8_t *data, size_t size)
{
	static FILE *sink;
	const char *first = NULL, *second = NULL;
	needs_section_t section;
	uint8_t *bytes;
	bool read;

	if (size < SMLM_FUZZ_NEEDS_HEAD)
		return (false);
	if (size > SMLM_FUZZ_NEEDS_MAX_INPUT)
		size = SMLM_FUZZ_NEEDS_MAX_INPUT;
	if (sink == NULL && (sink = fopen("/dev/null", "w")) == NULL)
		abort();
	size -= SMLM_FUZZ_NEEDS_HEAD;
	/* No section of an image is without a place, one of no bytes neither. */
	bytes = malloc(size == 0 ? 1 : size);
	if (bytes == NULL)
		return (false);
	memcpy(bytes, data + SMLM_FUZZ_NEEDS_HEAD, size);
	section = (needs_section_t){ .bytes = bytes, .size = size,
	    .class_count = data[0], .settings = (data[1] & 1) != 0,
	    .speaks = (data[1] & 2) != 0 };
	read = needs_text(&section, NULL, &first);
	if (needs_text(&section, sink, &second) != read || first != second ||
	    first == NULL)
		abort();
	free(bytes);
	return (read);
}

/* Writes the low size bytes of value at bytes, the least first. */
static void
put(uint8_t *bytes, uint64_t value, size_t size)
{
	for (size_t b = 0; b < size; b++)
		bytes[b] = (uint8_t)(value >> 8 * b);
}

size_t
smlm_fuzz_needs_sample(uint8_t input[static SMLM_FUZZ_NEEDS_MAX_INPUT])
{
	static const char names[] = "level" "na\0m\"", asked[] = "RADIO";
	static const uint8_t string[] = { 0x18, 0x0f };
	enum {
		LEVEL = 5,
		NAMES = sizeof(names) - 1,
		ASKED = sizeof(asked) - 1,
		REQUEST = SMLM_IMAGE_DEVICE_REQUEST_SIZE +
		    2 * SMLM_IMAGE_REQUEST_VALUE_SIZE + ASKED + sizeof(string),
	};
	uint8_t *at = input + SMLM_FUZZ_NEEDS_HEAD;

	memset(input, 0, SMLM_FUZZ_NEEDS_MAX_INPUT);
	input[0] = 2;
	input[1] = 1 | 2;
	at += SMLM_IMAGE_APP_QUOTA_SIZE + SMLM_IMAGE_PROCESS_CLASS_SIZE;
	at[SMLM_IMAGE_PROCESS_CLASS_NEEDS_OFFSET] = 1;
	at += SMLM_IMAGE_PROCESS_CLASS_SIZE;
	put(at + SMLM_IMAGE_APP_TEXT_RING_BYTES_OFFSET, 512,
	    SMLM_IMAGE_APP_TEXT_RING_BYTES_SIZE);
	at += SMLM_IMAGE_APP_TEXT_SIZE;
	put(at + SMLM_IMAGE_APP_SETTINGS_COUNT_OFFSET, 1,
	    SMLM_IMAGE_APP_SETTINGS_COUNT_SIZE);
	at += SMLM_IMAGE_APP_SETTINGS_SIZE;
	memset(at + SMLM_IMAGE_PROCESS_NEED_KIND_OFFSET, 0xa1,
	    SMLM_IMAGE_PROCESS_NEED_KIND_SIZE);
	put(at + SMLM_IMAGE_PROCESS_NEED_NAME_END_OFFSET, LEVEL,
	    SMLM_IMAGE_PROCESS_NEED_NAME_END_SIZE);
	put(at + SMLM_IMAGE_PROCESS_NEED_REQUEST_END_OFFSET, REQUEST,
	    SMLM_IMAGE_PROCESS_NEED_REQUEST_END_SIZE);
	at += SMLM_IMAGE_PROCESS_NEED_SIZE;
	put(at + SMLM_IMAGE_PROCESS_NEED_NAME_END_OFFSET, NAMES,
	    SMLM_IMAGE_PROCESS_NEED_NAME_END_SIZE);
	put(at + SMLM_IMAGE_PROCESS_NEED_REQUEST_END_OFFSET, REQUEST,
	    SMLM_IMAGE_PROCESS_NEED_REQUEST_END_SIZE);
	at += SMLM_IMAGE_PROCESS_NEED_SIZE;
	memcpy(at, names, NAMES);
	at += NAMES;
	put(at + SMLM_IMAGE_DEVICE_REQUEST_VALUE_COUNT_OFFSET, 2,
	    SMLM_IMAGE_DEVICE_REQUEST_VALUE_COUNT_SIZE);
	at[SMLM_IMAGE_DEVICE_REQUEST_END_POLICY_OFFSET] = 3;
	at[SMLM_IMAGE_DEVICE_REQUEST_NAME_BYTES_OFFSET] = ASKED;
	at += SMLM_IMAGE_DEVICE_REQUEST_SIZE;
	put(at, (uint64_t)-2, SMLM_IMAGE_REQUEST_VALUE_SIZE);
	at += SMLM_IMAGE_REQUEST_VALUE_SIZE;
	put(at, (uint64_t)SMLM_IMAGE_STRING_VALUE << 32 | sizeof(string),
	    SMLM_IMAGE_REQUEST_VALUE_SIZE);
	at += SMLM_IMAGE_REQUEST_VALUE_SIZE;
	memcpy(at, asked, ASKED);
	at += ASKED;
	memcpy(at, string, sizeof(string));
	return ((size_t)(at + sizeof(string) - input));
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	(void)smlm_fuzz_needs(data, size);
	return (0);
}
