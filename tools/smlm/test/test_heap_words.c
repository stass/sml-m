/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What smlm reads of an image's shared heap, which figures it takes from a board,
 * and its words for a board that is short (heap_words.h).
 */

#include <stdio.h>
#include <string.h>

#include "heap_image.h"
#include "heap_words.h"
#include "unit.h"

#define	USUAL	88480
#define	LEAST	8192

static heap_image_t	image;

/* The heap of an image of those classes. */
static const shared_heap_t *
heap_of(uint32_t usual, uint32_t least, const heap_class_t *classes,
    uint32_t count)
{
	return (&heap_image_lay(&image, usual, least, classes, count)->heap);
}

/* Whether that is all that is said where the board gave given_bytes. */
static bool
says(const shared_heap_t *heap, uint32_t given_bytes, const char *words)
{
	char text[512] = "";
	FILE *const f = tmpfile();

	if (f == NULL)
		return (false);
	heap_say_given(f, heap, given_bytes);
	rewind(f);
	text[fread(text, 1, sizeof(text) - 1, f)] = '\0';
	fclose(f);
	if (strcmp(text, words) != 0)
		printf("said:\n%snot:\n%s", text, words);
	return (strcmp(text, words) == 0);
}

static void
test_read(smlm_unit_t *unit)
{
	static const heap_class_t mixed[] = { { 1, 0 }, { 3, 4096 }, { 2, 0 } };
	static const heap_class_t stated[] = { { 1, 4096 }, { 3, 4096 } };
	const shared_heap_t *heap = heap_of(USUAL, LEAST, mixed, 3);

	SMLM_CHECK_EQ(unit, heap->usual_bytes, USUAL);
	SMLM_CHECK_EQ(unit, heap->least_bytes, LEAST);
	SMLM_CHECK_EQ(unit, heap->sharing, 3);
	SMLM_CHECK_EQ(unit, heap->processes, 6);
	/* What an image states of a heap that nobody shares was not judged. */
	heap = heap_of(USUAL, LEAST, stated, 2);
	SMLM_CHECK_EQ(unit, heap->usual_bytes, 0);
	SMLM_CHECK_EQ(unit, heap->least_bytes, 0);
	SMLM_CHECK_EQ(unit, heap->sharing, 0);
}

static void
test_can_be(smlm_unit_t *unit)
{
	static const heap_class_t shared = { 1, 0 }, stated = { 1, 4096 };
	const shared_heap_t *heap = heap_of(USUAL, LEAST, &shared, 1);

	SMLM_CHECK(unit, shared_heap_can_be(heap, USUAL));
	SMLM_CHECK(unit, shared_heap_can_be(heap, LEAST));
	SMLM_CHECK(unit, shared_heap_can_be(heap, LEAST + 4));
	SMLM_CHECK(unit, !shared_heap_can_be(heap, 0));
	SMLM_CHECK(unit, !shared_heap_can_be(heap, LEAST - 4));
	SMLM_CHECK(unit, !shared_heap_can_be(heap, LEAST + 2));
	SMLM_CHECK(unit, !shared_heap_can_be(heap, USUAL + 4));
	SMLM_CHECK(unit, !shared_heap_can_be(heap, UINT32_MAX - 3));
	heap = heap_of(USUAL, LEAST, &stated, 1);
	SMLM_CHECK(unit, shared_heap_can_be(heap, 0));
	SMLM_CHECK(unit, !shared_heap_can_be(heap, LEAST));
}

static void
test_given(smlm_unit_t *unit)
{
	static const heap_class_t one[] = { { 1, 0 } };
	static const heap_class_t slots[] = { { 3, 0 } };
	static const heap_class_t classes[] = { { 1, 0 }, { 1, 0 }, { 1, 0 } };
	static const heap_class_t some[] = { { 1, 0 }, { 1, 4096 }, { 2, 0 } };
	static const heap_class_t rest[] = { { 1, 0 }, { 1, 4096 } };
	static const char three[] = "Each of your program's processes (at most "
	    "3) usually gets 27 KB for its data, and this board has 21 KB for "
	    "each. If one ever needs more, it stops: then make it keep less at "
	    "once.\n";
	const shared_heap_t *heap = heap_of(USUAL, LEAST, one, 1);

	SMLM_CHECK(unit, says(heap, 69952, "Your program usually gets 86 KB for "
	    "its data, and this board has 68 KB for it. If it ever needs more, "
	    "it stops: then make it keep less at once.\n"));
	SMLM_CHECK(unit, says(heap, USUAL, ""));
	/* Both are 86 KB to the person, who has nothing to learn from that. */
	SMLM_CHECK(unit, says(heap, USUAL - 4, ""));
	SMLM_CHECK(unit, says(heap_of(27648, LEAST, slots, 1), 21504, three));
	SMLM_CHECK(unit, says(heap_of(27648, LEAST, classes, 3), 21504, three));
	SMLM_CHECK(unit, says(heap_of(27648, LEAST, some, 3), 21504,
	    "Each process that states no heap_space_bytes (at most 3) usually "
	    "gets 27 KB for its data, and this board has 21 KB for each. If one ever "
	    "needs more, it stops: then make it keep less at once.\n"));
	SMLM_CHECK(unit, says(heap_of(USUAL, LEAST, rest, 2), 21504,
	    "The process that states no heap_space_bytes usually gets 86 KB for "
	    "its data, and this board has 21 KB for it. If it ever needs more, "
	    "it stops: then make it keep less at once.\n"));
	SMLM_CHECK(unit, says(heap_of(USUAL, LEAST, rest + 1, 1), 0, ""));
	SMLM_CHECK(unit, says(heap_of(1020, 4, one, 1), 256, "Your program "
	    "usually gets 1020 bytes for its data, and this board has 256 bytes "
	    "for it. If it ever needs more, it stops: then make it keep less at "
	    "once.\n"));
	SMLM_CHECK(unit, says(heap_of(USUAL, 4, one, 1), 512, "Your program "
	    "usually gets 86 KB for its data, and this board has 512 bytes for "
	    "it. If it ever needs more, it stops: then make it keep less at "
	    "once.\n"));
}

static const smlm_unit_case_t	cases[] = {
	SMLM_UNIT_CASE(test_read),
	SMLM_UNIT_CASE(test_can_be),
	SMLM_UNIT_CASE(test_given),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
