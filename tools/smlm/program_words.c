/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a report says of the program on the board, in the words of its project
 * file where smlm built the program from one: that it runs, each fault, and
 * each refusal.  Text from a board or from a project goes through the escaping
 * funnel.
 */

#include <inttypes.h>
#include <string.h>

#include "board.h"
#include "section_file.h"
#include "slot_rules.h"
#include "smlm_kind_I2c_device.h"

static void
put(FILE *to, const char *text)
{
#ifdef SMLM_BOARD_SEED_RAW_NAME
	fputs(text, to);
#else
	put_untrusted(to, untrusted_string(text));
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
say_place(FILE *to, const project_t *project, uint32_t line)
{
	put(to, project->file_untrusted);
	if (line != 0)
		fprintf(to, ":%" PRIu32, line);
	fputs(": ", to);
}

/* ---- a program that runs --------------------------------------------------- */

/* Whether the need's kind is one of a structure, whose name ends in its dot. */
static bool
is_of(const project_need_t *need, const char *structure)
{
	return (strncmp(need->kind_untrusted, structure,
	    strlen(structure)) == 0);
}

/*
 * Whether the need is of the radio, which no line of the project file names a
 * device for.
 */
static bool
is_radio(const project_need_t *need)
{
	return (is_of(need, "Bluetooth."));
}

/* The speed of the need's device, if it is a half of a serial line. */
static bool
speed_of(const project_need_t *need, uint32_t *baud)
{
	return (is_of(need, "Stream.") && project_value(need, "baud", baud));
}

void
board_say_running(FILE *to, const board_program_t *program)
{
	const project_t *const project = program->project;
	bool named = false;

	fputs("Running. ", to);
	for (size_t i = 0; project != NULL && i < project->need_count; i++) {
		if (is_radio(&project->needs[i]))
			continue;
		fputs(named ? ", " : "", to);
		put(to, project->needs[i].field_untrusted);
		fputs(" is ", to);
		put(to, project->needs[i].asked_untrusted);
		named = true;
	}
	fputs(named ? ". " : "", to);
	fputs(program->one_start ? "It runs until the watch restarts, which its "
	    "button does, held for longer than the buzz.\n" :
	    "It starts by itself whenever the board has power.\n", to);
	if (project != NULL)
		fputs("Ctrl-C ends this command and leaves the program "
		    "running.\n", to);
}

/* ---- what it says ----------------------------------------------------------- */

void
board_say_said(FILE *to, const board_program_t *program,
    const smlm_slot_said_t *said, text_news_t news)
{
	const smlm_slot_said_text_t *const text = &said->text;

	text_say_news(to, news);
	if (said->kind == SMLM_SLOT_LINE_KIND_TEXT)
		text_say(to, &program->faults, program->project, said->slot,
		    (untrusted_text_t){ (const char *)text->untrusted,
		    text->count }, said->cut);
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
say_fault(FILE *to, const board_program_t *program, const smlm_slot_process_t *p,
    uint32_t given_heap_bytes)
{
	const fault_told_t fault = { .name_untrusted = p->fault.untrusted,
	    .process = p->slot, .class_number = p->class_number,
	    .offset = p->offset, .callers = p->callers,
	    .caller_count = p->caller_count,
	    .given_heap_bytes = given_heap_bytes };

	fault_say(to, &program->faults, program->project, &fault);
	if (p->state == SMLM_SLOT_PROCESS_STATE_RESTARTING ||
	    (p->state == SMLM_SLOT_PROCESS_STATE_LIVE && started_again(p)))
		fprintf(to, " It starts again; %" PRIu32 " so far.",
		    p->restarts);
	fputc('\n', to);
	fault_say_more(to, &program->faults, program->project, &fault);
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
	    strcmp(is->fault.untrusted, was->fault.untrusted) != 0)));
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

void
board_say_faults(FILE *to, const board_program_t *program,
    const smlm_slot_report_t *was, const smlm_slot_report_t *report)
{
	for (uint32_t i = 0; i < report->process_count; i++) {
		const smlm_slot_process_t *const p = &report->processes[i];
		const uint32_t fresh = p->faults - counted(was, p);
		const uint32_t kept = p->end == SMLM_SLOT_LINE_KIND_FAULTED;

		if (fresh > kept)
			fault_say_unknown(to, program->project, &(fault_told_t){
			    .process = p->slot, .class_number = p->class_number,
			    .started_again = started_again(p) },
			    fresh - kept);
		if (kept != 0 && fresh != 0)
			say_fault(to, program, p, report->given_heap_bytes);
	}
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
	return (strcmp(report->rule.untrusted, rule) == 0);
}

