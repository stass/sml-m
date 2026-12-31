/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The text of a snapshot: snapshot_text.h.
 *
 * SMLM_INSPECT_SEED_ANY_SUM, SMLM_INSPECT_SEED_MISSING_UNSAID,
 * SMLM_INSPECT_SEED_ANY_IMAGE and SMLM_INSPECT_SEED_ANY_INSTRUCTIONS plant a
 * fault that the tests must catch.
 */

#include <inttypes.h>
#include <stdbool.h>
#include <string.h>

#include "container.h"
#include "fault_words.h"
#include "smlm_image.h"
#include "smlm_isa.h"
#include "smlmicro.h"
#include "snapshot.h"
#include "snapshot_text.h"
#include "source_map.h"
#include "file_sink.h"

/* A record of the snapshot: its bytes begin at at, or there is none. */
typedef struct {
	smlm_snapshot_record_kind_t	kind;
	size_t				at;
	size_t				size;
} record_t;

/*
 * What has been read so far.  engine is the snapshot's first record, its fields
 * zero where that is damaged, and app the last one that was read or that a
 * process named; app_known says which.  next_app and next_process are the numbers
 * that are to come, by the counts of the two.  image is the app's, or NULL.
 */
typedef struct {
	FILE				*to;
	const snapshot_image_t		*images;
	size_t				 image_count;
	smlm_snapshot_engine_fields_t	 engine;
	smlm_snapshot_app_fields_t	 app;
	const snapshot_image_t		*image;
	uint64_t			 next_app;
	uint64_t			 next_process;
	bool				 has_engine;
	bool				 has_app;
	bool				 app_known;
	bool				 damaged;
	bool				 missing;
	bool				 fault_callers;
} reading_t;

/*
 * The text for one record is bounded whatever the image says of its source: by
 * the longest name that is taken, and by the calls that are shown of those that a
 * place was built in.
 */
#define	NAME_MAX_BYTES	256u
#define	BUILT_IN_MAX	16u

/* Whether every name of the map is at most NAME_MAX_BYTES long. */
static bool
names_are_short(const source_map_t *map)
{
	uint64_t end, before = 0;

	for (uint32_t i = 0; i < map->name_count; i++, before = end) {
		end = smlm_snapshot_get_le(map->name_ends + (size_t)i *
		    SMLM_IMAGE_DEBUG_NAME_SIZE, SMLM_IMAGE_DEBUG_NAME_SIZE);
		if (end - before > NAME_MAX_BYTES)
			return (false);
	}
	return (true);
}

bool
snapshot_image_read(snapshot_image_t *out, const char *path_untrusted,
    const uint8_t *image, size_t size)
{
	smlm_container_t container;
	smlm_container_section_t code, debug;

	if (smlm_container_read(image, size, &container) !=
	    SMLM_CONTAINER_ACCEPTED)
		return (false);
	code = smlm_container_section(&container,
	    SMLM_IMAGE_SECTION_KIND_CODE);
	debug = smlm_container_section(&container,
	    SMLM_IMAGE_SECTION_KIND_DEBUG_METADATA);
	*out = (snapshot_image_t){ .path_untrusted = path_untrusted,
	    .code_bytes = (uint32_t)code.size,
	    .code_sum = smlm_snapshot_sum(code.bytes, code.size) };
	out->source.has_debug = source_map_read(&out->source.lines,
	    debug.bytes, debug.size) && names_are_short(&out->source.lines);
	if (!out->source.has_debug)
		out->source.lines = (source_map_t){ .run_count = 0 };
	out->lines_refused = debug.size != 0 && !out->source.has_debug;
	return (true);
}

/* ---------------------------------------------------------------- records */

static size_t
size_of(smlm_snapshot_record_kind_t kind)
{
	switch (kind) {
	case SMLM_SNAPSHOT_RECORD_KIND_ENGINE:
		return (SMLM_SNAPSHOT_ENGINE_SIZE);
	case SMLM_SNAPSHOT_RECORD_KIND_APP:
		return (SMLM_SNAPSHOT_APP_SIZE);
	case SMLM_SNAPSHOT_RECORD_KIND_PROCESS:
		return (SMLM_SNAPSHOT_PROCESS_SIZE);
	}
	return (0);
}

