/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The line of a refusal: refusal_text.h.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "refusal_text.h"
#include "smlmicro.h"

/* The line, bytes of it written, and what it is made with. */
typedef struct {
	const smlm_refusal_words_t	*words;
	const smlm_device_refusal_t	*refusal;
	char				*out;
	size_t				 room;
	size_t				 bytes;
} line_t;

static void	put_byte(line_t *l, char byte);
static void	put(line_t *l, const char *text);
static void	put_number(line_t *l, uint32_t number);
static void	put_untrusted(line_t *l, const smlm_name_t *name);
static void	put_entry(line_t *l, uint32_t entry);
static void	put_holder(line_t *l, const char *before, const char *after);
static uint32_t	missing_kind(const line_t *l);
static bool	must_name_pad(const line_t *l);
static void	put_names(line_t *l, uint32_t kind);
static void	put_missing(line_t *l);
static bool	one_name(const smlm_board_t *board, uint32_t entry,
    uint32_t holder);
static void	put_shared_pin(line_t *l);
static void	put_places(line_t *l);
static void	put_reason(line_t *l);

/* A byte of the line; one that finds no room is counted alone. */
static void
put_byte(line_t *l, char byte)
{
	if (l->bytes < l->room - 1)
		l->out[l->bytes] = byte;
	l->bytes++;
}

/* Text of the host's or of this file. */
static void
put(line_t *l, const char *text)
{
	while (*text != '\0')
		put_byte(l, *text++);
}

static void
put_number(line_t *l, uint32_t number)
{
	char digits[10];
	size_t at = sizeof(digits);

	do {
		digits[--at] = (char)('0' + number % 10);
		number /= 10;
	} while (number != 0);
	while (at < sizeof(digits))
		put_byte(l, digits[at++]);
}

/* The one escape of a name that an image states. */
static void
put_untrusted(line_t *l, const smlm_name_t *name)
{
	static const char hex[] = "0123456789abcdef";
	uint8_t byte;

	for (uint32_t i = 0; i < name->bytes && i < SMLM_NAME_BYTES_MAX; i++) {
		byte = (uint8_t)name->untrusted[i];
#ifndef SMLM_REFUSAL_SEED_UNESCAPED
		if (byte <= ' ' || byte > '~' || byte == '\\') {
			put(l, "\\x");
			put_byte(l, hex[byte >> 4]);
			put_byte(l, hex[byte & 0xf]);
			continue;
		}
#else
		/* Seeded fault: an image's bytes reach the terminal. */
		(void)hex;
#endif
		put_byte(l, (char)byte);
	}
	if (name->bytes > SMLM_NAME_BYTES_MAX)
		put(l, "...");
}

/* The printed name of an entry, which the board's table holds to its grammar. */
static void
put_entry(line_t *l, uint32_t entry)
{
	const smlm_board_t *board = l->words->board;

	put(l, board != NULL && entry < board->device_count ?
	    board->devices[entry].name : "it");
}

/* Who has it, between two texts, and the field where the holder is an app. */
static void
put_holder(line_t *l, const char *before, const char *after)
{
	const smlm_device_refusal_t *r = l->refusal;

	put(l, before);
	if (r->holder == SMLM_HOLDER_FIRMWARE) {
		put(l, "the firmware");
		put(l, after);
		return;
	}
	if (r->holder == SMLM_HOLDER_THIS_APP) {
		put(l, "this app itself");
	} else if (l->words->holder != NULL) {
		put(l, "the app ");
		put(l, l->words->holder);
	} else {
		put(l, "app ");
		put_number(l, r->holder_app);
	}
	put(l, after);
	put(l, " (");
	put_untrusted(l, &r->holder_field);
	put(l, ")");
}

/*
 * The kind of what the board lacks, by its place: the need's, its pad's, or the
 * one by which that is read.
 */
static uint32_t
missing_kind(const line_t *l)
{
	const smlm_kind_t *kinds = l->words->kinds;
	const smlm_device_refusal_t *r = l->refusal;

	if (r->rule == SMLM_RULE_REQUESTED_PAD_FINDS_NO_ENTRY)
		return ((uint32_t)(kinds[r->kind].parameters[r->value].pad -
		    kinds));
	if (r->rule == SMLM_RULE_REQUESTED_PAD_FINDS_NO_INPUT)
		return ((uint32_t)(kinds[r->kind].parameters[r->value].input -
		    kinds));
	return (r->kind);
}

/* Whether the value that was refused is of a pad that every line names. */
static bool
must_name_pad(const line_t *l)
{
	const smlm_device_refusal_t *r = l->refusal;
	const smlm_parameter_t *parameter =
	    &l->words->kinds[r->kind].parameters[r->value];

	return (parameter->sort == SMLM_SORT_PAD && parameter->optional == 0);
}