/* What the board calls a device of the need's kind, and its name. */
static void
say_kind(FILE *to, const project_need_t *need)
{
	static const struct {
		const char	*kind;
		const char	*noun;
	} nouns[] = { { "Pin.output", "output pin" },
	    { "Pin.input", "input pin" }, { "I2c.device", "I2C bus" },
	    { "Spi.device", "SPI bus" },
	    { "Pulse.line", "pulse recorder" },
	    { "Stream.reader", "serial input" },
	    { "Stream.writer", "serial output" } };
	const char *noun = NULL;

	for (size_t i = 0; i < sizeof(nouns) / sizeof(nouns[0]); i++)
		if (strcmp(need->kind_untrusted, nouns[i].kind) == 0)
			noun = nouns[i].noun;
	if (noun != NULL) {
		fputs(noun, to);
	} else {
		fputs("device of the kind ", to);
		put(to, need->kind_untrusted);
		fputs(" called", to);
	}
	fputc(' ', to);
	put(to, need->asked_untrusted);
}

static void
say_names(FILE *to, const smlm_slot_report_t *report)
{
	fputs(report->name_count > 0 ? ". It has:" : ". It has none.", to);
	for (uint32_t i = 0; i < report->name_count; i++) {
		fputc(' ', to);
		put(to, report->names[i].untrusted);
	}
}

static void
say_holder(FILE *to, const project_need_t *need, const project_need_t *holder)
{
	put(to, holder->field_untrusted);
	fputs(" has ", to);
	put(to, holder->asked_untrusted);
	fputs(" already", to);
	if (holder->line != 0)
		fprintf(to, ", on line %" PRIu32, holder->line);
	fputs(strcmp(need->asked_untrusted, holder->asked_untrusted) == 0 ?
	    "." : ", and the two are one pin or share a part of the chip.", to);
	fputs(" Give each its own.", to);
}

/* The halves of one serial line, of which holder has the speed that stands. */
static void
say_two_speeds(FILE *to, const project_need_t *need, uint32_t baud,
    const project_need_t *holder, uint32_t held)
{
#ifdef SMLM_BOARD_SEED_OWN_SPEED
	held = baud;
#endif
	put(to, need->asked_untrusted);
	fputs(" and ", to);
	put(to, holder->asked_untrusted);
	fprintf(to, " share one serial speed. This line is at %" PRIu32
	    " baud, and ", baud);
	put(to, holder->field_untrusted);
	if (holder->line != 0)
		fprintf(to, ", on line %" PRIu32 ",", holder->line);
	fprintf(to, " is at %" PRIu32 ". Write the same on both, as ", held);
	put(to, need->field_untrusted);
	fputs(" = { at = \"", to);
	put(to, need->asked_untrusted);
	fprintf(to, "\", baud = %" PRIu32 " }. Two parts at two speeds cannot "
	    "share them: move one to other pads.", held);
}

/*
 * A part of an I2C bus whose address or speed the board does not admit.  The report
 * does not say which, but a speed that no board makes is at fault by itself.
 */
static void
say_i2c_speed(FILE *to, uint32_t speed)
{
#ifndef SMLM_BOARD_SEED_BUS_SPEED
	enum { SLOW = SMLM_KINDS_LEAST_I2c_device_speed,
		FAST = SMLM_KINDS_GREATEST_I2c_device_speed };
#else
	/* Seeded fault: the two speeds exchanged. */
	enum { SLOW = SMLM_KINDS_GREATEST_I2c_device_speed,
		FAST = SMLM_KINDS_LEAST_I2c_device_speed };
#endif

	if (speed == SLOW)
		fputs("this board admits no part with that address there.", to);
	else if (speed == FAST)
		fprintf(to, "this board admits no part with that address there, or "
		    "runs this bus at %d alone. Leave speed out, and it is %d.",
		    SLOW, SLOW);
	else
		fprintf(to, "no I2C bus runs at %" PRIu32 ". Leave speed out for %d, "
		    "which every bus and every part takes, or write %d where both "
		    "the part and this bus do.", speed, SLOW, FAST);
}

