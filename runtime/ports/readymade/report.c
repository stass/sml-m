/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "checked_line.h"
#include "report.h"
#include "slot_rules.h"

/* The time after which a line that found no room is offered again, at most. */
#define	ROOM_PAUSES	50

static_assert(SMLM_HEALTH_CALLERS == SMLM_SLOT_REPORT_CALLERS,
    "a report has a line for each caller that the engine gives");

/* ---- a line ------------------------------------------------------------- */

/*
 * The one writer of a line's bytes.  The line's room holds every line of the
 * format with the newline that goes before an opening one, so a line that it does
 * not hold is a fault of the firmware's own words.
 */
static void
put(smlm_ready_report_t *r, char c)
{
	if (r->length == sizeof(r->line))
		__builtin_trap();
	r->line[r->length++] = c;
}

static void
put_text(smlm_ready_report_t *r, const char *text)
{
	for (; *text != '\0'; text++)
		put(r, *text);
}

/* The count low hex digits of value, the highest first. */
static void
put_hex(smlm_ready_report_t *r, uint32_t value, uint32_t count)
{
	while (count-- > 0)
		put(r, "0123456789abcdef"[value >> 4 * count & 0xF]);
}

/* A line begins with the tag of its kind. */
static void
begin(smlm_ready_report_t *r, smlm_slot_line_kind_t kind)
{
	smlm_slot_line_kind_info_t info = { .tag = "" };

	(void)smlm_slot_line_kind_lookup(kind, &info);
	put_text(r, info.tag);
	r->last = kind;
}

static void
add_name(smlm_ready_report_t *r, const char *name)
{
	put(r, ' ');
	put_text(r, name);
}

static void
add_word(smlm_ready_report_t *r, uint32_t value)
{
	put(r, ' ');
	put_hex(r, value, 2 * sizeof(value));
}

/* A line of a kind without fields, and one of a single number. */
static void
plain_line(smlm_ready_report_t *r, smlm_slot_line_kind_t kind)
{
	begin(r, kind);
}

static void
word_line(smlm_ready_report_t *r, smlm_slot_line_kind_t kind, uint32_t value)
{
	begin(r, kind);
	add_word(r, value);
}

/* ---- the words ---------------------------------------------------------- */

/* The rule by which the load refused the image. */
static const char *
rule_of(smlm_err err, uint32_t rule)
{
	switch (rule) {
	case SMLM_RULE_NONE:
		break;
	case SMLM_RULE_BINDING_REFUSED:
		return ("binding_refused");
	case SMLM_RULE_FIRMWARE_UNIT_BOUND:
		return ("firmware_unit_bound");
	case SMLM_RULE_PIN_BOUND_TWICE:
		return ("pin_bound_twice");
	case SMLM_RULE_PLACES_EXCEEDED:
		return ("places_exceeded");
	case SMLM_RULE_IDENTITY_BOUND_TWICE:
		return ("identity_bound_twice");
	case SMLM_RULE_WHOLE_CONFIGURED_TWICE:
		return ("whole_configured_twice");
	case SMLM_RULE_BINDING_WITHOUT_NEED:
		return ("binding_without_need");
	case SMLM_RULE_BINDING_OF_ANOTHER_KIND:
		return ("binding_of_another_kind");
	case SMLM_RULE_SETTING_NOT_ADMITTED:
		return ("setting_not_admitted");
	case SMLM_RULE_NEED_UNBOUND:
		return ("need_unbound");
	case SMLM_RULE_REQUEST_FINDS_NO_ENTRY:
		return (SMLM_SLOT_RULE_NO_SUCH_DEVICE);
	case SMLM_RULE_ROW_FINDS_NO_ROOM:
	case SMLM_RULE_STORAGE_FINDS_NO_ROOM:
		return (SMLM_SLOT_RULE_MEMORY);
	case SMLM_RULE_REQUESTED_VALUE_REFUSED:
		return (SMLM_SLOT_RULE_VALUE);
	case SMLM_RULE_REQUESTED_PAD_FINDS_NO_ENTRY:
		return ("requested_pad_finds_no_entry");
	case SMLM_RULE_REQUESTED_PAD_END_REFUSED:
		return (SMLM_SLOT_RULE_SELECT_END);
	case SMLM_RULE_REQUESTED_PAD_FINDS_NO_INPUT:
		return ("requested_pad_finds_no_input");
	case SMLM_RULE_REQUESTED_PAD_PULL_REFUSED:
		return ("requested_pad_pull_refused");
	case SMLM_RULE_REQUESTED_END_REFUSED:
		return (SMLM_SLOT_RULE_END);
	case SMLM_RULE_FIRMWARE_UNIT_REQUESTED:
		return ("firmware_unit_requested");
	case SMLM_RULE_REQUESTED_PIN_IN_USE:
		return ("requested_pin_in_use");
	case SMLM_RULE_REQUESTED_PLACES_TAKEN:
		return ("requested_places_taken");
	case SMLM_RULE_REQUESTED_IDENTITY_IN_USE:
		return ("requested_identity_in_use");
	case SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES:
		return (SMLM_SLOT_RULE_WHOLE);
	case SMLM_RULE_UNIT_CHECK_REFUSED:
		return (SMLM_SLOT_RULE_CHECK);
	}
	switch (err) {
	case SMLM_ERR_IMAGE:
		return (SMLM_SLOT_RULE_IMAGE);
	case SMLM_ERR_MEMORY:
		return (SMLM_SLOT_RULE_MEMORY);
	case SMLM_ERR_UNSUPPORTED:
		return (SMLM_SLOT_RULE_UNSUPPORTED);
	default:
		return ("load");
	}
}