/* The first record that is whole at at or behind it and ends by end. */
static bool
next_record(const uint8_t *bytes, size_t at, size_t end, record_t *out)
{
	const size_t word = sizeof(uint32_t);
	uint64_t first;
	size_t size, before;

	for (; end - at >= word; at++) {
		first = smlm_snapshot_get_le(bytes + at, word);
		if (first < SMLM_SNAPSHOT_MARK ||
		    first - SMLM_SNAPSHOT_MARK > UINT8_MAX)
			continue;
		size = size_of((smlm_snapshot_record_kind_t)
		    (first - SMLM_SNAPSHOT_MARK));
		if (size == 0 || size > end - at)
			continue;
		before = size - word;
#ifndef SMLM_INSPECT_SEED_ANY_SUM
		/* Seeded fault: without this, a damaged record is shown. */
		if (smlm_snapshot_sum(bytes + at, before) !=
		    smlm_snapshot_get_le(bytes + at + before, word))
			continue;
#else
		(void)before;
#endif
		*out = (record_t){ .at = at, .size = size,
		    .kind = (smlm_snapshot_record_kind_t)
		    (first - SMLM_SNAPSHOT_MARK) };
		return (true);
	}
	return (false);
}

/* ------------------------------------------------------------------ words */

/* "1 message" or "3 messages". */
static void
put_count(FILE *to, uint32_t count, const char *what)
{
	fprintf(to, "%" PRIu32 " %s%s", count, what, count == 1 ? "" : "s");
}

/* A time in seconds, or in ticks where the snapshot does not say how long one is. */
static void
put_time(const reading_t *r, uint64_t ticks)
{
	const uint64_t hz = r->engine.tick_hz;

	if (hz == 0)
		fprintf(r->to, "%" PRIu64 " ticks", ticks);
	else
		fprintf(r->to, "%" PRIu64 ".%03" PRIu64 " s", ticks / hz,
		    ticks % hz * 1000 / hz);
}

/* Whether the numbers of operations and faults are those that this tool knows. */
static bool
same_instructions(const reading_t *r)
{
#ifdef SMLM_INSPECT_SEED_ANY_INSTRUCTIONS
	/* Seeded fault: another set's numbers are named by this one's names. */
	(void)r;
	return (true);
#else
	return (r->has_engine &&
	    r->engine.instructions == SMLM_IMAGE_MINOR_VERSION);
#endif
}

static bool
receives(uint32_t operation)
{
	return (operation == SMLM_ISA_OPCODE_RECV ||
	    operation == SMLM_ISA_OPCODE_RECVR ||
	    operation == SMLM_ISA_OPCODE_RECVBY);
}

/* What a process waits in: "waits for a message", "sleeps". */
static void
put_wait(const reading_t *r, uint32_t operation)
{
	smlm_isa_opcode_info_t info;

	if (same_instructions(r) && receives(operation))
		fputs("waits for a message", r->to);
	else if (same_instructions(r) && operation == SMLM_ISA_OPCODE_SLEEP)
		fputs("sleeps", r->to);
	else if (same_instructions(r) && operation <= UINT8_MAX &&
	    smlm_isa_opcode_lookup((uint8_t)operation, &info))
		fprintf(r->to, "waits in %s", info.mnemonic);
	else
		fprintf(r->to, "waits in operation %" PRIu32, operation);
}

/* ", 0.250 s more" or ", which is over", of a wait that ends at due. */
static void
put_due(const reading_t *r, uint64_t due)
{
	if (due == SMLM_NEVER)
		return;
	if (!r->has_engine) {
		fprintf(r->to, " until tick %" PRIu64, due);
	} else if (due > r->engine.clock) {
		fputs(", ", r->to);
		put_time(r, due - r->engine.clock);
		fputs(" more", r->to);
	} else {
		fputs(", its time over", r->to);
	}
}

static void
put_activity(const reading_t *r, const smlm_snapshot_process_fields_t *p)
{
	switch (p->activity) {
	case SMLM_SNAPSHOT_ACTIVITY_READY:
		fputs("runs or is ready to", r->to);
		return;
	case SMLM_SNAPSHOT_ACTIVITY_WAITS:
		put_wait(r, p->operation);
		put_due(r, p->due);
		return;
	case SMLM_SNAPSHOT_ACTIVITY_STARTS:
		fputs("starts, and has run nothing yet", r->to);
		return;
	case SMLM_SNAPSHOT_ACTIVITY_STOPPED:
		fputs("no process runs in its place", r->to);
		return;
	case SMLM_SNAPSHOT_ACTIVITY_RESTARTING:
		fputs("is to start again", r->to);
		put_due(r, p->due);
		return;
	}
	fprintf(r->to, "does what this tool has no name for (%" PRIu32 ")",
	    p->activity);
}