/* The refusal of a device, at the project file's line of it. */
static void
say_need(FILE *to, const project_t *project, const project_need_t *need,
    const smlm_slot_report_t *report)
{
	const project_need_t *holder = NULL;
	const char *select, *line, *trigger;
	uint32_t baud, held, speed;

	if (report->held_by == SMLM_SLOT_LINE_KIND_HOLDER)
		holder = need_of(project, report->holder);
	say_place(to, project, need->line);
	put(to, need->field_untrusted);
	fputs(" = \"", to);
	put(to, need->asked_untrusted);
	fputs("\": ", to);
	if (holder != NULL && is_rule(report, SMLM_SLOT_RULE_WHOLE) &&
	    speed_of(need, &baud) && speed_of(holder, &held)) {
		say_two_speeds(to, need, baud, holder, held);
	} else if (holder != NULL) {
		say_holder(to, need, holder);
	} else if (report->held_by == SMLM_SLOT_LINE_KIND_RESERVED) {
		fputs("the board's firmware uses it itself. Take another.", to);
	} else if (is_rule(report, SMLM_SLOT_RULE_NO_SUCH_DEVICE)) {
		fputs("this board has no ", to);
		say_kind(to, need);
		if (strcmp(need->kind_untrusted, "I2c.device") == 0 &&
		    strchr(need->asked_untrusted, '/') != NULL)
			fputs(" (a pair is its data pad, then its clock pad)",
			    to);
		say_names(to, report);
	} else if (is_rule(report, SMLM_SLOT_RULE_MEMORY)) {
		fputs("the board has no memory left for it.", to);
	} else if (is_rule(report, SMLM_SLOT_RULE_VALUE) &&
	    speed_of(need, &baud)) {
		fprintf(to, "this board cannot make %" PRIu32 " baud.", baud);
	} else if (is_rule(report, SMLM_SLOT_RULE_VALUE) &&
	    is_of(need, "I2c.") && project_value(need, "speed", &speed)) {
		say_i2c_speed(to, speed);
	} else if (is_rule(report, SMLM_SLOT_RULE_END)) {
		fputs("the board does not take the end of this line, which says what "
		    "becomes of it once the program is over. The board's page says "
		    "which end to write.", to);
	} else if (is_rule(report, SMLM_SLOT_RULE_SELECT_END) &&
	    is_of(need, "Spi.") && (select = project_text(need, "select")) != NULL) {
		put(to, select);
		fputs(" cannot be its select: the board does not hold that pin high "
		    "between two exchanges. Take another pin.", to);
	} else if (is_rule(report, SMLM_SLOT_RULE_CHECK) &&
	    is_of(need, "Spi.") && (select = project_text(need, "select")) != NULL) {
		put(to, select);
		fputs(" cannot be its select: the board drives that pin through "
		    "a PWM unit, so its level does not change at once. Take "
		    "another pin.", to);
	} else if (is_rule(report, SMLM_SLOT_RULE_CHECK) && is_of(need, "Pin.")) {
		fputs("this pin selects a part on the board's SPI bus, and the "
		    "part's own line names it: { at = \"SPI\", select = \"", to);
		put(to, need->asked_untrusted);
		fputs("\" }.", to);
	} else if (is_rule(report, SMLM_SLOT_RULE_CHECK) &&
	    is_of(need, "Pulse.") && (line = project_text(need, "line")) != NULL &&
	    (trigger = project_text(need, "trigger")) != NULL) {
		put(to, line);
		fputs(" and ", to);
		put(to, trigger);
		fputs(" cannot both time pulses: one of them is out of the "
		    "recorder's reach, or the board drives it through a PWM unit. "
		    "Take another.", to);
	} else {
		fputs("the board does not admit what the line asks for (", to);
		put(to, report->rule.untrusted);
		fputs(").", to);
	}
	fputc('\n', to);
}