/* What the start has met of the values that its app keeps; 0 for an app that keeps none. */
static smlm_slot_store_state_t
store_state(const smlm_store_t *store)
{
	switch (smlm_store_met(store)) {
	case SMLM_STORE_MET_NO_VALUES:
		break;
	case SMLM_STORE_MET_NOTHING:
		return (SMLM_SLOT_STORE_STATE_SAVES);
	case SMLM_STORE_MET_WAIT:
		return (SMLM_SLOT_STORE_STATE_WAITED);
	case SMLM_STORE_MET_FAILURE:
		return (SMLM_SLOT_STORE_STATE_FAILED);
	case SMLM_STORE_MET_UNREAD:
		return (SMLM_SLOT_STORE_STATE_UNREAD);
	}
	return ((smlm_slot_store_state_t)0);
}

static smlm_slot_app_state_t
app_state(uint32_t state)
{
	switch (state) {
	case SMLM_APP_ADMITTED:
		return (SMLM_SLOT_APP_STATE_ADMITTED);
	case SMLM_APP_RUNNING:
		return (SMLM_SLOT_APP_STATE_RUNNING);
	case SMLM_APP_RESTARTING:
		return (SMLM_SLOT_APP_STATE_RESTARTING);
	case SMLM_APP_ESCALATED:
		return (SMLM_SLOT_APP_STATE_ESCALATED);
	default:
		return (SMLM_SLOT_APP_STATE_STOPPED);
	}
}

static const char *
app_word(uint32_t state)
{
	smlm_slot_app_state_info_t info = { .name = "" };

	(void)smlm_slot_app_state_lookup(app_state(state), &info);
	return (info.name);
}

static const char *
process_word(uint32_t state)
{
	smlm_slot_process_state_info_t info = { .name = "" };

	(void)smlm_slot_process_state_lookup(state == SMLM_PROCESS_LIVE ?
	    SMLM_SLOT_PROCESS_STATE_LIVE : state == SMLM_PROCESS_RESTARTING ?
	    SMLM_SLOT_PROCESS_STATE_RESTARTING : SMLM_SLOT_PROCESS_STATE_STOPPED,
	    &info);
	return (info.name);
}

/* The one app of this firmware. */
static const smlm_app_id_t the_app = { .number = 1 };

/* ---- what the program says ---------------------------------------------- */

static uint8_t
text_byte(const smlm_text_item_t *item, uint32_t at)
{
#ifdef SMLM_READYMADE_COUNTED
	smlm_ready_text_reads++;
#endif
	return (at < item->first_bytes ? item->first[at] :
	    item->second[at - item->first_bytes]);
}