/* The names that the board has for a kind, by its place. */
static void
put_names(line_t *l, uint32_t place)
{
	const smlm_board_t *board = l->words->board;
	const smlm_kind_t *kind = &l->words->kinds[place];
	bool any = false;

	for (uint32_t i = 0; board != NULL && i < board->device_count; i++) {
		if (board->devices[i].kind != kind)
			continue;
		put(l, any ? " " : " It has: ");
		put(l, board->devices[i].name);
		any = true;
	}
	if (!any)
		put(l, " It has none.");
}

static void
put_missing(line_t *l)
{
	const char *const *nouns = l->words->nouns;
	const uint32_t kind = missing_kind(l);
	const char *noun = nouns == NULL ? NULL : nouns[kind];

	if (l->refusal->entry != SMLM_NONE) {
		put(l, "this firmware does not let this app ask for ");
		put_entry(l, l->refusal->entry);
		if (l->refusal->rule == SMLM_RULE_REQUESTED_PAD_FINDS_NO_INPUT)
			put(l, " as an input, which its device reads");
		return;
	}
	put(l, "this board has no ");
	put(l, noun != NULL ? noun : "device of its kind called");
	put(l, " ");
	put_untrusted(l, &l->refusal->asked);
	put(l, ".");
	put_names(l, kind);
}

static bool
has_pin(const smlm_unit_t *unit, uint16_t pin)
{
	for (uint32_t i = 0; i < unit->pin_count; i++)
		if (unit->pins[i] == pin)
			return (true);
	return (false);
}

/*
 * Two units on one pin.  A unit's first pin is its pad.  One pad has two
 * names; or it is a line of a bus, or has a counter in another of its uses; or
 * the pin that both have is the pad of neither, as a counter behind two pads.
 */
static const char *
shared_words(const smlm_board_t *board, uint32_t entry, uint32_t holder)
{
	const smlm_unit_t *asked, *held;

	if (board == NULL || entry >= board->device_count ||
	    holder >= board->device_count)
		return (" is the same pin as ");
	asked = &board->units[board->devices[entry].unit];
	held = &board->units[board->devices[holder].unit];
	if (asked->pin_count <= 1 && held->pin_count <= 1)
		return (" is the same pin as ");
	return ((asked->pin_count > 0 && has_pin(held, asked->pins[0])) ||
	    (held->pin_count > 0 && has_pin(asked, held->pins[0])) ?
	    " shares a pin with " : " shares a part of the chip with ");
}

/* Whether two entries have one printed name, as one entry has with itself. */
static bool
one_name(const smlm_board_t *board, uint32_t entry, uint32_t holder)
{
	const char *a, *b;

	if (board == NULL || entry >= board->device_count ||
	    holder >= board->device_count)
		return (entry == holder);
	a = board->devices[entry].name;
	b = board->devices[holder].name;
	while (*a == *b && *a != '\0') {
		a++;
		b++;
	}
	return (*a == *b);
}

static void
put_shared_pin(line_t *l)
{
	const uint32_t holder = l->refusal->holder_entry;

	put_entry(l, l->refusal->entry);
	if (one_name(l->words->board, l->refusal->entry, holder)) {
		put_holder(l, " is in use by ", "");
		return;
	}
	put(l, shared_words(l->words->board, l->refusal->entry, holder));
	put_entry(l, holder);
	put_holder(l, ", which ", " uses");
}

static void
put_places(line_t *l)
{
	const smlm_board_t *board = l->words->board;
	const uint32_t entry = l->refusal->entry;

	put_entry(l, entry);
	if (board != NULL && entry < board->device_count &&
	    board->devices[entry].places > 1) {
		put(l, " has no free place: all ");
		put_number(l, board->devices[entry].places);
		put_holder(l, " are taken, one by ", "");
		return;
	}
	put_holder(l, " is in use by ", "");
}

/* The units with one configuration between them are the halves of a serial line. */
static void
put_two_speeds(line_t *l)
{
	put_entry(l, l->refusal->entry);
	put(l, " shares one speed with ");
	put_entry(l, l->refusal->holder_entry);
	put_holder(l, ", which ", " uses at another");
}