static void
put_app_state(FILE *to, uint32_t state)
{
	switch (state) {
	case SMLM_APP_ADMITTED:
		fputs("loaded and not started", to);
		return;
	case SMLM_APP_RUNNING:
		fputs("running", to);
		return;
	case SMLM_APP_RESTARTING:
		fputs("starting again whole", to);
		return;
	case SMLM_APP_STOPPED:
		fputs("stopped", to);
		return;
	case SMLM_APP_ESCALATED:
		fputs("stopped by the engine, since it could not be started "
		    "again", to);
		return;
	}
	fprintf(to, "in a state that this tool has no name for (%" PRIu32 ")",
	    state);
}

/* ----------------------------------------------------------------- places */

static void
put_source(FILE *to, const source_place_t *place)
{
	put_untrusted(to, (untrusted_text_t){ place->function.untrusted,
	    place->function.length });
	fputs(", ", to);
	put_untrusted(to, (untrusted_text_t){ place->file.untrusted,
	    place->file.length });
	fprintf(to, ":%" PRIu32 "\n", place->line);
}

/*
 * A line with how, "at" or "called from", and the place of the code's byte at, and
 * one more for each call that this code was built in place of.  An offset, where
 * no image names the place or the code has no such byte.
 */
static void
put_place(const reading_t *r, const char *how, uint32_t shown, uint32_t at)
{
	const source_map_t *lines;
	source_place_t place;

	fprintf(r->to, "    %s ", how);
	if (r->image != NULL && at < r->image->code_bytes &&
	    source_map_at(&r->image->source.lines, at, &place)) {
		lines = &r->image->source.lines;
		put_source(r->to, &place);
		for (uint32_t i = 0; source_map_entered_at(lines, &place,
		    &place); i++) {
			if (i == BUILT_IN_MAX) {
				fputs("    called from more places than are "
				    "shown\n", r->to);
				break;
			}
			fputs("    called from ", r->to);
			put_source(r->to, &place);
		}
		return;
	}
	fprintf(r->to, "code offset %" PRIu32 "\n", shown);
}

/* Reads the count places at in, of which those behind the last are 0. */
static uint32_t
places_of(const uint8_t *in, uint32_t count, uint32_t *out)
{
	uint32_t found = 0;

	for (; found < count; found++) {
		out[found] = (uint32_t)smlm_snapshot_get_le(
		    in + found * sizeof(uint32_t), sizeof(uint32_t));
		if (out[found] == 0)
			break;
	}
	return (found);
}

/* A caller goes on behind its call, whose last byte is the one before. */
static void
put_callers(const reading_t *r, const uint32_t *callers, uint32_t count)
{
	for (uint32_t i = 0; i < count; i++)
		put_place(r, "called from", callers[i], callers[i] - 1);
}

/* -------------------------------------------------------------- a process */

static void
put_use(const reading_t *r, const smlm_snapshot_process_fields_t *p)
{
	FILE *const to = r->to;

	fprintf(to, "    stack %" PRIu32 " of %" PRIu32 " words and the running "
	    "function's own", p->stack_used, p->stack_words);
	if (p->heap_words != 0) {
		fprintf(to, ", heap %" PRIu32 " of %" PRIu32 " words after ",
		    p->heap_used, p->heap_words);
		put_count(to, p->collections, "collection");
	}
	fputc('\n', to);
}

static void
put_mailbox(const reading_t *r, const smlm_snapshot_process_fields_t *p)
{
	FILE *const to = r->to;

	if (p->mailbox_words == 0 && p->registrations == 0)
		return;
	fputs("    mailbox: ", to);
	put_count(to, p->messages, "message");
	fprintf(to, " in %" PRIu32 " of %" PRIu32 " words", p->mailbox_used,
	    p->mailbox_words);
	if (p->registrations != 0 || p->fired != 0) {
		fputs(", ", to);
		put_count(to, p->registrations, "registration");
		fprintf(to, " of which %" PRIu32 " fired", p->fired);
	}
	if (p->oldest != SMLM_NEVER) {
		fputs(", the oldest for ", to);
		put_time(r, p->oldest);
	}
	fputc('\n', to);
}