/* How many bytes of a line the byte takes, spelled. */
static uint32_t
spelled_bytes(uint8_t byte)
{
	if (byte == '\\' || byte == '\n')
		return (2);
	return (byte >= ' ' && byte <= '~' ? 1 : 4);
}

/*
 * The one encoder of a program's bytes: each is written in printable ASCII, and in one
 * way, so that nothing a program says ends a line or is a control.
 */
static void
put_spelled(smlm_ready_report_t *r, uint8_t byte)
{
#ifdef SMLM_READYMADE_SEED_NEWLINE
	/* Seeded fault: a newline of the program's ends the line. */
	if (byte == '\n') {
		put(r, '\n');
		return;
	}
#endif
#ifdef SMLM_READYMADE_SEED_REQUEST_BYTE
	/* Seeded fault: a program says the byte that a request begins with. */
	if (byte == SMLM_SLOT_REQUEST_BYTE) {
		put(r, (char)byte);
		return;
	}
#endif
	if (spelled_bytes(byte) == 1) {
		put(r, (char)byte);
		return;
	}
	put(r, '\\');
	if (byte == '\\') {
		put(r, '\\');
	} else if (byte == '\n') {
		put(r, 'n');
	} else {
		put(r, 'x');
		put_hex(r, byte, 2);
	}
}

/*
 * Where a cut falls that is wanted ahead of the byte at wanted, which is not among the
 * first three: ahead of the last byte, of that one and the three before it, that begins a
 * character, or of the first of them where none does.
 */
static uint32_t
cut_at(const smlm_text_item_t *item, uint32_t wanted)
{
	for (uint32_t back = 0; back < 3; back++)
		if ((text_byte(item, wanted - back) & 0xC0) != 0x80)
			return (wanted - back);
	return (wanted - 3);
}

/* The item's text behind its mark, as far as the line has room for whole characters. */
static void
put_said(smlm_ready_report_t *r, const smlm_text_item_t *item)
{
	const uint32_t count = item->first_bytes + item->second_bytes;
	const uint32_t mark = r->length;
	const uint32_t end = mark + 1 + SMLM_SLOT_TEXT_ROOM_BYTES;
	uint32_t at = 0, cut;

#ifdef SMLM_READYMADE_SEED_MEASURED_FIRST
	/* Seeded fault: a pass over the text that finds only its length. */
	for (uint32_t i = 0; i < count; i++)
		(void)text_byte(item, i);
#endif
	put(r, item->cut ? SMLM_SLOT_TEXT_CUT[0] : SMLM_SLOT_TEXT_WHOLE[0]);
	for (; at < count; at++) {
		const uint8_t byte = text_byte(item, at);

		if (spelled_bytes(byte) > end - r->length)
			break;
		put_spelled(r, byte);
	}
	if (at == count)
		return;
	r->line[mark] = SMLM_SLOT_TEXT_CUT[0];
	for (cut = cut_at(item, at); at > cut; at--)
		r->length -= spelled_bytes(text_byte(item, at - 1));
}

/*
 * A line of what the program says: a record, or with item null the bare count number.
 * Its reader is told by it of the texts up to told.
 */
static void
said_line(smlm_ready_report_t *r, const smlm_text_item_t *item, uint64_t number,
    uint64_t told)
{
	uint32_t tag, length;

	begin(r, item != NULL ? SMLM_SLOT_LINE_KIND_TEXT :
	    SMLM_SLOT_LINE_KIND_BARE_COUNT);
	tag = r->length;
	add_word(r, 0);
	add_word(r, (uint32_t)(number >> 32));
	put_hex(r, (uint32_t)number, 8);
	if (item != NULL) {
		add_word(r, item->process);
		put(r, ' ');
		put_said(r, item);
	}
	length = r->length;
	r->length = tag;
	add_word(r, smlm_line_check((const uint8_t *)r->line, length, tag));
	r->length = length;
	r->told = told;
#ifdef SMLM_READYMADE_SEED_EARLY_RELEASE
	/* Seeded fault: a record is let go before its line has gone out. */
	(void)smlm_text_release(r->engine, the_app, told);
#endif
}