static void
put_reason(line_t *l)
{
	const smlm_device_refusal_t *r = l->refusal;

	switch (r->rule) {
	case SMLM_RULE_BINDING_REFUSED:
		put(l, "the binding states what ");
		put_entry(l, r->entry);
		put(l, " does not admit");
		break;
	case SMLM_RULE_BINDING_WITHOUT_NEED:
		put(l, "a binding is of no field that takes a device");
		break;
	case SMLM_RULE_BINDING_OF_ANOTHER_KIND:
		put_entry(l, r->entry);
		put(l, " is not of the kind that the field takes");
		break;
	case SMLM_RULE_SETTING_NOT_ADMITTED:
		put(l, "only a program can use a device of its kind");
		break;
	case SMLM_RULE_NEED_UNBOUND:
		put(l, "nothing says which device it is");
		break;
	case SMLM_RULE_REQUEST_FINDS_NO_ENTRY:
	case SMLM_RULE_REQUESTED_PAD_FINDS_NO_ENTRY:
	case SMLM_RULE_REQUESTED_PAD_FINDS_NO_INPUT:
		put_missing(l);
		break;
	case SMLM_RULE_ROW_FINDS_NO_ROOM:
		put(l, "there is no memory left for it");
		break;
	case SMLM_RULE_STORAGE_FINDS_NO_ROOM:
		put(l, "there is too little memory left, and of the app's "
		    "devices ");
		put_entry(l, r->entry);
		put(l, " takes the most, ");
		put_number(l, r->bytes);
		put(l, " bytes");
		break;
	case SMLM_RULE_REQUESTED_VALUE_REFUSED:
		if (r->value == SMLM_NONE) {
			put(l, "it does not state as many values as ");
			put_entry(l, r->entry);
			put(l, " has parameters");
			break;
		}
		if (must_name_pad(l)) {
			put(l, "for this firmware its parameter ");
			put_number(l, r->value + 1);
			put(l, " must name a pad: write the name that the board "
			    "prints beside it");
			break;
		}
		put(l, "the value of parameter ");
		put_number(l, r->value + 1);
		put(l, " is not one that ");
		put_entry(l, r->entry);
		put(l, " admits");
		break;
	case SMLM_RULE_REQUESTED_END_REFUSED:
		put(l, "its end policy is not one that ");
		put_entry(l, r->entry);
		put(l, " admits");
		break;
	case SMLM_RULE_REQUESTED_PAD_END_REFUSED:
		put_entry(l, r->entry);
		put(l, " cannot be its pad: the board does not admit the end "
		    "that the pad is left at");
		break;
	case SMLM_RULE_REQUESTED_PAD_PULL_REFUSED:
		put_entry(l, r->entry);
		put(l, " cannot be its pad: the board does not admit the pull "
		    "that the pad is read with");
		break;
	case SMLM_RULE_FIRMWARE_UNIT_BOUND:
	case SMLM_RULE_FIRMWARE_UNIT_REQUESTED:
		put_entry(l, r->entry);
		put_holder(l, " is in use by ", "");
		break;
	case SMLM_RULE_PIN_BOUND_TWICE:
	case SMLM_RULE_REQUESTED_PIN_IN_USE:
		put_shared_pin(l);
		break;
	case SMLM_RULE_PLACES_EXCEEDED:
	case SMLM_RULE_REQUESTED_PLACES_TAKEN:
		put_places(l);
		break;
	case SMLM_RULE_IDENTITY_BOUND_TWICE:
	case SMLM_RULE_REQUESTED_IDENTITY_IN_USE:
		put(l, "it is the same device of ");
		put_entry(l, r->holder_entry);
		put_holder(l, " that ", " uses");
		break;
	case SMLM_RULE_WHOLE_CONFIGURED_TWICE:
	case SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES:
		put_two_speeds(l);
		break;
	case SMLM_RULE_UNIT_CHECK_REFUSED:
		put_entry(l, r->entry);
		put(l, " cannot have it as it is stated, by its rule ");
		put_number(l, r->check);
		break;
	default:
		put(l, "it was refused");
		break;
	}
}

void
smlm_refusal_put(const smlm_device_refusal_t *refusal,
    const smlm_refusal_words_t *words, char *out, size_t room)
{
	line_t l = { .words = words, .refusal = refusal, .out = out,
	    .room = room };

	if (refusal->rule != SMLM_RULE_NONE) {
		if (words->app != NULL) {
			put(&l, words->app);
			put(&l, ": ");
		}
		put_untrusted(&l, &refusal->field);
		/* The name of a pad stands behind another key of the line. */
		if (refusal->asked.bytes != 0 &&
		    refusal->rule != SMLM_RULE_REQUESTED_PAD_FINDS_NO_ENTRY &&
		    refusal->rule != SMLM_RULE_REQUESTED_PAD_FINDS_NO_INPUT) {
			put(&l, " = \"");
			put_untrusted(&l, &refusal->asked);
			put(&l, "\"");
		}
		put(&l, ": ");
		put_reason(&l);
	}
	if (l.bytes < room) {
		out[l.bytes] = '\0';
		return;
	}
	out[room - 1] = '\0';
	for (size_t i = 2; i <= 4 && i <= room; i++)
		out[room - i] = '.';
}
