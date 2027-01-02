/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Each fault and each refusal of the program on a board, and what became of the values
 * that it keeps (program_words.h).  Text from a board or from a project goes through the
 * escaping funnel.
 */

#include "program_words.h"
#include "slot_rules.h"
#include "smlm_kind_I2c_device.h"
#include "untrusted_text.h"

static void
put(sink_t to, const char *text)
{
#ifdef SMLM_BOARD_SEED_RAW_NAME
	sink_text(to, text);
#else
	sink_untrusted(to, untrusted_string(text));
#endif
}

/* The need of the project that has this number, or NULL. */
static const project_need_t *
need_of(const project_t *project, uint32_t number)
{
#ifdef SMLM_BOARD_SEED_NEXT_NEED
	number++;
#endif
	return (project != NULL && number < project->need_count ?
	    &project->needs[number] : NULL);
}

/* "FILE:LINE: ", or "FILE: " for what the file does not state. */
static void
say_place(sink_t to, const project_t *project, uint32_t line)
{
	if (line != 0)
		sink_about(to, SINK_PROJECT, line);
	put(to, project->file_untrusted);
	if (line != 0)
		sink_numbered(to, ":", line, "");
	sink_text(to, ": ");
}

/* Whether the need's kind is one of a structure, whose name ends in its dot. */
static bool
is_of(const project_need_t *need, const char *structure)
{
	return (starts_with(need->kind_untrusted, structure));
}

/* The speed of the need's device, if it is a half of a serial line. */
static bool
speed_of(const project_need_t *need, uint32_t *baud)
{
	return (is_of(need, "Stream.") && project_value(need, "baud", baud));
}

/* ---- faults ---------------------------------------------------------------- */

/*
 * Whether the engine has started a process of the slot again, or its app, which it
 * never does in a slot that the program begins processes in.
 */
static bool
started_again(const smlm_slot_process_t *p)
{
	return (p->restarts != 0);
}

static void
say_fault(sink_t to, const fault_image_t *image, const project_t *project,
    const smlm_slot_process_t *p, uint32_t given_heap_bytes)
{
	const fault_told_t fault = { .name_untrusted = p->fault.untrusted,
	    .process = p->slot, .class_number = p->class_number,
	    .offset = p->offset, .callers = p->callers,
	    .caller_count = p->caller_count,
	    .given_heap_bytes = given_heap_bytes };

	fault_say(to, image, project, &fault);
	if (p->state == SMLM_SLOT_PROCESS_STATE_RESTARTING ||
	    (p->state == SMLM_SLOT_PROCESS_STATE_LIVE && started_again(p)))
		sink_numbered(to, " It starts again; ", p->restarts, " so far.");
	sink_text(to, "\n");
	fault_say_more(to, image, project, &fault);
}

/*
 * Whether the slot's record in a report cannot follow its record in the earlier
 * one, so that the board has begun anew between them: a count that falls, or
 * another last fault with no more faults than before.
 */
static bool
began_anew(const smlm_slot_process_t *was, const smlm_slot_process_t *is)
{
	return (is->faults < was->faults || is->restarts < was->restarts ||
	    (is->faults == was->faults && is->end == SMLM_SLOT_LINE_KIND_FAULTED &&
	    (was->end != SMLM_SLOT_LINE_KIND_FAULTED ||
	    is->offset != was->offset ||
	    !same_text(is->fault.untrusted, was->fault.untrusted))));
}

/* How many of the faults that p counts the earlier report counted. */
static uint32_t
counted(const smlm_slot_report_t *was, const smlm_slot_process_t *p)
{
	for (uint32_t i = 0; i < was->process_count; i++) {
		const smlm_slot_process_t *const q = &was->processes[i];

		if (q->slot == p->slot)
			return (began_anew(q, p) ? 0 : q->faults);
	}
	return (0);
}

static void
say_faults(sink_t to, const fault_image_t *image, const project_t *project,
    const smlm_slot_report_t *was, const smlm_slot_report_t *report)
{
	for (uint32_t i = 0; i < report->process_count; i++) {
		const smlm_slot_process_t *const p = &report->processes[i];
		const uint32_t fresh = p->faults - counted(was, p);
		const uint32_t kept = p->end == SMLM_SLOT_LINE_KIND_FAULTED;

		if (fresh > kept)
			fault_say_unknown(to, project, &(fault_told_t){
			    .process = p->slot, .class_number = p->class_number,
			    .started_again = started_again(p) },
			    fresh - kept);
		if (kept != 0 && fresh != 0)
			say_fault(to, image, project, p,
			    report->given_heap_bytes);
	}
}

