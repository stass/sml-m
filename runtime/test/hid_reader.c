/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "hid_reader.h"

/* The types of an item, the two bits above its size (6.2.2.2). */
enum { MAIN, GLOBAL, LOCAL };

/* The tags, the upper four bits (6.2.2.4, 6.2.2.7 and 6.2.2.8). */
enum { INPUT = 8, OUTPUT = 9, COLLECTION = 10, FEATURE = 11, END_COLLECTION = 12 };
enum {
	USAGE_PAGE = 0,
	LOGICAL_MINIMUM = 1,
	LOGICAL_MAXIMUM = 2,
	REPORT_SIZE = 7,
	REPORT_ID = 8,
	REPORT_COUNT = 9
};
enum { USAGE = 0, USAGE_MINIMUM = 1, USAGE_MAXIMUM = 2 };

/* The bits of an input's data (6.2.2.5). */
enum { CONSTANT = 1, VARIABLE = 2, RELATIVE = 4 };

enum { COLLECTION_APPLICATION = 1, DEPTH = 8, USAGES = 32 };

typedef struct reader {
	hid_description_t *out;

	/* The global values, which stand from item to item, and those set so far. */
	uint32_t	page;
	int32_t		least;
	int32_t		most;
	uint32_t	size;
	uint32_t	number;
	uint32_t	controls;
	uint32_t	set;		/* a bit for each tag */

	/* The local ones, which the next main item uses up. */
	uint32_t	usages[USAGES];
	uint32_t	usage_count;
	uint32_t	first;
	uint32_t	last;
	bool		has_first;
	bool		has_last;

	/* The collections that are open, the outermost first. */
	uint32_t	collections[DEPTH];
	uint32_t	types[DEPTH];
	uint32_t	depth;
	uint32_t	owners[HID_REPORTS];	/* the application of a report */
} reader_t;

static bool
is_set(const reader_t *reader, uint32_t tag)
{
	return ((reader->set & 1u << tag) != 0);
}

static void
forget_locals(reader_t *reader)
{
	reader->usage_count = 0;
	reader->has_first = false;
	reader->has_last = false;
}

/* A usage without its page is of the page that stands at the main item. */
static uint32_t
whole_usage(const reader_t *reader, uint32_t usage)
{
	return (reader->page << 16 | usage);
}

static const char *
read_global(reader_t *reader, uint32_t tag, uint32_t value, int32_t signed_value)
{
	switch (tag) {
	case USAGE_PAGE:
		if (value == 0 || value > 0xffff)
			return ("a usage page that there is not");
		reader->page = value;
		break;
	case LOGICAL_MINIMUM:
		reader->least = signed_value;
		break;
	case LOGICAL_MAXIMUM:
		reader->most = signed_value;
		break;
	case REPORT_SIZE:
		reader->size = value;
		break;
	case REPORT_ID:
		if (value == 0)
			return ("the report number 0, which is reserved");
		if (value >= HID_REPORTS)
			return ("a report number past this reader's");
		if (reader->out->count != 0 && !is_set(reader, REPORT_ID))
			return ("a report number behind the first field");
		reader->number = value;
		break;
	case REPORT_COUNT:
		reader->controls = value;
		break;
	default:
		return ("a global item that this reader does not know");
	}
	reader->set |= 1u << tag;
	return (NULL);
}

static const char *
read_local(reader_t *reader, uint32_t tag, uint32_t value, uint32_t bytes)
{
	if (bytes > 2)
		return ("a usage with a page of its own");
	switch (tag) {
	case USAGE:
		if (reader->usage_count == USAGES)
			return ("more usages than this reader keeps");
		reader->usages[reader->usage_count++] = value;
		return (NULL);
	case USAGE_MINIMUM:
		if (reader->has_first)
			return ("two ranges of usages for one item");
		reader->first = value;
		reader->has_first = true;
		return (NULL);
	case USAGE_MAXIMUM:
		if (reader->has_last)
			return ("two ranges of usages for one item");
		reader->last = value;
		reader->has_last = true;
		return (NULL);
	default:
		return ("a local item that this reader does not know");
	}
}

/* The values of a field, as whole numbers of its width, or as signed ones where the
   least is negative. */
static bool
fits(const reader_t *reader)
{
	const int64_t values = (int64_t)1 << reader->size;

	if (reader->least > reader->most)
		return (false);
	if (reader->least < 0)
		return (reader->least >= -(values / 2) &&
		    reader->most < values / 2);
	return (reader->most < values);
}

