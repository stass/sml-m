/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <inttypes.h>
#include <string.h>

#include "admission.h"
#include "container.h"
#include "fault_words.h"
#include "load.h"
#include "section_file.h"
#include "smlm_image.h"
#include "smlm_isa.h"

static void
put_name(FILE *to, source_name_t name)
{
#ifndef SMLM_BOARD_SEED_RAW_SOURCE_NAME
	put_untrusted(to, (untrusted_text_t){ name.untrusted, name.length });
#else
	fwrite(name.untrusted, 1, name.length, to);
#endif
}

/* ---- the image ------------------------------------------------------------- */

void
fault_image_read(fault_image_t *out, const uint8_t *image, size_t size)
{
	const smlm_container_section_t *debug, *quotas;
	smlm_container_t container;

	*out = (fault_image_t){ .has_debug = false };
	if (smlm_container_read(image, size, &container) !=
	    SMLM_CONTAINER_ACCEPTED)
		return;
	quotas = &container.sections[
	    SMLM_IMAGE_SECTION_KIND_NEEDS_QUOTAS_AND_PROCESS_CLASSES - 1];
	if (SMLM_IMAGE_APP_QUOTA_SIZE + (uint64_t)container.process_classes *
	    SMLM_IMAGE_PROCESS_CLASS_SIZE <= quotas->size) {
		out->quotas = quotas->bytes;
		out->class_count = container.process_classes;
		shared_heap_read(&out->heap, out->quotas, out->class_count);
	}
	debug = &container.sections[SMLM_IMAGE_SECTION_KIND_DEBUG_METADATA - 1];
	out->has_debug = container.debug;
	if (container.debug)
		(void)source_map_read(&out->lines, debug->bytes, debug->size);
}

/* ---- the fault ------------------------------------------------------------- */

