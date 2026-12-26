/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The fuzz target of a board's check of its radio: fuzz_bluetooth_check.h. */

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "defs.h"
#include "fuzz_bluetooth_check.h"

/* The flags of a binding. */
enum { ADVERTISEMENT = 1, POLICY = 2, SETTING = 4, NEXT_APP = 8 };

static const smlm_device_t entries[] = {
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Bluetooth_characteristic] },
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Bluetooth_advertisement] }
};

typedef struct {
	smlm_unit_binding_t	at[SMLM_FUZZ_BLUETOOTH_BINDINGS];
	int64_t			values[SMLM_FUZZ_BLUETOOTH_BINDINGS]
				    [SMLM_STATED_VALUES];
	uint8_t			*strings[SMLM_FUZZ_BLUETOOTH_BINDINGS];
	uint32_t		count;
	uint32_t		reads;
} board_t;

/* What is left of an input; behind its end lie zeros. */
typedef struct {
	const uint8_t	*bytes;
	size_t		 left;
} input_t;

static uint8_t
next(input_t *in)
{
	if (in->left == 0)
		return (0);
	in->left--;
	return (*in->bytes++);
}

static void
read_binding(input_t *in, board_t *board)
{
	const uint8_t flags = next(in);
	const smlm_device_t *entry = &entries[(flags & ADVERTISEMENT) != 0];
	const smlm_kind_t *kind = entry->kind;
	const uint32_t index = board->count++;
	int64_t *values = board->values[index];
	uint8_t strings[SMLM_STATED_BYTES], *kept;
	uint32_t app = 0;
	size_t bytes = 0;

	for (uint32_t i = 0; i < kind->parameter_count; i++) {
		const smlm_parameter_t *p = &kind->parameters[i];

		values[i] = p->least + next(in) % (p->greatest - p->least + 1);
		for (int64_t j = 0; p->sort == SMLM_SORT_STRING &&
		    j < values[i]; j++)
			strings[bytes++] = next(in);
	}
	kept = malloc(bytes != 0 ? bytes : 1);
	if (kept == NULL)
		abort();
	memcpy(kept, strings, bytes);
	board->strings[index] = kept;
	if (index > 0)
		app = board->at[index - 1].app + ((flags & NEXT_APP) != 0);
	board->at[index] = (smlm_unit_binding_t){ .entry = entry,
	    .parameters = values, .strings = kept, .end = 1, .app = app,
	    .policy = (flags & POLICY) != 0,
	    /* A kind that admits no setting has none. */
	    .setting = kind->setting != 0 && (flags & SETTING) != 0 };
}

static void
binding_at(const void *of, uint32_t index, smlm_unit_binding_t *out)
{
	board_t *board = (board_t *)(uintptr_t)of;

	if (index >= board->count)
		abort();
	board->reads++;
	*out = board->at[index];
}

/* ------------------------------------------- what was admitted, once more */

/* The number of a short identifier, or -1. */
static int32_t
number_of(const uint8_t *identifier)
{
	static const uint8_t rest[] = { 0x00, 0x00, 0x10, 0x00, 0x80, 0x00, 0x00,
	    0x80, 0x5f, 0x9b, 0x34, 0xfb };

	if (identifier[0] != 0 || identifier[1] != 0 ||
	    memcmp(&identifier[4], rest, sizeof(rest)) != 0)
		return (-1);
	return (identifier[2] << 8 | identifier[3]);
}

/* A declaration or a descriptor, by which a stack tells its rows apart. */
static bool
is_grammar(const uint8_t *identifier)
{
	return (number_of(identifier) >> 9 == 0x2800 >> 9);
}

/* The bytes of an identifier on the air. */
static uint32_t
width(const uint8_t *identifier)
{
	return (number_of(identifier) >= 0 ? 2 : 16);
}

/* The strings of a characteristic: description, first, identifier, service. */
static void
check_characteristic(const smlm_unit_binding_t *b)
{
	const int64_t first =
	    b->parameters[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_first];
	const uint8_t *identifier = &b->strings[b->parameters[
	    SMLM_KINDS_PARAMETER_Bluetooth_characteristic_description] + first];
	const int32_t number = number_of(identifier);
	const int32_t service = number_of(&identifier[16]);

	if (first >
	    b->parameters[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_bytes])
		abort();
	if (is_grammar(identifier) || is_grammar(&identifier[16]) ||
	    service == 0x1800 || service == 0x1801)
		abort();
	/* The board's name and the table's digest. */
	if (number == 0x2A00 || number == 0x2B2A)
		abort();
}