static void
put_fault(reading_t *r, const smlm_snapshot_process_fields_t *p)
{
	uint32_t callers[SMLM_SNAPSHOT_FAULT_CALLERS];
	const uint32_t count = places_of(p->fault_callers,
	    SMLM_SNAPSHOT_FAULT_CALLERS, callers);
	const fault_image_t none = { .has_debug = false };
	const bool in_code = r->image != NULL &&
	    p->fault_place < r->image->code_bytes;
	smlm_isa_fault_info_t info;
	char number[sizeof("number 4294967295")];
	fault_told_t told = { .process = p->process,
		.class_number = p->class_index, .offset = p->fault_place,
		.callers = callers, .caller_count = count };

	if (same_instructions(r) && p->fault <= UINT8_MAX &&
	    smlm_isa_fault_lookup((uint8_t)p->fault, &info)) {
		told.name_untrusted = info.name;
	} else {
		snprintf(number, sizeof(number), "number %" PRIu32, p->fault);
		told.name_untrusted = number;
	}
	fputs("    ", r->to);
	fault_say(file_sink(r->to), in_code ? &r->image->source : &none, NULL, &told);
	fputc('\n', r->to);
	put_callers(r, callers, count);
	r->fault_callers = r->fault_callers || count != 0;
}

static void
put_end(reading_t *r, const smlm_snapshot_process_fields_t *p)
{
	FILE *const to = r->to;

	if (p->restarts != 0) {
		fputs("    started again ", to);
		put_count(to, p->restarts, "time");
		fputc('\n', to);
	}
	/* One alone that is the last end is told of below. */
	if (p->faults > (p->end == SMLM_END_FAULTED ? 1u : 0u))
		fprintf(to, "    %" PRIu32 " process%s of this place ended by a "
		    "fault\n", p->faults, p->faults == 1 ? "" : "es");
	switch (p->end) {
	case SMLM_END_NONE:
		return;
	case SMLM_END_FAULTED:
		put_fault(r, p);
		break;
	case SMLM_END_RETURNED:
		fputs("    the last process here came to its end\n", to);
		break;
	case SMLM_END_STOPPED:
		fputs("    the last process here was stopped with its app\n",
		    to);
		break;
	default:
		fprintf(to, "    the last process here ended in a way that this "
		    "tool has no name for (%" PRIu32 ")\n", p->end);
		break;
	}
	if (p->discarded != 0) {
		fputs("    it left ", to);
		put_count(to, p->discarded, "item");
		fputs(" in its mailbox\n", to);
	}
}

static void
put_process(reading_t *r, const smlm_snapshot_process_fields_t *p)
{
	uint32_t callers[SMLM_SNAPSHOT_CALLERS];
	const uint32_t count = places_of(p->callers, SMLM_SNAPSHOT_CALLERS,
	    callers);
	const bool placed = p->activity == SMLM_SNAPSHOT_ACTIVITY_READY ||
	    p->activity == SMLM_SNAPSHOT_ACTIVITY_WAITS;

	fprintf(r->to, "  process %" PRIu32 ", class %" PRIu32 ": ",
	    p->process, p->class_index);
	put_activity(r, p);
	fputc('\n', r->to);
	if (placed) {
		put_place(r, "at", p->place, p->place);
		put_callers(r, callers, count);
		if (p->frames != count) {
			fputs("    ", r->to);
			put_count(r->to, p->frames, "caller");
			fprintf(r->to, " in all: the innermost %d are shown, "
			    "a run of equal ones as one\n",
			    SMLM_SNAPSHOT_CALLERS);
		}
		put_use(r, p);
	}
	put_mailbox(r, p);
	put_end(r, p);
}

/* ------------------------------------------------------------ the reading */

/* Says that what number from to but not up to is not in the snapshot. */
static void
put_missing(reading_t *r, const char *what, uint64_t from, uint64_t up_to)
{
#ifndef SMLM_INSPECT_SEED_MISSING_UNSAID
	if (from >= up_to)
		return;
	r->missing = true;
	if (up_to - from == 1)
		fprintf(r->to, "%s %" PRIu64 " is missing\n", what, from);
	else
		fprintf(r->to, "%s %" PRIu64 " to %" PRIu64 " are missing\n", what,
		    from, up_to - 1);
#else
	/* Seeded fault: what is missing is passed over in silence. */
	(void)r, (void)what, (void)from, (void)up_to;
#endif
}