/*
 * The next line of an app with a text queue in a report: a record that the queue held at
 * the report's first line, or behind the last of them the count as it stood then.  False
 * for an app without one.
 */
static bool
kept_line(smlm_ready_report_t *r)
{
	smlm_text_item_t item;

	if (!smlm_text_next(r->engine, the_app, &item))
		return (false);
#ifdef SMLM_READYMADE_SEED_ENDLESS
	/* Seeded fault: a report goes on while the program speaks. */
	item.marked = item.said;
#endif
	if (item.kind == SMLM_TEXT_RECORD && item.number < item.marked)
		said_line(r, &item, item.number, item.number + 1);
	else
		said_line(r, NULL, item.marked, item.marked);
	return (true);
}

/* The next line between two reports, or false when all that was said is told. */
static bool
fresh_line(smlm_ready_report_t *r)
{
	smlm_text_item_t item;

	if (r->engine == NULL || !smlm_text_next(r->engine, the_app, &item))
		return (false);
	r->sent = r->length = 0;
	if (item.kind == SMLM_TEXT_RECORD)
		said_line(r, &item, item.number, item.number + 1);
#ifndef SMLM_READYMADE_SEED_NO_COUNT
	/* Seeded fault: without this, a loss that nothing follows is silent. */
	else if (item.kind == SMLM_TEXT_COUNT)
		said_line(r, NULL, item.said, item.said);
#endif
	else
		return (false);
	put(r, '\n');
	return (true);
}

/* ---- the processes ------------------------------------------------------- */

/* How many of the app's processes a report lists. */
static uint32_t
listed(const smlm_ready_report_t *r)
{
	return (r->state.app.processes < SMLM_SLOT_REPORT_PROCESSES ?
	    r->state.app.processes : SMLM_SLOT_REPORT_PROCESSES);
}

static_assert(SMLM_PROCESS_RESTARTING < 16 && SMLM_END_STOPPED < 16,
    "a process's state and the kind of its end share a byte");

/* A process's state and the kind of its last end. */
static uint8_t
way_of(const smlm_process_health_t *p)
{
	return ((uint8_t)(p->state << 4 | p->end));
}

static uint64_t
counts_of(const smlm_process_health_t *p)
{
	return ((uint64_t)p->restarts + p->faults);
}

/* Reads the next process, and notes what its lines are to say. */
static void
read_process(smlm_ready_report_t *r)
{
	smlm_ready_process_t *p = &r->process;

	(void)smlm_health_process(r->engine, the_app, r->index, &p->health);
	p->caller_count = smlm_health_callers(r->engine, the_app, r->index,
	    p->callers);
	r->reported.ways[r->index] = way_of(&p->health);
	r->reported.counts += counts_of(&p->health);
	r->callers = 0;
}

/* Whether the engine says of a process what the last report did not. */
static bool
processes_changed(const smlm_ready_report_t *r)
{
	smlm_process_health_t is;
	uint64_t counts = 0;

	for (uint32_t i = 0; i < listed(r); i++) {
		(void)smlm_health_process(r->engine, the_app, i, &is);
		if (way_of(&is) != r->reported.ways[i])
			return (true);
		counts += counts_of(&is);
	}
	return (counts != r->reported.counts);
}

/* ---- the report --------------------------------------------------------- */

/* The next name of the need's kind that the board can give, or none. */
static bool
name_line(smlm_ready_report_t *r)
{
	const smlm_kind_t *kind = &r->kinds[r->state.refusal.kind];
	const smlm_device_t *device;

#ifdef SMLM_READYMADE_SEED_ASKED_NAME
	/* Seeded fault: the name that the image asked for is said too. */
	if (r->names++ == 0) {
		begin(r, SMLM_SLOT_LINE_KIND_NAME);
		add_name(r, r->state.refusal.asked.untrusted);
		return (true);
	}
#endif
	while (r->names < SMLM_SLOT_REPORT_NAMES &&
	    r->index < r->board->device_count) {
		device = &r->board->devices[r->index++];
		if (device->kind != kind ||
		    r->board->units[device->unit].firmware != 0)
			continue;
		begin(r, SMLM_SLOT_LINE_KIND_NAME);
		add_name(r, device->name);
		r->names++;
		return (true);
	}
	return (false);
}

