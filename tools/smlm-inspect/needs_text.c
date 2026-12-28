/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The needs of an image as text: see needs_text.h. */

#include "needs_text.h"

#include <inttypes.h>

#include "load.h"
#include "section_file.h"
#include "smlm_image.h"

/* What is left of the section, or of a part of it. */
typedef struct rest {
	const uint8_t	*at;
	size_t		 left;
} rest_t;

/* The unsigned field of an entry, by the constants of its layout. */
#define	FIELD(entry, field)						\
	smlm_load_le((entry) + SMLM_IMAGE_##field##_OFFSET,		\
	    SMLM_IMAGE_##field##_SIZE)

static bool	 one_need(const uint8_t *entry, rest_t *names,
    rest_t *requests, uint32_t *name_end, uint32_t *request_end, FILE *out);
static void	 put_hex(FILE *out, const uint8_t *bytes, size_t size);
static void	 put_name(FILE *out, const uint8_t *bytes, size_t size);
static bool	 request_text(const uint8_t *bytes, size_t size, FILE *out);
static bool	 strings_whole(const uint8_t *values, uint32_t count,
    size_t left);
static const uint8_t *take(rest_t *rest, uint64_t size);

/* The next size bytes of what is left, or NULL where fewer are. */
static const uint8_t *
take(rest_t *rest, uint64_t size)
{
	const uint8_t *taken = rest->at;

	if (rest->left < size)
		return (NULL);
	if (size > 0)
		rest->at += size;
	rest->left -= (size_t)size;
	return (taken);
}

static void
put_hex(FILE *out, const uint8_t *bytes, size_t size)
{
	for (size_t i = 0; i < size; i++)
		fprintf(out, "%02x", bytes[i]);
}

/*
 * A name of the image in quotes, through the tools' funnel: a zero byte as that
 * shows one, and a quote as another byte, so a name ends where its quotes do.
 */
static void
put_name(FILE *out, const uint8_t *bytes, size_t size)
{
	char byte[2] = { '\0', '\0' };

	fputc('"', out);
	for (size_t i = 0; i < size; i++) {
		byte[0] = (char)bytes[i];
		if (byte[0] == '\0' || byte[0] == '"')
			fprintf(out, "\\x%02x", bytes[i]);
		else
			put_untrusted(out, (untrusted_text_t){ byte });
	}
	fputc('"', out);
}

/* Whether the strings among the values have the left bytes between them. */
static bool
strings_whole(const uint8_t *values, uint32_t count, size_t left)
{
	const uint8_t *value;

	for (uint32_t i = 0; i < count; i++) {
		value = values + (size_t)i * SMLM_IMAGE_REQUEST_VALUE_SIZE;
		if (FIELD(value, REQUEST_VALUE_HIGH) != SMLM_IMAGE_STRING_VALUE)
			continue;
		if (FIELD(value, REQUEST_VALUE_LOW) > left)
			return (false);
		left -= FIELD(value, REQUEST_VALUE_LOW);
	}
	return (left == 0);
}

/*
 * The request of size bytes: its header, its values, its name and the bytes of
 * the values that are strings, in this order, and nothing behind them.
 */
static bool
request_text(const uint8_t *bytes, size_t size, FILE *out)
{
	rest_t rest = { .at = bytes, .left = size };
	const uint8_t *head, *name, *string, *value, *values;
	uint32_t count, high, low, name_bytes;

	head = take(&rest, SMLM_IMAGE_DEVICE_REQUEST_SIZE);
	if (head == NULL)
		return (false);
	count = FIELD(head, DEVICE_REQUEST_VALUE_COUNT);
	name_bytes = FIELD(head, DEVICE_REQUEST_NAME_BYTES);
	values = take(&rest, (uint64_t)count * SMLM_IMAGE_REQUEST_VALUE_SIZE);
	if (values == NULL)
		return (false);
	name = take(&rest, name_bytes);
	if (name == NULL || !strings_whole(values, count, rest.left))
		return (false);
	if (out == NULL)
		return (true);
	fputs("  asks ", out);
	put_name(out, name, name_bytes);
	fprintf(out, ", end policy %" PRIu32 "\n",
	    FIELD(head, DEVICE_REQUEST_END_POLICY));
	for (uint32_t i = 0; i < count; i++) {
		value = values + (size_t)i * SMLM_IMAGE_REQUEST_VALUE_SIZE;
		low = FIELD(value, REQUEST_VALUE_LOW);
		high = FIELD(value, REQUEST_VALUE_HIGH);
		fprintf(out, "  value %" PRIu32 ": ", i);
		if (high != SMLM_IMAGE_STRING_VALUE) {
			fprintf(out, "%" PRId64 "\n",
			    (int64_t)((uint64_t)high << 32 | low));
			continue;
		}
		string = take(&rest, low);
		fprintf(out, "%" PRIu32 " bytes%s", low, low == 0 ? "" : " ");
		put_hex(out, string, low);
		fputc('\n', out);
	}
	return (true);
}

/*
 * The need of an entry, whose name and request start where those of the need
 * before it ended.
 */
static bool
one_need(const uint8_t *entry, rest_t *names, rest_t *requests,
    uint32_t *name_end, uint32_t *request_end, FILE *out)
{
	const uint32_t names_to = FIELD(entry, PROCESS_NEED_NAME_END);
	const uint32_t requests_to = FIELD(entry, PROCESS_NEED_REQUEST_END);
	const uint8_t *name, *request;
	size_t name_bytes, request_bytes;

	if (names_to < *name_end || requests_to < *request_end)
		return (false);
	name_bytes = names_to - *name_end;
	request_bytes = requests_to - *request_end;
	name = take(names, name_bytes);
	request = take(requests, request_bytes);
	if (name == NULL || request == NULL)
		return (false);
	*name_end = names_to;
	*request_end = requests_to;
	if (out != NULL) {
		put_name(out, name, name_bytes);
		fputs(", kind ", out);
		put_hex(out, entry + SMLM_IMAGE_PROCESS_NEED_KIND_OFFSET,
		    SMLM_IMAGE_PROCESS_NEED_KIND_SIZE);
		fputc('\n', out);
	}
	return (request_bytes == 0 ||
	    request_text(request, request_bytes, out));
}

bool
needs_text(const needs_section_t *section, FILE *out, const char **what)
{
	rest_t rest = { .at = section->bytes, .left = section->size };
	rest_t names, requests;
	const uint8_t *classes, *counted, *entries, *quota, *text;
	uint32_t class_index = 0, name_end = 0, request_end = 0;
	uint32_t in_class = 0, names_bytes, settings = 0;
	uint64_t class_needs = 0, count;

	*what = "the figures of the app and the tables of its classes";
	quota = take(&rest, SMLM_IMAGE_APP_QUOTA_SIZE);
	if (quota == NULL)
		return (false);
	classes = take(&rest,
	    (uint64_t)section->class_count * SMLM_IMAGE_PROCESS_CLASS_SIZE);
	if (classes == NULL ||
	    take(&rest, (uint64_t)FIELD(quota, APP_QUOTA_RESTART_COUNT) *
	    SMLM_IMAGE_CLASS_RESTART_SIZE) == NULL)
		return (false);
	for (uint32_t i = 0; i < section->class_count; i++)
		class_needs += FIELD(classes +
		    (size_t)i * SMLM_IMAGE_PROCESS_CLASS_SIZE,
		    PROCESS_CLASS_NEEDS);
	if (section->speaks) {
		*what = "the text queue";
		text = take(&rest, SMLM_IMAGE_APP_TEXT_SIZE);
		if (text == NULL)
			return (false);
		if (out != NULL)
			fprintf(out, "text queue: %" PRIu32 " bytes\n",
			    FIELD(text, APP_TEXT_RING_BYTES));
	}
	if (section->settings) {
		*what = "the count of the settings";
		counted = take(&rest, SMLM_IMAGE_APP_SETTINGS_SIZE);
		if (counted == NULL)
			return (false);
		settings = FIELD(counted, APP_SETTINGS_COUNT);
	}
	count = class_needs + settings;
	*what = "the table of needs";
	entries = take(&rest, count * SMLM_IMAGE_PROCESS_NEED_SIZE);
	if (entries == NULL)
		return (false);
	*what = "the names of the needs";
	names_bytes = count == 0 ? 0 : FIELD(entries +
	    (size_t)(count - 1) * SMLM_IMAGE_PROCESS_NEED_SIZE,
	    PROCESS_NEED_NAME_END);
	names = (rest_t){ .at = rest.at, .left = names_bytes };
	if (take(&rest, names_bytes) == NULL)
		return (false);
	requests = rest;
	if (out != NULL && count > 0)
		fprintf(out, "needs: %" PRIu64 "\n", count);
	*what = "a need, its name or its request";
	for (uint64_t i = 0; i < count; i++) {
		if (out != NULL)
			fprintf(out, "need %" PRIu64 ": ", i);
		if (i >= class_needs) {
			if (out != NULL)
				fputs("setting ", out);
		} else {
			/* The class of the need: one before it may have none. */
			while (in_class == FIELD(classes + (size_t)class_index *
			    SMLM_IMAGE_PROCESS_CLASS_SIZE,
			    PROCESS_CLASS_NEEDS)) {
				class_index++;
				in_class = 0;
			}
			in_class++;
			if (out != NULL)
				fprintf(out, "class %" PRIu32 " ", class_index);
		}
		if (!one_need(entries +
		    (size_t)i * SMLM_IMAGE_PROCESS_NEED_SIZE, &names,
		    &requests, &name_end, &request_end, out))
			return (false);
	}
	*what = "the end of the section";
	return (requests.left == 0);
}