/* ---- what it keeps ----------------------------------------------------------- */

/*
 * What the board has met of the values that the program keeps, in what was seen: a worn
 * memory and a supply that sagged fail a save alike.
 */
static void
say_store(sink_t to, const smlm_slot_store_t *store)
{
	switch (store->state) {
	case SMLM_SLOT_STORE_STATE_SAVES:
		return;
	case SMLM_SLOT_STORE_STATE_WAITED:
		sink_numbered(to, "The program changes what it keeps faster than the "
		    "board's memory should be written, so the board now saves the "
		    "newest values once in ", store->pace_s, " seconds.\n");
		return;
	case SMLM_SLOT_STORE_STATE_FAILED:
		sink_text(to, "The board could not confirm that it saved what the "
		    "program keeps. The latest values may be lost when its power is "
		    "removed, and it saves no more until it starts again.\n");
		return;
	case SMLM_SLOT_STORE_STATE_UNREAD:
		sink_text(to, "The board could not read what it keeps, so this run starts "
		    "from the first values and saves nothing.\n");
		return;
	}
}

void
board_say_changes(sink_t to, const fault_image_t *image, const project_t *project,
    const smlm_slot_report_t *was, const smlm_slot_report_t *report)
{
	say_faults(to, image, project, was, report);
	if (report->store.state != was->store.state)
		say_store(to, &report->store);
}

bool
board_has_fault(const smlm_slot_report_t *report)
{
	for (uint32_t i = 0; i < report->process_count; i++) {
		const smlm_slot_process_t *const p = &report->processes[i];

		if (p->end != SMLM_SLOT_LINE_KIND_RETURNED ||
		    (p->faults != 0 && !started_again(p)))
			return (true);
	}
	return (report->app == SMLM_SLOT_APP_STATE_ESCALATED ||
	    report->left_out > 0);
}

/* ---- refusals -------------------------------------------------------------- */

static bool
is_rule(const smlm_slot_report_t *report, const char *rule)
{
	return (same_text(report->rule.untrusted, rule));
}

/* What the board calls a device of the need's kind, and its name. */
static void
say_kind(sink_t to, const project_need_t *need)
{
	static const struct {
		const char	*kind;
		const char	*noun;
	} nouns[] = { { "Pin.output", "output pin" },
	    { "Pin.input", "input pin" }, { "I2c.device", "I2C bus" },
	    { "Spi.device", "SPI bus" },
	    { "Light.row", "row of LEDs that measures light" },
	    { "Packet.messages", "radio for messages" },
	    { "Packet.voice", "radio for voices" },
	    { "Pulse.line", "pulse recorder" },
	    { "Samples.input", "microphone" },
	    { "Samples.output", "speaker" },
	    { "Stream.reader", "serial input" },
	    { "Stream.writer", "serial output" },
	    { "Touch.pad", "pad that feels a finger" } };
	const char *noun = NULL;

	for (size_t i = 0; i < sizeof(nouns) / sizeof(nouns[0]); i++)
		if (same_text(need->kind_untrusted, nouns[i].kind))
			noun = nouns[i].noun;
	if (noun != NULL) {
		sink_text(to, noun);
	} else {
		sink_text(to, "device of the kind ");
		put(to, need->kind_untrusted);
		sink_text(to, " called");
	}
	sink_text(to, " ");
	put(to, need->asked_untrusted);
}

static void
say_names(sink_t to, const smlm_slot_report_t *report)
{
	sink_text(to, report->name_count > 0 ? ". It has:" : ". It has none.");
	for (uint32_t i = 0; i < report->name_count; i++) {
		sink_text(to, " ");
		put(to, report->names[i].untrusted);
	}
}

static void
say_holder(sink_t to, const project_need_t *need, const project_need_t *holder)
{
	put(to, holder->field_untrusted);
	sink_text(to, " has ");
	put(to, holder->asked_untrusted);
	sink_text(to, " already");
	if (holder->line != 0)
		sink_numbered(to, ", on line ", holder->line, "");
	sink_text(to, same_text(need->asked_untrusted, holder->asked_untrusted) ?
	    "." : ", and the two are one pin or share a part of the chip.");
	sink_text(to, " Give each its own.");
}