/* The program is too large for the board, and need is what it takes the most for. */
static void
say_device_memory(FILE *to, const project_t *project, const project_need_t *need,
    uint32_t bytes)
{
	say_place(to, project, need->line);
	put(to, need->field_untrusted);
	fputs(" = \"", to);
	put(to, need->asked_untrusted);
	fprintf(to, "\": the program needs more memory than this board has, and "
	    "of what this file states, this device takes the most, %" PRIu32
	    " bytes.\n", bytes);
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
is_largest(const board_program_t *program, const smlm_slot_report_t *report)
{
	const shared_heap_t *const heap = &program->faults.heap;
	const bool shared = heap->sharing != 0;

	return (report->takes_bytes >=
	    (uint64_t)heap->least_bytes * heap->sharing &&
	    largest_size(program->project, shared,
	    report->takes_bytes).class == NULL);
}

/*
 * The program is too large for the board, whose load had taken the least that it
 * may of a heap that processes share.  What the build chose is no line to change,
 * and what takes less than those heaps would help little.
 */
static void
say_shared_memory(FILE *to, const board_program_t *program)
{
	const shared_heap_t *const heap = &program->faults.heap;
	const largest_size_t size = largest_size(program->project, true,
	    (uint64_t)heap->least_bytes * heap->sharing);

	heap_say_unfit(to, heap);
	if (size.class != NULL) {
		fprintf(to, " A smaller %s on line %" PRIu32 " of ",
		    project_size_names[size.key],
		    size.class->sizes[size.key].line);
		put(to, program->project->file_untrusted);
		fputs(" may help.\n", to);
	} else if (heap->processes > 1) {
		fputs(" With fewer processes, or a smaller number of slots, it may "
		    "fit.\n", to);
	} else {
		fputs(" Try a board with more memory.\n", to);
	}
}

/*
 * The program is too large for the board.  The report has no figure, so the line is
 * that of the largest size.
 */
static void
say_memory(FILE *to, const board_program_t *program)
{
	const project_t *const project = program->project;
	const largest_size_t largest = largest_size(project, false, 0);
	const project_size_t *size;

	if (program->faults.heap.sharing != 0) {
		say_shared_memory(to, program);
		return;
	}
	if (largest.class == NULL) {
		fputs("The program needs more memory than this board has.\n",
		    to);
		return;
	}
	size = &largest.class->sizes[largest.key];
	say_place(to, project, size->line);
	fprintf(to, "%s = %" PRIu32 ": the program needs more memory than this "
	    "board has, and this is its largest size",
	    project_size_names[largest.key], size->bytes);
	if (largest.class->slots > 1)
		fprintf(to, ", for each of %" PRIu32 " processes",
		    largest.class->slots);
	if (size->line == 0) {
		fputs(". The file leaves it out in the process ", to);
		put(to, largest.class->name_untrusted);
	}
	fputs(".\n", to);
}

/* The image is one that the board's SMLMicro does not run. */
static void
say_unfit(FILE *to, const smlm_slot_report_t *report, const board_chip_t *chip,
    const char *release)
{
	if (strcmp(report->identity.version.untrusted, release) != 0) {
		board_say_releases(to, &report->identity, chip, release);
		return;
	}
	fputs("The board does not run what this smlm put on it, though both "
	    "are of SMLMicro ", to);
	fputs(release, to);
	fputs(". Please report it: ", to);
	put(to, report->rule.untrusted);
	fputs(".\n", to);
}

/* A refusal of which no line of a project file is known. */
static void
say_numbers(FILE *to, const smlm_slot_report_t *report)
{
	fputs("The board refused the program: ", to);
	put(to, report->rule.untrusted);
	if (report->has_need)
		fprintf(to, ", need %" PRIu32, report->need);
	if (report->held_by == SMLM_SLOT_LINE_KIND_HOLDER)
		fprintf(to, ", held by need %" PRIu32, report->holder);
	else if (report->held_by == SMLM_SLOT_LINE_KIND_RESERVED)
		fputs(", which the board's firmware uses itself", to);
	if (report->name_count > 0)
		say_names(to, report);
	else
		fputc('.', to);
	fputc('\n', to);
}

void
board_say_refusal(FILE *to, const board_program_t *program,
    const smlm_slot_report_t *report, const board_chip_t *chip, const char *release)
{
	const project_t *const project = program->project;
	const project_need_t *const need = report->has_need ?
	    need_of(project, report->need) : NULL;
	const bool memory = is_rule(report, SMLM_SLOT_RULE_MEMORY);

	if (need != NULL && (!memory || report->takes_bytes == 0))
		say_need(to, project, need, report);
	else if (need != NULL && is_largest(program, report))
		say_device_memory(to, project, need, report->takes_bytes);
	else if (memory)
		say_memory(to, program);
	else if (is_rule(report, SMLM_SLOT_RULE_IMAGE) ||
	    is_rule(report, SMLM_SLOT_RULE_UNSUPPORTED))
		say_unfit(to, report, chip, release);
	else
		say_numbers(to, report);
	fputs("The board runs no program until this is put right.\n", to);
}