/* The strings of an advertisement: key, listed, name. */
static void
check_advertisement(const smlm_unit_binding_t *b)
{
	const uint32_t key = (uint32_t)
	    b->parameters[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_key];
	const uint32_t listed = (uint32_t)
	    b->parameters[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_listed];
	const uint32_t name = (uint32_t)
	    b->parameters[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_name];
	const uint32_t bytes = (uint32_t)
	    b->parameters[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_bytes];
	const uint8_t *list = b->strings + key;
	uint32_t of_width[2] = { 0 }, sent = 3;

	if ((key != 0 && key != 2 && key != 16) || listed % 16 != 0 ||
	    (key != 0) != (bytes != 0) ||
	    (bytes != 0) == (b->setting != 0) ||
	    (key == 16 && is_grammar(b->strings)) ||
	    (name != 0 && memchr(list + listed, 0, name) != NULL))
		abort();
	for (uint32_t i = 0; i < listed; i += 16)
		of_width[width(&list[i]) == 2] += width(&list[i]);
	for (uint32_t i = 0; i < 2; i++)
		sent += of_width[i] == 0 ? 0 : 2 + of_width[i];
	if (key != 0)
		sent += 2 + (key == 16 ? width(b->strings) : 2) + bytes;
	if (sent > 31 || 2 + name > 31)
		abort();
}

static void
check_admitted(const board_t *board)
{
	for (uint32_t i = 0; i < board->count; i++) {
		const smlm_unit_binding_t *b = &board->at[i];

		if (b->app != board->at[board->count - 1].app)
			continue;
		if (b->entry == &entries[0])
			check_characteristic(b);
		else
			check_advertisement(b);
	}
}

uint32_t
smlm_fuzz_bluetooth_check(const uint8_t *data, size_t size)
{
	input_t in = { .bytes = data, .left = size };
	board_t board = { 0 };
	const smlm_unit_bindings_t bindings = { .at = binding_at, .of = &board };
	smlm_unit_bindings_t all = bindings;
	uint32_t again, answer, index = UINT32_MAX, index_again = UINT32_MAX;

	while (in.left > 0 && board.count < SMLM_FUZZ_BLUETOOTH_BINDINGS)
		read_binding(&in, &board);
	if (board.count == 0)
		return (0);
	all.count = board.count;
	answer = smlm_bluetooth_check(&all, &index);
	if ((answer == SMLM_BLUETOOTH_CHECK_TABLE) !=
	    (board.count == SMLM_FUZZ_BLUETOOTH_BINDINGS))
		abort();
	if (answer != SMLM_BLUETOOTH_CHECK_TABLE &&
	    (board.reads != board.count ||
	    answer > SMLM_BLUETOOTH_CHECK_RULE_COUNT))
		abort();
	if (answer != 0 && (index >= board.count ||
	    board.at[index].app != board.at[board.count - 1].app))
		abort();
	if (answer == 0)
		check_admitted(&board);
	again = smlm_bluetooth_check(&all, &index_again);
	if (again != answer || index_again != index)
		abort();
	for (uint32_t i = 0; i < board.count; i++)
		free(board.strings[i]);
	return (answer);
}

size_t
smlm_fuzz_bluetooth_check_encode(const smlm_bluetooth_board_t *board,
    uint8_t out[static SMLM_FUZZ_BLUETOOTH_BYTES])
{
	size_t at = 0;

	for (uint32_t i = 0; i < board->count; i++) {
		const smlm_stated_binding_t *b = &board->bindings[i];
		const smlm_kind_t *kind = &smlm_kinds_table[b->kind];

		out[at++] = (uint8_t)(
		    (b->kind == SMLM_KINDS_KIND_Bluetooth_advertisement ?
		    ADVERTISEMENT : 0) | (b->policy != 0 ? POLICY : 0) |
		    (b->setting != 0 ? SETTING : 0) |
		    (i > 0 && b->app != b[-1].app ? NEXT_APP : 0));
		for (uint32_t j = 0; j < kind->parameter_count; j++) {
			const smlm_stated_value_t *value = &b->values[j];
			const size_t bytes = value->bytes == NULL ? 0 :
			    (size_t)value->number;

			out[at++] = (uint8_t)(value->number -
			    kind->parameters[j].least);
			if (bytes != 0)
				memcpy(&out[at], value->bytes, bytes);
			at += bytes;
		}
	}
	return (at);
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	(void)smlm_fuzz_bluetooth_check(data, size);
	return (0);
}