static const char *
add_field(reader_t *reader, hid_sort_t sort, uint32_t bits, uint32_t usage,
    uint32_t last)
{
	hid_description_t *out = reader->out;
	uint32_t *at = &out->report_bits[reader->number];

	if (out->count == HID_FIELDS)
		return ("more fields than this reader keeps");
	/* A field lies in at most four bytes (8.4). */
	if (bits == 0 || bits > 32 || *at % 8 + bits > 32)
		return ("a field over more than four bytes");
	out->fields[out->count++] = (hid_field_t){
		.report = reader->number,
		.application = reader->collections[0],
		.inner = reader->collections[reader->depth - 1],
		.inner_type = reader->types[reader->depth - 1],
		.sort = sort,
		.bit = *at,
		.bits = bits,
		.least = sort == HID_FILL ? 0 : reader->least,
		.most = sort == HID_FILL ? 0 : reader->most,
		.usage = usage,
		.last = last,
	};
	*at += bits;
	return (NULL);
}

static const char *
read_input(reader_t *reader, uint32_t data)
{
	const bool range = reader->has_first;
	const char *wrong = NULL;
	hid_sort_t sort = HID_ONE_OF;

	if (reader->depth == 0)
		return ("a field outside every collection");
	if (!is_set(reader, REPORT_ID) || !is_set(reader, REPORT_SIZE) ||
	    !is_set(reader, REPORT_COUNT))
		return ("a field without a number, a size or a count");
	if (reader->owners[reader->number] != 0 &&
	    reader->owners[reader->number] != reader->collections[0])
		return ("a report in two applications");
	reader->owners[reader->number] = reader->collections[0];
	if ((data & ~(uint32_t)(CONSTANT | VARIABLE | RELATIVE)) != 0)
		return ("an input of a sort that this reader does not know");
	if (reader->controls == 0 || reader->controls > 32 || reader->size > 32)
		return ("an input of no size, or of too great a one");
	if (range != reader->has_last)
		return ("half a range of usages");

	/* Fields that fill have no usage (6.2.2.9). */
	if (data & CONSTANT) {
		if (range || reader->usage_count != 0)
			return ("a usage for bits that only fill");
		return (add_field(reader, HID_FILL,
		    reader->size * reader->controls, 0, 0));
	}
	if (!is_set(reader, USAGE_PAGE) || !is_set(reader, LOGICAL_MINIMUM) ||
	    !is_set(reader, LOGICAL_MAXIMUM))
		return ("a field without a page or without its limits");
	if (!fits(reader))
		return ("limits that the field cannot hold");
	if (range && (reader->usage_count != 0 || reader->first > reader->last))
		return ("a range of usages that is none");

	if ((data & VARIABLE) == 0) {
		if (data & RELATIVE)
			return ("a number of a control that is a change");
		/* The numbers are those of the usages, one for each value. */
		if (!range || reader->last - reader->first !=
		    (uint32_t)(reader->most - reader->least))
			return ("a number of a control without its usages");
		for (uint32_t i = 0; wrong == NULL && i < reader->controls; i++)
			wrong = add_field(reader, sort, reader->size,
			    whole_usage(reader, reader->first),
			    whole_usage(reader, reader->last));
		return (wrong);
	}
	if (reader->controls != (range ? reader->last - reader->first + 1 :
	    reader->usage_count))
		return ("another number of usages than of controls");
	sort = data & RELATIVE ? HID_CHANGE : HID_STATE;
	for (uint32_t i = 0; wrong == NULL && i < reader->controls; i++) {
		const uint32_t usage = whole_usage(reader,
		    range ? reader->first + i : reader->usages[i]);

		wrong = add_field(reader, sort, reader->size, usage, usage);
	}
	return (wrong);
}

static const char *
read_main(reader_t *reader, uint32_t tag, uint32_t data, uint32_t bytes)
{
	const char *wrong = NULL;

	switch (tag) {
	case INPUT:
		wrong = read_input(reader, data);
		break;
	case COLLECTION:
		if (reader->usage_count != 1 || reader->has_first ||
		    reader->has_last || !is_set(reader, USAGE_PAGE))
			return ("a collection without its one usage");
		if (reader->depth == DEPTH)
			return ("collections deeper than this reader's");
		/* The outermost collection is an application (8.4). */
		if ((reader->depth == 0) != (data == COLLECTION_APPLICATION))
			return ("an application in the wrong place");
		reader->collections[reader->depth] = whole_usage(reader,
		    reader->usages[0]);
		reader->types[reader->depth++] = data;
		break;
	case END_COLLECTION:
		if (reader->depth == 0 || bytes != 0)
			return ("the end of no collection");
		reader->depth--;
		break;
	case OUTPUT:
	case FEATURE:
		return ("a report from the computer");
	default:
		return ("a main item that there is not");
	}
	forget_locals(reader);
	return (wrong);
}

/* The item's data as it stands, least byte first, and with its sign. */
static uint32_t
item_data(const uint8_t *bytes, uint32_t count, int32_t *signed_value)
{
	uint32_t value = 0;

	for (uint32_t i = 0; i < count; i++)
		value |= (uint32_t)bytes[i] << 8 * i;
	*signed_value = count == 1 ? (int8_t)value :
	    count == 2 ? (int16_t)value : (int32_t)value;
	return (value);
}