static smlm_isa_fault_t
fault_of(const char *name)
{
#define	SAME_NAME(enumerator, text)					\
	if (strcmp(name, #text) == 0)					\
		return (enumerator);
	SMLM_ISA_FAULT_LIST(SAME_NAME)
#undef SAME_NAME
	return (0);
}

/* What a process did, or NULL for a name of no fault. */
static const char *
what_it_did(const char *name)
{
	switch (fault_of(name)) {
	case SMLM_ISA_FAULT_OVERFLOW:
		return ("a number left the range of its type (Overflow)");
	case SMLM_ISA_FAULT_DIVIDE_BY_ZERO:
		return ("it divided by zero (DivideByZero)");
	case SMLM_ISA_FAULT_BOUNDS:
		return ("it went past the end of something (Bounds)");
	case SMLM_ISA_FAULT_REGION_LIMIT:
		return ("a region was full (RegionLimit)");
	case SMLM_ISA_FAULT_HEAP_LIMIT:
		return ("it ran out of memory (HeapLimit)");
	case SMLM_ISA_FAULT_OBJECT_TOO_LARGE:
		return ("it made a value that is too large (ObjectTooLarge)");
	case SMLM_ISA_FAULT_STACK_LIMIT:
		return ("it ran out of stack (StackLimit)");
	case SMLM_ISA_FAULT_LOAN_EXPIRED:
		return ("it used a buffer after its loan ended (LoanExpired)");
	case SMLM_ISA_FAULT_QUOTA:
		return ("it passed one of its limits (Quota)");
	case SMLM_ISA_FAULT_UNREACHABLE:
		return ("it came to a place that it calls unreachable "
		    "(Unreachable)");
	case SMLM_ISA_FAULT_BAD_MESSAGE:
		return ("a message was not of its type (BadMessage)");
	}
	return (NULL);
}

static void
say_who(FILE *to, const project_t *project, const fault_told_t *fault)
{
	if (project != NULL && fault->class_number < project->class_count) {
		fputs("he process ", to);
		put_untrusted(to, untrusted_string(
		    project->classes[fault->class_number].name_untrusted));
	} else {
		fprintf(to, "he process %" PRIu32, fault->process);
	}
}

/*
 * ", in nth, basis/list.sml:12, reached from main": where in the library the
 * program was, and the function of its own that the line named is in.  That line
 * need not be the call: one in tail position leaves no trace, and code that
 * several calls share does not tell which was made.
 */
static void
say_library(FILE *to, const source_stop_t *stop)
{
	const source_place_t *const at = &stop->at;

	fputs(", in ", to);
	put_name(to, at->function);
	fputs(", ", to);
	put_name(to, at->file);
	fprintf(to, ":%" PRIu32, at->line);
	if (stop->has_own) {
		fputs(", reached from ", to);
		put_name(to, stop->own.function);
	}
}

/* "smlm: blink.img: t", or "T" where the project names whose the fault was. */
static void
say_image(FILE *to, const fault_told_t *fault)
{
	if (fault->image_untrusted == NULL) {
		fputc('T', to);
		return;
	}
	fputs("smlm: ", to);
	put_untrusted(to, untrusted_string(fault->image_untrusted));
	fputs(": t", to);
}

void
fault_say_unknown(FILE *to, const project_t *project, const fault_told_t *fault,
    uint32_t count)
{
	say_image(to, fault);
	say_who(to, project, fault);
	if (count == 1)
		fputs(" stopped by a fault once. Nothing more is known of it",
		    to);
	else
		fprintf(to, " stopped by a fault %" PRIu32 " times. Nothing more "
		    "is known of these", count);
	fputs(fault->started_again ? ": it has started again since.\n" :
	    ": another process had begun in its place.\n", to);
}

/*
 * Begins a line with its place in the source, or with the image where that holds
 * none, and then whose it is; *stop is the place, for say_place_rest().  Returns
 * whether the image told it.
 */
static bool
say_place(FILE *to, const fault_image_t *image, const project_t *project,
    const fault_told_t *told, source_stop_t *stop)
{
	const bool placed = source_map_stop(&image->lines, told->offset,
	    told->callers, told->caller_count, stop);

	if (stop->has_own) {
		put_name(to, stop->own.file);
		fprintf(to, ":%" PRIu32 ": t", stop->own.line);
	} else {
		say_image(to, told);
	}
	say_who(to, project, told);
	return (placed);
}

/* Says in that line what its beginning leaves out of the place. */
static void
say_place_rest(FILE *to, bool placed, const source_stop_t *stop, uint32_t offset)
{
	if (placed && stop->at.in_library)
		say_library(to, stop);
	if (!placed)
		fprintf(to, ", at code offset %" PRIu32, offset);
}

void
fault_say(FILE *to, const fault_image_t *image, const project_t *project,
    const fault_told_t *fault)
{
	const char *const did = what_it_did(fault->name_untrusted);
	source_stop_t stop = { .has_own = false };
	const bool placed = say_place(to, image, project, fault, &stop);

	fputs(" stopped: ", to);
	if (did != NULL) {
		fputs(did, to);
	} else {
		fputs("it ended by the fault ", to);
		put_untrusted(to, untrusted_string(fault->name_untrusted));
	}
	say_place_rest(to, placed, &stop, fault->offset);
	fputc('.', to);
}

void
wait_say(FILE *to, const fault_image_t *image, const fault_told_t *wait)
{
	source_stop_t stop = { .has_own = false };
	const bool placed = say_place(to, image, NULL, wait, &stop);

	fputs(" waits here", to);
	say_place_rest(to, placed, &stop, wait->offset);
	fputs(", and nobody can send it a message any more.\n", to);
}

/* ---- a size that ran out --------------------------------------------------- */

/* A memory key of a class, with its name to a reader. */
typedef struct memory_key {
	project_size_key_t	key;
	const char		*name;	/* NULL: it is said by its use */
} memory_key_t;

/* The key that bounds what the fault ran out of, or NULL. */
static const memory_key_t *
key_of(smlm_isa_fault_t fault)
{
	static const memory_key_t stack = { PROJECT_STACK, "stack" };
	static const memory_key_t heap = { PROJECT_HEAP, NULL };
	static const memory_key_t scratch = { PROJECT_SCRATCH, "scratch" };

	switch (fault) {
	case SMLM_ISA_FAULT_STACK_LIMIT:
		return (&stack);
	case SMLM_ISA_FAULT_HEAP_LIMIT:
		return (&heap);
	case SMLM_ISA_FAULT_REGION_LIMIT:
		return (&scratch);
	case SMLM_ISA_FAULT_OVERFLOW:
	case SMLM_ISA_FAULT_DIVIDE_BY_ZERO:
	case SMLM_ISA_FAULT_BOUNDS:
	case SMLM_ISA_FAULT_OBJECT_TOO_LARGE:
	case SMLM_ISA_FAULT_LOAN_EXPIRED:
	case SMLM_ISA_FAULT_QUOTA:
	case SMLM_ISA_FAULT_UNREACHABLE:
	case SMLM_ISA_FAULT_BAD_MESSAGE:
		break;
	}
	return (NULL);
}

/* The bytes that class c has of key; the share for a heap that is the app's. */
static uint32_t
bytes_of(const smlm_class_t *c, const memory_key_t *key)
{
	return (key->key == PROJECT_STACK ? c->stack_bytes :
	    key->key == PROJECT_HEAP ? c->heap_space_bytes : c->scratch_bytes);
}

/*
 * After "To try more", where: in place of the line that states the key, in the
 * class's own table, or in a table that the file is to get.
 */
static void
say_where(FILE *to, const project_t *project, const project_class_t *class,
    uint32_t line)
{
	if (project == NULL) {
		fputs(", write in the project file:\n", to);
		return;
	}
	if (line != 0)
		fprintf(to, ", change line %" PRIu32 " of ", line);
	else if (class->line != 0)
		fprintf(to, ", add to the table on line %" PRIu32 " of ",
		    class->line);
	else
		fputs(", add to ", to);
	put_untrusted(to, untrusted_string(project->file_untrusted));
	fputs(":\n", to);
}

/* What the process had of key, as far as the sentence of it. */
static void
say_had(FILE *to, const fault_image_t *image, const memory_key_t *key,
    uint32_t bytes, bool stated)
{
	const uint32_t sharing = image->heap.sharing;

	if (key->name != NULL) {
		fprintf(to, "Its %s is %" PRIu32 " bytes%s.", key->name, bytes,
		    stated ? "" : ", the default");
		return;
	}
	fputs("It had ", to);
	heap_say_bytes(to, bytes);
	fputs(" for its data", to);
	if (!stated)
		fprintf(to, ", the usual size for %s%" PRIu32 " process%s",
		    sharing == 1 ? "" : "each of ", sharing,
		    sharing == 1 ? "" : "es");
	fputc('.', to);
}

/* Whether a board gave less than the usual bytes; a given of 0 is no board's. */
static bool
is_short(uint32_t given_bytes, uint32_t usual_bytes)
{
#ifdef SMLM_BOARD_SEED_MORE_TO_TRY
	/* Seeded fault: a line is suggested that the board refuses. */
	return (given_bytes > usual_bytes);
#else
	return (given_bytes != 0 && given_bytes < usual_bytes);
#endif
}

/*
 * The board gave all that it has, so no larger figure is one to try.  What another
 * process states is taken from the ones that share.
 */
static void
say_short(FILE *to, const fault_image_t *image, const project_t *project,
    uint32_t given_bytes)
{
	fputs("It needed more than the ", to);
	heap_say_bytes(to, given_bytes);
	fputs(" that this board could give its data. ", to);
	if (image->class_count == 1) {
		fputs("Make it keep less at once, for example a shorter list.\n",
		    to);
		return;
	}
	fputs("Make it keep less at once, or give another process less than ",
	    to);
	heap_say_bytes(to, given_bytes);
	fputs(" with heap_space_bytes in ", to);
	put_untrusted(to, untrusted_string(project == NULL ?
	    "the project file" : project->file_untrusted));
	fputs(".\n", to);
}

static void
say_size(FILE *to, const fault_image_t *image, const memory_key_t *key,
    uint32_t bytes, const project_t *project, const project_class_t *class)
{
	const uint32_t line = class == NULL ? 0 : class->sizes[key->key].line;

	say_had(to, image, key, bytes, class == NULL || line != 0);
	if (key->key == PROJECT_SCRATCH)
		fputs(" That may be what ran out, or the limit that the program "
		    "gave the region.", to);
	fputs(key->key == PROJECT_HEAP ?
	    " To try more, if the board has room" : " To try more", to);
	say_where(to, class == NULL ? NULL : project, class, line);
	if (class == NULL || class->line == 0)
		fputs("    [[process]]\n", to);
	/* Sizes are whole words, and twice the largest is no size. */
	fprintf(to, "    %s = %" PRIu32 "\n", project_size_names[key->key],
	    bytes > UINT32_MAX / 2 ? UINT32_MAX - 3 : 2 * bytes);
}

void
lines_say_missing(FILE *to, const fault_image_t *image)
{
	if (image->lines.run_count == 0)
		fputs(image->has_debug ? "The image's lines of the source are "
		    "damaged. Build it again.\n" : "The image was built without the "
		    "lines of its source. smlmc build --debug keeps them.\n", to);
}

void
fault_say_more(FILE *to, const fault_image_t *image, const project_t *project,
    const fault_told_t *fault)
{
	const memory_key_t *const key = key_of(fault_of(fault->name_untrusted));
	const project_class_t *class = NULL;
	smlm_class_t stated;
	uint32_t bytes;

	lines_say_missing(to, image);
	if (key == NULL || fault->class_number >= image->class_count)
		return;
	if (project != NULL && fault->class_number < project->class_count)
		class = &project->classes[fault->class_number];
	stated = smlm_class_at(&(smlm_sections_t){ .quotas = image->quotas },
	    fault->class_number);
	bytes = bytes_of(&stated, key);
	if (key->key == PROJECT_HEAP && stated.shares_heap &&
	    is_short(fault->given_heap_bytes, bytes)) {
		say_short(to, image, project, fault->given_heap_bytes);
		return;
	}
	if (bytes != 0)
		say_size(to, image, key, bytes, project, class);
}