/* The halves of one serial line, of which holder has the speed that stands. */
static void
say_two_speeds(sink_t to, const project_need_t *need, uint32_t baud,
    const project_need_t *holder, uint32_t held)
{
#ifdef SMLM_BOARD_SEED_OWN_SPEED
	held = baud;
#endif
	put(to, need->asked_untrusted);
	sink_text(to, " and ");
	put(to, holder->asked_untrusted);
	sink_numbered(to, " share one serial speed. This line is at ", baud,
	    " baud, and ");
	put(to, holder->field_untrusted);
	if (holder->line != 0)
		sink_numbered(to, ", on line ", holder->line, ",");
	sink_numbered(to, " is at ", held, ". Write the same on both, as ");
	put(to, need->field_untrusted);
	sink_text(to, " = { at = \"");
	put(to, need->asked_untrusted);
	sink_numbered(to, "\", baud = ", held, " }. Two parts at two speeds cannot "
	    "share them: move one to other pads.");
}

/*
 * A part of an I2C bus whose address or speed the board does not admit.  The report
 * does not say which, but a speed that no board makes is at fault by itself.
 */
static void
say_i2c_speed(sink_t to, uint32_t speed)
{
#ifndef SMLM_BOARD_SEED_BUS_SPEED
	enum { SLOW = SMLM_KINDS_LEAST_I2c_device_speed,
		FAST = SMLM_KINDS_GREATEST_I2c_device_speed };
#else
	/* Seeded fault: the two speeds exchanged. */
	enum { SLOW = SMLM_KINDS_GREATEST_I2c_device_speed,
		FAST = SMLM_KINDS_LEAST_I2c_device_speed };
#endif

	if (speed == SLOW) {
		sink_text(to, "this board admits no part with that address there.");
	} else if (speed == FAST) {
		sink_numbered(to, "this board admits no part with that address "
		    "there, or runs this bus at ", SLOW, " alone. ");
		sink_numbered(to, "Leave speed out, and it is ", SLOW, ".");
	} else {
		sink_numbered(to, "no I2C bus runs at ", speed, ". ");
		sink_numbered(to, "Leave speed out for ", SLOW, ", which every bus "
		    "and every part takes");
		sink_numbered(to, ", or write ", FAST, " where both the part and this bus do.");
	}
}