const char *
hid_read(const uint8_t *bytes, uint32_t count, hid_description_t *description)
{
	reader_t reader = { .out = description };

	*description = (hid_description_t){ 0 };
	for (uint32_t at = 0; at < count; ) {
		const uint32_t prefix = bytes[at++];
		const uint32_t size = (prefix & 3) == 3 ? 4 : prefix & 3;
		const char *wrong;
		int32_t signed_value;
		uint32_t value;

		if (prefix == 0xfe)
			return ("a long item");
		if (count - at < size)
			return ("an item that is cut short");
		value = item_data(bytes + at, size, &signed_value);
		at += size;
		switch (prefix >> 2 & 3) {
		case MAIN:
			wrong = read_main(&reader, prefix >> 4, value, size);
			break;
		case GLOBAL:
			wrong = read_global(&reader, prefix >> 4, value,
			    signed_value);
			break;
		case LOCAL:
			wrong = read_local(&reader, prefix >> 4, value, size);
			break;
		default:
			wrong = "an item of a type that is reserved";
			break;
		}
		if (wrong != NULL)
			return (wrong);
	}
	if (reader.depth != 0)
		return ("a collection without its end");
	if (reader.usage_count != 0 || reader.has_first || reader.has_last)
		return ("a usage of nothing");
	for (uint32_t i = 0; i < HID_REPORTS; i++)
		if (description->report_bits[i] % 8 != 0)
			return ("a report that ends within a byte");
	return (NULL);
}

int32_t
hid_value(const hid_field_t *field, const uint8_t *report)
{
	uint32_t value = 0;

	for (uint32_t i = 0; i < field->bits; i++) {
		const uint32_t bit = 8 + field->bit + i;

		value |= (uint32_t)(report[bit / 8] >> bit % 8 & 1) << i;
	}
	if (field->least < 0 && field->bits < 32 &&
	    (value & 1u << (field->bits - 1)) != 0)
		value |= UINT32_MAX << field->bits;
	return ((int32_t)value);
}

/* The descriptors of a configuration and the fields that are read (appendix E). */
enum {
	TYPE_CONFIGURATION = 2,
	TYPE_INTERFACE = 4,
	TYPE_ENDPOINT = 5,
	TYPE_HID = 0x21,
	TYPE_REPORT = 0x22,
	CLASS_HID = 3
};

static uint16_t
half(const uint8_t *bytes)
{
	return ((uint16_t)(bytes[0] | bytes[1] << 8));
}

const char *
usb_read(const uint8_t *bytes, uint32_t count, usb_configuration_t *configuration)
{
	usb_interface_t *interface = NULL;
	uint32_t endpoints = 0;
	uint32_t used = 0;	/* a bit for each endpoint, to the computer above */

	*configuration = (usb_configuration_t){ 0 };
	if (count < 9 || bytes[0] != 9 || bytes[1] != TYPE_CONFIGURATION)
		return ("no configuration");
	if (half(bytes + 2) != count)
		return ("another length than the configuration has");
	for (uint32_t at = 9; at < count; at += bytes[at]) {
		const uint8_t *here = bytes + at;

		if (count - at < 2 || here[0] < 2 || here[0] > count - at)
			return ("a descriptor that is cut short");
		if (here[1] == TYPE_INTERFACE) {
			if (here[0] != 9 || here[3] != 0)
				return ("an interface of another form");
			if (interface != NULL &&
			    endpoints != interface->endpoints)
				return ("another number of endpoints");
			if (configuration->count == USB_INTERFACES ||
			    here[2] != configuration->count)
				return ("an interface out of its order");
			interface = &configuration->interfaces[
			    configuration->count++];
			*interface = (usb_interface_t){
				.endpoints = here[4],
				.class = here[5],
				.subclass = here[6],
				.protocol = here[7],
			};
			endpoints = 0;
		} else if (here[1] == TYPE_ENDPOINT) {
			uint32_t bit;

			if (here[0] != 7 || interface == NULL ||
			    (here[2] & 0x70) != 0 || (here[2] & 0x0f) == 0)
				return ("an endpoint of another form");
			bit = 1u << ((here[2] & 0x0f) + (here[2] >> 7) * 16);
			if (used & bit)
				return ("an endpoint that is used twice");
			used |= bit;
			endpoints++;
			interface->address = here[2];
			interface->transfer = here[3];
			interface->packet_bytes = half(here + 4);
			interface->interval = here[6];
		} else if (here[1] == TYPE_HID && interface != NULL &&
		    interface->class == CLASS_HID) {
			/* It comes between the interface and its endpoint (7.1). */
			if (here[0] != 9 || here[5] != 1 ||
			    here[6] != TYPE_REPORT || endpoints != 0)
				return ("an HID descriptor of another form");
			interface->hid_version = half(here + 2);
			interface->country = here[4];
			interface->report_descriptor_bytes = half(here + 7);
		}
	}
	if (interface != NULL && endpoints != interface->endpoints)
		return ("another number of endpoints");
	if (bytes[4] != configuration->count)
		return ("another number of interfaces");
	return (NULL);
}