/* The processes that the app before is to have and that did not come. */
static void
end_app(reading_t *r)
{
	if (r->has_app && r->app_known)
		put_missing(r, "  process", r->next_process,
		    r->app.processes);
	r->has_app = false;
}

/* The app with the number comes next, known or by the word of a process. */
static void
begin_app(reading_t *r, uint32_t number)
{
	end_app(r);
	put_missing(r, "app", r->next_app, number);
	r->next_app = (uint64_t)number + 1;
	r->next_process = 0;
	r->has_app = true;
	r->image = NULL;
}

/* The first image from the given one on that has the app's code, or NULL. */
static const snapshot_image_t *
find_image(const reading_t *r, size_t from)
{
	for (size_t i = from; i < r->image_count; i++) {
#ifndef SMLM_INSPECT_SEED_ANY_IMAGE
		if (r->images[i].code_bytes != r->app.code_bytes ||
		    r->images[i].code_sum != r->app.code_sum)
			continue;
#endif
		/* Seeded fault: the first image names the lines of every app. */
		return (&r->images[i]);
	}
	return (NULL);
}

/* Which image the app runs, and any other that has the same code. */
static void
put_image(const reading_t *r)
{
	const snapshot_image_t *other = r->image;
	FILE *const to = r->to;

	if (r->image == NULL) {
		fprintf(to, "  runs code of %" PRIu32 " bytes, which is none of "
		    "the images given\n", r->app.code_bytes);
		return;
	}
	fputs("  runs ", to);
	put_untrusted(to, untrusted_string(r->image->path_untrusted));
	if (r->image->lines_refused)
		fputs(", whose lines of the source cannot be read", to);
	else if (!r->image->source.has_debug)
		fputs(", which was built without the lines of its source", to);
	fputc('\n', to);
	while ((other = find_image(r, (size_t)(other - r->images) + 1)) !=
	    NULL) {
		fputs("  or ", to);
		put_untrusted(to, untrusted_string(other->path_untrusted));
		fputs(", which has the same code; the lines are those of the "
		    "first\n", to);
	}
}

static void
read_app(reading_t *r, const uint8_t *in)
{
	FILE *const to = r->to;
	smlm_snapshot_app_fields_t app;

	smlm_snapshot_get_app(in, &app);
	begin_app(r, app.app);
	r->app = app;
	r->app_known = true;
	r->image = find_image(r, 0);
	fprintf(to, "app %" PRIu32 ": ", app.app);
	put_app_state(to, app.state);
	fprintf(to, ", %" PRIu32 " process%s", app.processes,
	    app.processes == 1 ? "" : "es");
	if (app.quiet == 0)
		fputs(", with cleanup still to do", to);
	fputc('\n', to);
	put_image(r);
}

static void
read_process(reading_t *r, const uint8_t *in)
{
	smlm_snapshot_process_fields_t p;

	smlm_snapshot_get_process(in, &p);
	if (!r->has_app || r->app.app != p.app) {
		begin_app(r, p.app);
		r->app = (smlm_snapshot_app_fields_t){ .app = p.app };
		r->app_known = false;
		fprintf(r->to, "app %" PRIu32 ": its own record is missing\n",
		    p.app);
	}
	put_missing(r, "  process", r->next_process, p.process);
	r->next_process = (uint64_t)p.process + 1;
	put_process(r, &p);
}

static void
read_engine(reading_t *r, const uint8_t *in)
{
	smlm_snapshot_get_engine(in, &r->engine);
	r->has_engine = true;
	fputs("snapshot at ", r->to);
	put_time(r, r->engine.clock);
	fputs(" on the engine's clock: ", r->to);
	put_count(r->to, r->engine.apps, "app");
	fputc('\n', r->to);
	if (!same_instructions(r))
		fprintf(r->to, "its firmware has instruction set %" PRIu32
		    " and this tool knows %d: operations and faults are "
		    "numbers\n", r->engine.instructions,
		    SMLM_IMAGE_MINOR_VERSION);
}

