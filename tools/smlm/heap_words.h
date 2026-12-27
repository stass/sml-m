/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What smlm says of the memory for a program's data: its heaps, a word that
 * nothing here says to the person.  A class that states no heap shares one figure
 * with the others that state none.  The image gives its usual size and its least,
 * and a board that is short of the usual one gives what it has.
 */

#ifndef SMLM_HEAP_WORDS_H
#define SMLM_HEAP_WORDS_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/*
 * The heap that the processes of an app share: its usual and its least size in
 * bytes, and how many of the app's processes, counted by their slots, have it.
 * Where sharing is 0 the two sizes are 0 too.
 */
typedef struct shared_heap {
	uint32_t	usual_bytes;
	uint32_t	least_bytes;
	uint32_t	sharing;
	uint32_t	processes;
} shared_heap_t;

/* Reads it from the quota section of an image that was judged. */
void	shared_heap_read(shared_heap_t *out, const uint8_t *quotas,
    uint32_t class_count);

/*
 * Whether a board that loaded the image can have given that heap: whole words
 * between the image's two sizes, and zero where no process shares.
 */
bool	shared_heap_can_be(const shared_heap_t *heap, uint32_t given_bytes);

/* A size as a person reads it: "68 KB", rounded down, or below 1 KB "512 bytes". */
void	heap_say_bytes(FILE *to, uint32_t bytes);

/*
 * Says once what the board gave, and what that means; nothing where it gave the
 * usual size or so near to it that the two read the same.
 */
void	heap_say_given(FILE *to, const shared_heap_t *heap,
    uint32_t given_bytes);

/*
 * Says that the program does not fit on the board even with the least size, in one
 * sentence without its newline.  Of an image whose processes share a heap.
 */
void	heap_say_unfit(FILE *to, const shared_heap_t *heap);

#endif /* !SMLM_HEAP_WORDS_H */