/* The refusal of a device, at the project file's line of it. */
static void
say_need(sink_t to, const project_t *project, const project_need_t *need,
    const smlm_slot_report_t *report)
{
	const project_need_t *holder = NULL;
	const char *select, *line, *trigger;
	uint32_t baud, held, speed;

	if (report->held_by == SMLM_SLOT_LINE_KIND_HOLDER)
		holder = need_of(project, report->holder);
	say_place(to, project, need->line);
	put(to, need->field_untrusted);
	if (is_of(need, "Store.") &&
	    is_rule(report, SMLM_SLOT_RULE_NO_SUCH_DEVICE)) {
		sink_text(to, ": this board keeps nothing without power. Take ");
		put(to, need->field_untrusted);
		sink_text(to, " out of the program and its line out of the project "
		    "file, or run the program on a board that keeps them.\n");
		return;
	}
	sink_text(to, " = \"");
	put(to, need->asked_untrusted);
	sink_text(to, "\": ");
	if (holder != NULL && is_rule(report, SMLM_SLOT_RULE_WHOLE) &&
	    speed_of(need, &baud) && speed_of(holder, &held)) {
		say_two_speeds(to, need, baud, holder, held);
	} else if (holder != NULL) {
		say_holder(to, need, holder);
	} else if (report->held_by == SMLM_SLOT_LINE_KIND_RESERVED) {
		sink_text(to, "the board's firmware uses it itself. Take another.");
	} else if (is_rule(report, SMLM_SLOT_RULE_NO_SUCH_DEVICE)) {
		sink_text(to, "this board has no ");
		say_kind(to, need);
		if (same_text(need->kind_untrusted, "I2c.device") &&
		    find_character(need->asked_untrusted, '/') != NULL)
			sink_text(to, " (a pair is its data pad, then its clock pad)");
		say_names(to, report);
	} else if (is_rule(report, SMLM_SLOT_RULE_MEMORY)) {
		sink_text(to, "the board has no memory left for it.");
	} else if (is_rule(report, SMLM_SLOT_RULE_VALUE) &&
	    speed_of(need, &baud)) {
		sink_numbered(to, "this board cannot make ", baud, " baud.");
	} else if (is_rule(report, SMLM_SLOT_RULE_VALUE) &&
	    is_of(need, "I2c.") && project_value(need, "speed", &speed)) {
		say_i2c_speed(to, speed);
	} else if (is_rule(report, SMLM_SLOT_RULE_END)) {
		sink_text(to, "the board does not take the end of this line, which says "
		    "what becomes of it once the program is over. The board's page says "
		    "which end to write.");
	} else if (is_rule(report, SMLM_SLOT_RULE_SELECT_END) &&
	    is_of(need, "Spi.") && (select = project_text(need, "select")) != NULL) {
		put(to, select);
		sink_text(to, " cannot be its select: the board does not hold that pin "
		    "high between two exchanges. Take another pin.");
	} else if (is_rule(report, SMLM_SLOT_RULE_CHECK) &&
	    is_of(need, "Spi.") && (select = project_text(need, "select")) != NULL) {
		put(to, select);
		sink_text(to, " cannot be its select: the board drives that pin "
		    "through a PWM unit, so its level does not change at once. Take "
		    "another pin.");
	} else if (is_rule(report, SMLM_SLOT_RULE_CHECK) && is_of(need, "Pin.")) {
		sink_text(to, "this pin selects a part on the board's SPI bus, and the "
		    "part's own line names it: { at = \"SPI\", select = \"");
		put(to, need->asked_untrusted);
		sink_text(to, "\" }.");
	} else if (is_rule(report, SMLM_SLOT_RULE_CHECK) &&
	    is_of(need, "Pulse.") && (line = project_text(need, "line")) != NULL &&
	    (trigger = project_text(need, "trigger")) != NULL) {
		put(to, line);
		sink_text(to, " and ");
		put(to, trigger);
		sink_text(to, " cannot both time pulses: one of them is out of the "
		    "recorder's reach, or the board drives it through a PWM unit. "
		    "Take another.");
	} else {
		sink_text(to, "the board does not admit what the line asks for (");
		put(to, report->rule.untrusted);
		sink_text(to, ").");
	}
	sink_text(to, "\n");
}

/* The program is too large for the board, and need is what it takes the most for. */
static void
say_device_memory(sink_t to, const project_t *project, const project_need_t *need,
    uint32_t bytes)
{
	say_place(to, project, need->line);
	put(to, need->field_untrusted);
	sink_text(to, " = \"");
	put(to, need->asked_untrusted);
	sink_numbered(to, "\": the program needs more memory than this board has, and "
	    "of what this file states, this device takes the most, ", bytes,
	    " bytes.\n");
}

/* The memory of a project that takes the most, with every process of its class. */
typedef struct largest_size {
	const project_class_t	*class;		/* NULL: there is none */
	project_size_key_t	key;
} largest_size_t;

/* Of more than floor bytes, and with stated only of the sizes that the file states. */
static largest_size_t
largest_size(const project_t *project, bool stated, uint64_t floor)
{
	largest_size_t largest = { .class = NULL };
	uint64_t most = floor;

	for (size_t i = 0; project != NULL && i < project->class_count; i++) {
		for (int k = 0; k < PROJECT_SIZES; k++) {
			const project_class_t *const c = &project->classes[i];
			const uint64_t bytes = (uint64_t)c->sizes[k].bytes *
			    c->slots;

			if (bytes > most && (!stated || c->sizes[k].line != 0)) {
				most = bytes;
				largest = (largest_size_t){ .class = c,
				    .key = (project_size_key_t)k };
			}
		}
	}
	return (largest);
}

/*
 * Whether need, the device of the program that takes the most, takes no less than any
 * size of it that its author can change: then a smaller count on its line helps most.
 */
static bool
is_largest(const fault_image_t *image, const project_t *project,
    const smlm_slot_report_t *report)
{
	const shared_heap_t *const heap = &image->heap;
	const bool shared = heap->sharing != 0;

	return (report->takes_bytes >=
	    (uint64_t)heap->least_bytes * heap->sharing &&
	    largest_size(project, shared,
	    report->takes_bytes).class == NULL);
}

/*
 * The program is too large for the board, whose load had taken the least that it
 * may of a heap that processes share.  What the build chose is no line to change,
 * and what takes less than those heaps would help little.
 */