static void
put_damage(reading_t *r, size_t from, size_t up_to)
{
	if (from == up_to)
		return;
	r->damaged = true;
	fprintf(r->to, "bytes %zu to %zu are damaged and not shown\n", from,
	    up_to - 1);
}

/* What was left out for want of room, and what of the file is not read. */
static void
put_rest(reading_t *r, size_t at, size_t end, size_t size)
{
	const smlm_snapshot_engine_fields_t *const e = &r->engine;

	if (r->fault_callers)
		fprintf(r->to, "of a fault the innermost %d callers are kept, a "
		    "run of equal ones as one\n", SMLM_SNAPSHOT_FAULT_CALLERS);
	if (!r->has_engine) {
		r->damaged = true;
		fputs("the first record of the snapshot is missing, so nobody "
		    "can tell what else is\n", r->to);
		return;
	}
	put_missing(r, "app", r->next_app, (uint64_t)e->apps + 1);
	if (e->whole > e->bytes)
		fprintf(r->to, "the buffer held %" PRIu32 " of the %" PRIu32
		    " bytes: the rest was left out\n", e->bytes, e->whole);
	else if (r->missing)
		r->damaged = true;
	if (end < size)
		fprintf(r->to, "%zu bytes behind the snapshot are not read\n",
		    size - end);
	if (e->bytes > end - at) {
		r->damaged = true;
		fprintf(r->to, "the snapshot has %zu bytes more than are "
		    "here\n", (size_t)e->bytes - (end - at));
	}
}

/*
 * Whether the bytes begin as a snapshot of another format does, whose first
 * record may have another size than this one's.
 */
static bool
of_another_format(const uint8_t *bytes, size_t size)
{
	return (size >= SMLM_SNAPSHOT_ENGINE_FORMAT_OFFSET +
	    SMLM_SNAPSHOT_ENGINE_FORMAT_SIZE &&
	    smlm_snapshot_get_le(bytes, SMLM_SNAPSHOT_ENGINE_KIND_SIZE) ==
	    (SMLM_SNAPSHOT_MARK | SMLM_SNAPSHOT_RECORD_KIND_ENGINE) &&
	    smlm_snapshot_get_le(bytes + SMLM_SNAPSHOT_ENGINE_FORMAT_OFFSET,
	    SMLM_SNAPSHOT_ENGINE_FORMAT_SIZE) != SMLM_SNAPSHOT_FORMAT);
}

snapshot_told_t
snapshot_text(FILE *to, const uint8_t *bytes, size_t size,
    const snapshot_image_t *images, size_t image_count)
{
	reading_t r = { .to = to, .images = images,
	    .image_count = image_count, .next_app = 1 };
	size_t begin = 0, at = 0, end = size;
	record_t record;

	if (!next_record(bytes, 0, size, &record))
		return (of_another_format(bytes, size) ?
		    SNAPSHOT_OF_ANOTHER_FORMAT : SNAPSHOT_NONE);
	if (record.kind == SMLM_SNAPSHOT_RECORD_KIND_ENGINE &&
	    of_another_format(bytes + record.at, record.size))
		return (SNAPSHOT_OF_ANOTHER_FORMAT);
	do {
		/* A second snapshot is not read as a part of the first. */
		if (record.kind == SMLM_SNAPSHOT_RECORD_KIND_ENGINE &&
		    (r.has_engine || r.next_app != 1)) {
			end = record.at;
			break;
		}
		put_damage(&r, at, record.at);
		at = record.at + record.size;
		switch (record.kind) {
		case SMLM_SNAPSHOT_RECORD_KIND_ENGINE:
			read_engine(&r, bytes + record.at);
			begin = record.at;
			if (r.engine.bytes >= record.size &&
			    r.engine.bytes < size - begin)
				end = begin + r.engine.bytes;
			break;
		case SMLM_SNAPSHOT_RECORD_KIND_APP:
			read_app(&r, bytes + record.at);
			break;
		case SMLM_SNAPSHOT_RECORD_KIND_PROCESS:
			read_process(&r, bytes + record.at);
			break;
		}
	} while (next_record(bytes, at, end, &record));
	put_damage(&r, at, end);
	end_app(&r);
	put_rest(&r, begin, end, size);
	return (r.damaged ? SNAPSHOT_TOLD_IN_PART : SNAPSHOT_TOLD);
}