/*
 * What follows the need's line: who has it, what the board has instead, or what its
 * storage takes.
 */
static bool
after_need(smlm_ready_report_t *r)
{
	const smlm_device_refusal_t *refusal = &r->state.refusal;

	if (refusal->rule == SMLM_RULE_REQUEST_FINDS_NO_ENTRY)
		return (name_line(r));
	if (refusal->bytes != 0) {
		word_line(r, SMLM_SLOT_LINE_KIND_TAKES, refusal->bytes);
		return (true);
	}
	if (refusal->holder == SMLM_HOLDER_FIRMWARE) {
		plain_line(r, SMLM_SLOT_LINE_KIND_RESERVED);
		return (true);
	}
	if (refusal->holder == SMLM_HOLDER_NONE ||
	    refusal->holder_need == SMLM_NONE)
		return (false);
	word_line(r, SMLM_SLOT_LINE_KIND_HOLDER, refusal->holder_need);
	return (true);
}

/* The line of the process slot after those said, or of those left out. */
static bool
process_line(smlm_ready_report_t *r)
{
	const smlm_process_health_t *p = &r->process.health;

	if (r->index == r->state.app.processes)
		return (false);
	if (r->index == SMLM_SLOT_REPORT_PROCESSES) {
		word_line(r, SMLM_SLOT_LINE_KIND_MORE,
		    r->state.app.processes - r->index);
		return (true);
	}
	read_process(r);
	begin(r, SMLM_SLOT_LINE_KIND_PROCESS);
	add_word(r, r->index);
	add_word(r, p->class_index);
	add_name(r, process_word(p->state));
	add_word(r, p->restarts);
	add_word(r, p->faults);
	r->index++;
	return (true);
}

/* The next caller of the faulted process that was said, or the next process. */
static bool
after_fault(smlm_ready_report_t *r)
{
	if (r->callers == r->process.caller_count)
		return (process_line(r));
	word_line(r, SMLM_SLOT_LINE_KIND_CALLER,
	    r->process.callers[r->callers++]);
	return (true);
}

/* How the process that was said last ended, or the next process. */
static bool
after_process(smlm_ready_report_t *r)
{
	const smlm_process_health_t *p = &r->process.health;

#ifdef SMLM_READYMADE_SEED_LATE_LOOK
	/* Seeded fault: a process is read again between two of its lines. */
	(void)smlm_health_process(r->engine, the_app, r->index - 1,
	    &r->process.health);
#endif
	if (p->end == SMLM_END_RETURNED) {
		plain_line(r, SMLM_SLOT_LINE_KIND_RETURNED);
		return (true);
	}
	if (p->end == SMLM_END_FAULTED) {
		begin(r, SMLM_SLOT_LINE_KIND_FAULTED);
		add_name(r, p->fault);
		add_word(r, p->fault_at);
		return (true);
	}
	return (process_line(r));
}

/*
 * What follows the slot's state: that this start has no program because the one before
 * failed, or what became of a present slot's image.
 */
static bool
after_slot(smlm_ready_report_t *r)
{
	if (r->withheld.failed) {
		plain_line(r, SMLM_SLOT_LINE_KIND_FAILED);
		return (true);
	}
	if (r->last != SMLM_SLOT_LINE_KIND_PRESENT)
		return (false);
	begin(r, r->state.load);
	if (r->state.load == SMLM_SLOT_LINE_KIND_REFUSED) {
		add_name(r, r->state.rule);
	} else if (r->state.load == SMLM_SLOT_LINE_KIND_APP) {
		add_name(r, app_word(r->state.app.state));
		add_word(r, r->state.app.given_heap_bytes);
	}
	return (true);
}

/* The slot's state, or that its place is past the end of the board's flash. */
static void
slot_line(smlm_ready_report_t *r)
{
	if (r->withheld.unfit) {
		plain_line(r, SMLM_SLOT_LINE_KIND_UNFIT);
	} else if (r->state.slot == SMLM_SLOT_SLOT_STATE_NONE) {
		plain_line(r, SMLM_SLOT_LINE_KIND_NONE);
	} else if (r->state.slot == SMLM_SLOT_SLOT_STATE_FOREIGN) {
		plain_line(r, SMLM_SLOT_LINE_KIND_FOREIGN);
	} else {
		begin(r, SMLM_SLOT_LINE_KIND_PRESENT);
		put(r, ' ');
		for (size_t i = 0; i < sizeof(r->state.digest); i++)
			put_hex(r, r->state.digest[i], 2);
	}
}