static void
say_shared_memory(sink_t to, const fault_image_t *image, const project_t *project)
{
	const shared_heap_t *const heap = &image->heap;
	const largest_size_t size = largest_size(project, true,
	    (uint64_t)heap->least_bytes * heap->sharing);

	heap_say_unfit(to, heap);
	if (size.class != NULL) {
		sink_text(to, " A smaller ");
		sink_text(to, project_size_names[size.key]);
		sink_numbered(to, " on line ",
		    size.class->sizes[size.key].line, " of ");
		put(to, project->file_untrusted);
		sink_text(to, " may help.\n");
	} else if (heap->processes > 1) {
		sink_text(to, " With fewer processes, or a smaller number of slots, it "
		    "may fit.\n");
	} else {
		sink_text(to, " Try a board with more memory.\n");
	}
}

/*
 * The program is too large for the board.  The report has no figure, so the line is
 * that of the largest size.
 */
static void
say_memory(sink_t to, const fault_image_t *image, const project_t *project)
{
	const largest_size_t largest = largest_size(project, false, 0);
	const project_size_t *size;

	if (image->heap.sharing != 0) {
		say_shared_memory(to, image, project);
		return;
	}
	if (largest.class == NULL) {
		sink_text(to, "The program needs more memory than this board has.\n");
		return;
	}
	size = &largest.class->sizes[largest.key];
	say_place(to, project, size->line);
	sink_text(to, project_size_names[largest.key]);
	sink_numbered(to, " = ", size->bytes, ": the program needs more memory than "
	    "this board has, and this is its largest size");
	if (largest.class->slots > 1)
		sink_numbered(to, ", for each of ", largest.class->slots,
		    " processes");
	if (size->line == 0) {
		sink_text(to, ". The file leaves it out in the process ");
		put(to, largest.class->name_untrusted);
	}
	sink_text(to, ".\n");
}

/*
 * The image is one that the board's SML/M does not run.  The caller has seen that the
 * board and this smlm are of one release.
 */
static void
say_unfit(sink_t to, const smlm_slot_report_t *report)
{
	sink_text(to, "The board does not run what this smlm put on it, though both "
	    "are of SML/M ");
	put(to, report->identity.version.untrusted);
	sink_text(to, ". Please report it: ");
	put(to, report->rule.untrusted);
	sink_text(to, ".\n");
}

/* A refusal of which no line of a project file is known. */
static void
say_numbers(sink_t to, const smlm_slot_report_t *report)
{
	sink_text(to, "The board refused the program: ");
	put(to, report->rule.untrusted);
	if (report->has_need)
		sink_numbered(to, ", need ", report->need, "");
	if (report->held_by == SMLM_SLOT_LINE_KIND_HOLDER)
		sink_numbered(to, ", held by need ", report->holder, "");
	else if (report->held_by == SMLM_SLOT_LINE_KIND_RESERVED)
		sink_text(to, ", which the board's firmware uses itself");
	if (report->name_count > 0)
		say_names(to, report);
	else
		sink_text(to, ".");
	sink_text(to, "\n");
}

/* The need of the project that the refusal is of, or NULL. */
static const project_need_t *
refused_need(const project_t *project, const smlm_slot_report_t *report)
{
	return (report->has_need ? need_of(project, report->need) : NULL);
}

bool
board_does_not_run(const project_t *project, const smlm_slot_report_t *report)
{
	return (refused_need(project, report) == NULL &&
	    (is_rule(report, SMLM_SLOT_RULE_IMAGE) ||
	    is_rule(report, SMLM_SLOT_RULE_UNSUPPORTED)));
}

void
board_say_refusal(sink_t to, const fault_image_t *image, const project_t *project,
    const smlm_slot_report_t *report)
{
	const project_need_t *const need = refused_need(project, report);
	const bool memory = is_rule(report, SMLM_SLOT_RULE_MEMORY);

	if (need != NULL && (!memory || report->takes_bytes == 0))
		say_need(to, project, need, report);
	else if (need != NULL && is_largest(image, project, report))
		say_device_memory(to, project, need, report->takes_bytes);
	else if (memory)
		say_memory(to, image, project);
	else if (board_does_not_run(project, report))
		say_unfit(to, report);
	else
		say_numbers(to, report);
	sink_text(to, BOARD_RUNS_NOTHING);
}
