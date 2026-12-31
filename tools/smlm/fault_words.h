/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What smlm says of a process that a fault stopped, on this computer or on a
 * board: the line of the source, what the process did, and for a size that ran
 * out what to write in the project file.  And of one that waits for ever, on this
 * computer: its line too.  It is worded from the image that the
 * process ran, whose debug section is untrusted, and from the project that the
 * image was built from, if it is at hand.
 */

#ifndef SMLM_FAULT_WORDS_H
#define SMLM_FAULT_WORDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "heap_words.h"
#include "places.h"
#include "sink.h"
#include "source_map.h"

/*
 * What an image that was judged says of its faults, in the image's own bytes:
 * its lines, none where it was built without them or where what it holds of them
 * is not whole, its quota section with the count of its process classes, and the
 * heap that its processes share.
 */
typedef struct fault_image {
	source_map_t	lines;
	bool		has_debug;
	const uint8_t	*quotas;
	uint32_t	class_count;
	shared_heap_t	heap;
} fault_image_t;

/*
 * A fault: its name, the process and its class, and the places in the code.
 * image_untrusted is the image's file, to be named where no line of the source
 * is, or NULL.  given_heap_bytes is the heap that a board gave each process that
 * shares one, or 0 on this computer, which always gives the usual size.
 * started_again says that the engine has started the process again since; only
 * fault_say_unknown reads it.
 */
typedef struct fault_told {
	const char	*image_untrusted;
	const char	*name_untrusted;
	uint32_t	process;
	uint32_t	class_number;
	uint32_t	offset;
	const uint32_t	*callers;
	uint32_t	caller_count;
	uint32_t	given_heap_bytes;
	bool		started_again;
} fault_told_t;

/* Reads the size bytes at image, which no refusal is expected of. */
void	fault_image_read(fault_image_t *out, const uint8_t *image, size_t size);

/*
 * Says of the fault, in one line without its newline, where it was, whose and
 * what: "blink.sml:6: the process main stopped: it divided by zero
 * (DivideByZero)."  Of an image without lines it gives the code offset.
 * project may be NULL.
 */
void	fault_say(sink_t to, const fault_image_t *image,
    const project_t *project, const fault_told_t *fault);

/*
 * The lines after it: why the image has no line for the fault, and for a size
 * that ran out what it is and what to write to try more, or what else to do on a
 * board that has no more to give.  None for the others.
 */
void	fault_say_more(sink_t to, const fault_image_t *image,
    const project_t *project, const fault_told_t *fault);

/*
 * Says in one line that faults ended count processes of the slot of which nothing
 * else is known, since another process had begun there, or the same one had started
 * again and ended, before anyone looked.  Of fault it reads whose they are and
 * started_again.
 */
void	fault_say_unknown(sink_t to, const project_t *project,
    const fault_told_t *fault, uint32_t count);

/*
 * Says of a process that nothing can wake any more where it waits and whose it is,
 * in one line: "chat.sml:12: the process 1 waits here, and nobody can send it a
 * message any more."  Of wait it reads the image, the process, the offset and the
 * callers.
 */
void	wait_say(sink_t to, const fault_image_t *image, const fault_told_t *wait);

/* Says why the image has no line of the source for a place, where it has none. */
void	lines_say_missing(sink_t to, const fault_image_t *image);

#endif /* !SMLM_FAULT_WORDS_H */