/*
 * The line after the last one, without the closing one, which this leaves to the
 * caller by false.
 */
static bool
line_after(smlm_ready_report_t *r)
{
	switch (r->last) {
	case SMLM_SLOT_LINE_KIND_IDENTITY:
		slot_line(r);
		return (true);
	case SMLM_SLOT_LINE_KIND_NONE:
	case SMLM_SLOT_LINE_KIND_FOREIGN:
	case SMLM_SLOT_LINE_KIND_PRESENT:
		return (after_slot(r));
	case SMLM_SLOT_LINE_KIND_REFUSED:
		if (r->state.refusal.rule == SMLM_RULE_NONE)
			return (false);
		word_line(r, SMLM_SLOT_LINE_KIND_NEED, r->state.refusal.need);
		return (true);
	case SMLM_SLOT_LINE_KIND_NEED:
		return (after_need(r));
	case SMLM_SLOT_LINE_KIND_NAME:
		return (name_line(r));
	case SMLM_SLOT_LINE_KIND_APP:
#ifdef SMLM_READYMADE_SEED_TEXT_LAST
		/* Seeded fault: a report without its text, which follows it. */
		return (process_line(r));
#endif
	case SMLM_SLOT_LINE_KIND_TEXT:
		return (kept_line(r) || process_line(r));
	case SMLM_SLOT_LINE_KIND_BARE_COUNT:
	case SMLM_SLOT_LINE_KIND_RETURNED:
		return (process_line(r));
	case SMLM_SLOT_LINE_KIND_FAULTED:
	case SMLM_SLOT_LINE_KIND_CALLER:
		return (after_fault(r));
	case SMLM_SLOT_LINE_KIND_PROCESS:
		return (after_process(r));
	case SMLM_SLOT_LINE_KIND_UNFIT:
	case SMLM_SLOT_LINE_KIND_FAILED:
	case SMLM_SLOT_LINE_KIND_DAMAGED:
	case SMLM_SLOT_LINE_KIND_HOLDER:
	case SMLM_SLOT_LINE_KIND_RESERVED:
	case SMLM_SLOT_LINE_KIND_TAKES:
	case SMLM_SLOT_LINE_KIND_ENDED:
	case SMLM_SLOT_LINE_KIND_MORE:
	case SMLM_SLOT_LINE_KIND_STORE:
	case SMLM_SLOT_LINE_KIND_ROWS:
	case SMLM_SLOT_LINE_KIND_SILENT:
	case SMLM_SLOT_LINE_KIND_STARTED:
	case SMLM_SLOT_LINE_KIND_ADVERTISES:
	case SMLM_SLOT_LINE_KIND_CONNECTED:
	case SMLM_SLOT_LINE_KIND_OUTSTANDING:
	case SMLM_SLOT_LINE_KIND_CLOSE:
		return (false);
	}
	return (false);
}

/* The store's line, behind all that is said of the app's processes; or false for none. */
static bool
store_line(smlm_ready_report_t *r)
{
	smlm_slot_store_state_info_t info = { .name = "" };

	if (!r->store_due)
		return (false);
	r->store_due = false;
	(void)smlm_slot_store_state_lookup(r->state.store, &info);
	begin(r, SMLM_SLOT_LINE_KIND_STORE);
	add_name(r, info.name);
	add_word(r, r->pace_s);
	return (true);
}

/*
 * The line of the radio after the last one, of whatever the report says before them; or
 * false for none.
 */
static bool
radio_line(smlm_ready_report_t *r)
{
	const smlm_ready_radio_t *radio = &r->state.radio;
	const smlm_slot_line_kind_t last = r->last;

	if (r->look_at_radio == NULL || last == SMLM_SLOT_LINE_KIND_SILENT ||
	    last == SMLM_SLOT_LINE_KIND_OUTSTANDING)
		return (false);
	if (last == SMLM_SLOT_LINE_KIND_STARTED && radio->advertises) {
		plain_line(r, SMLM_SLOT_LINE_KIND_ADVERTISES);
	} else if (last == SMLM_SLOT_LINE_KIND_STARTED && radio->connected) {
		plain_line(r, SMLM_SLOT_LINE_KIND_CONNECTED);
	} else if (last == SMLM_SLOT_LINE_KIND_STARTED ||
	    last == SMLM_SLOT_LINE_KIND_ADVERTISES ||
	    last == SMLM_SLOT_LINE_KIND_CONNECTED) {
		if (!radio->outstanding)
			return (false);
		plain_line(r, SMLM_SLOT_LINE_KIND_OUTSTANDING);
	} else if (!radio->started) {
		plain_line(r, SMLM_SLOT_LINE_KIND_SILENT);
	} else {
		begin(r, SMLM_SLOT_LINE_KIND_STARTED);
		put(r, ' ');
		put_hex(r, radio->name_end, 4);
		add_word(r, radio->refused);
	}
	return (true);
}

/* Makes the next line; false after the closing one, which ends the report. */
static bool
next_line(smlm_ready_report_t *r)
{
	if (r->last == SMLM_SLOT_LINE_KIND_CLOSE)
		return (false);
	r->sent = r->length = 0;
	if (!line_after(r) && !store_line(r) && !radio_line(r))
		plain_line(r, SMLM_SLOT_LINE_KIND_CLOSE);
	put(r, '\n');
	return (true);
}

/*
 * Reads what the radio and the store say now, and the engine of the app, and marks what
 * the program has said so far.
 */
static void
take_state(smlm_ready_report_t *r)
{
	if (r->look_at_radio != NULL)
		r->look_at_radio(&r->state.radio);
	if (r->store != NULL)
		r->state.store = store_state(r->store);
	if (r->engine != NULL) {
		(void)smlm_health_app(r->engine, the_app, &r->state.app);
		smlm_text_mark(r->engine, the_app);
	}
}

/*
 * Reads the state and makes the first line: the identity line, after a newline that ends
 * what was left of a line.
 */
static void
open_report(smlm_ready_report_t *r)
{
	take_state(r);
	r->sent = r->length = 0;
	put(r, '\n');
	put_text(r, r->identity);
	r->last = SMLM_SLOT_LINE_KIND_IDENTITY;
	r->index = r->names = 0;
	r->reported.counts = 0;
	r->store_due = r->store != NULL;
	r->telling = true;
}

/* ---- the changes -------------------------------------------------------- */

static bool
radio_changed(const smlm_ready_report_t *r)
{
	const smlm_ready_radio_t *was = &r->state.radio;
	smlm_ready_radio_t is;

	if (r->look_at_radio == NULL)
		return (false);
	r->look_at_radio(&is);
	return (is.started != was->started || is.advertises != was->advertises ||
	    is.connected != was->connected ||
	    is.outstanding != was->outstanding || is.refused != was->refused ||
	    is.name_end != was->name_end);
}

/* Whether the engine says anything else now than the last report. */
static bool
engine_changed(const smlm_ready_report_t *r)
{
	smlm_app_health_t app;

	if (r->engine == NULL || !smlm_health_app(r->engine, the_app, &app))
		return (false);
	return (app.state != r->state.app.state ||
	    app.processes != r->state.app.processes || processes_changed(r));
}

static bool
store_changed(const smlm_ready_report_t *r)
{
	return (r->store != NULL && store_state(r->store) != r->state.store);
}

static bool
changed(const smlm_ready_report_t *r)
{
	return (engine_changed(r) || radio_changed(r) || store_changed(r));
}

void
smlm_ready_report_radio(smlm_ready_report_t *r, smlm_ready_look_at_radio_t *look)
{
	r->look_at_radio = look;
}

void
smlm_ready_report_store(smlm_ready_report_t *r, const smlm_store_t *store,
    uint32_t pace_ms)
{
	if (r->engine == NULL || store_state(store) == 0)
		return;
	r->store = store;
	r->pace_s = pace_ms / 1000;
}

void
smlm_ready_report_withheld(smlm_ready_report_t *r, smlm_ready_withheld_t why)
{
	r->withheld = why;
}

void
smlm_ready_report_repeat(smlm_ready_report_t *r, uint32_t ticks)
{
	r->repeat = ticks;
}

void
smlm_ready_report_begin(smlm_ready_report_t *r, const char *identity,
    const smlm_config_t *config, uint32_t pause,
    const smlm_ready_start_t *start, smlm_engine_t *engine, smlm_err err)
{
	smlm_health_report_t health;

	*r = (smlm_ready_report_t){ .identity = identity,
	    .kinds = config->kinds, .board = config->board, .pause = pause };
	r->state.slot = start->slot;
	__builtin_memcpy(r->state.digest, start->digest,
	    sizeof(r->state.digest));
	if (start->image.bytes == NULL) {
		r->state.load = SMLM_SLOT_LINE_KIND_DAMAGED;
	} else if (err != SMLM_OK) {
		smlm_health(engine, &health);
		r->state.load = SMLM_SLOT_LINE_KIND_REFUSED;
		r->state.refusal = health.refusal;
		r->state.rule = rule_of(err, health.refusal.rule);
	} else {
		r->state.load = SMLM_SLOT_LINE_KIND_APP;
		r->engine = engine;
	}
}

/* The time from which a report is due, or SMLM_NEVER. */
static uint64_t
due_at(const smlm_ready_report_t *r)
{
	const uint64_t repeated = r->repeat == 0 ? SMLM_NEVER :
	    r->ended + r->repeat;

	return (changed(r) ? r->ended + r->pause : repeated);
}

/*
 * Makes the next line, once the console has the last one: of the report that goes on, or
 * else of one that is due, or else of what the program has said.
 */
static bool
go_on(smlm_ready_report_t *r, uint64_t now)
{
	if (r->telling) {
		if (next_line(r))
			return (true);
		r->telling = false;
		r->ended = now;
	}
#ifndef SMLM_READYMADE_SEED_NO_PAUSE
	/*
	 * Nothing is due within the pause, so there nobody looks for a change.  Seeded
	 * fault: without this, each change is a report.
	 */
	if (now >= r->ended + r->pause && now >= due_at(r)) {
#else
	if (changed(r)) {
#endif
		open_report(r);
		return (true);
	}
	return (fresh_line(r));
}

const char *
smlm_ready_report_next(smlm_ready_report_t *r, uint64_t now, uint32_t opening,
    size_t *count)
{
#ifndef SMLM_READYMADE_SEED_OPENING
	/* Seeded fault: without this, a new reader hears the end of a report. */
	if (opening != r->opening) {
#else
	if ((opening != 0) != (r->opening != 0)) {
#endif
		r->opening = opening;
		if (opening != 0)
			open_report(r);
	}
#ifdef SMLM_READYMADE_SEED_REPEAT_CUTS
	/* Seeded fault: a report without a cause cuts what is under way. */
	if (r->repeat != 0 && now >= r->ended + r->repeat) {
		r->ended = now;
		open_report(r);
	}
#endif
	if (opening == 0 || (r->sent == r->length && !go_on(r, now)))
		return (NULL);
	*count = r->length - r->sent;
	return (r->line + r->sent);
}

/* A line has its reader with its last byte but the newline, which any newline is. */
void
smlm_ready_report_took(smlm_ready_report_t *r, size_t count)
{
	r->sent += (uint32_t)count;
	if ((r->last == SMLM_SLOT_LINE_KIND_TEXT ||
	    r->last == SMLM_SLOT_LINE_KIND_BARE_COUNT) &&
	    r->told != 0 && r->sent + 1 >= r->length) {
		(void)smlm_text_release(r->engine, the_app, r->told);
		r->told = 0;
	}
}

uint64_t
smlm_ready_report_wake(const smlm_ready_report_t *r, uint64_t now)
{
	if (r->opening == 0)
		return (SMLM_NEVER);
	if (r->telling || r->sent < r->length)
		return (now + r->pause / ROOM_PAUSES);
	return (due_at(r));
}
