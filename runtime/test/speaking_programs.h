/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Programs, written by hand, that say parts of one text: for the tests of the text queue
 * and of the lines that the ready-made firmware makes of it.
 */

#ifndef SPEAKING_PROGRAMS_H
#define SPEAKING_PROGRAMS_H

#include "smlm_image.h"
#include "timed_programs.h"

#define	SHOWN		SMLM_TEXT_SHOWN_BYTES
#define	KEPT		SMLM_ISA_TEXT_KEPT_BYTES
#define	LEAST_RING	SMLM_IMAGE_LEAST_TEXT_RING_BYTES
#define	MOST_RING	SMLM_IMAGE_GREATEST_TEXT_RING_BYTES

/* A program's frame: its strings from slot 0 on, three slots each. */
#define	SLOTS		20u
#define	STRING(n)	(3 * (n))
#define	VIA		18u
/* Of the view that a program says from. */
#define	VIEW		15u

/* Byte i of the text that the programs say parts of: printable, none like its
 * neighbors. */
static inline uint8_t
letter(uint32_t i)
{
	return ((uint8_t)('!' + i * 7 % 90));
}

static inline void
speaker(program_t *p)
{
	function(p, SLOTS, WORD, 32);
	p->classes[p->class_count - 1].stack_bytes = SLOTS * 4;
	p->classes[p->class_count - 1].heap_space_bytes = 1024;
	if (p->text_ring_bytes == 0)
		p->text_ring_bytes = MOST_RING;
}

static inline void
letters_in(program_t *p, uint32_t a, uint32_t bytes)
{
	uint8_t text[2 * SHOWN];

	for (uint32_t i = 0; i < bytes; i++)
		text[i] = letter(i);
	text_in(p, a, VIA, text, bytes);
}

/* Says the bits bits from offset of the string at slot 0. */
static inline void
say_part(program_t *p, uint32_t offset, uint32_t bits)
{
	smlm_op_mov(&p->code, VIEW, 0);
	figure_in(p, VIEW + 1, offset);
	figure_in(p, VIEW + 2, bits);
	smlm_op_log(&p->code, VIEW);
}

/* Waits until the clock has gone past us microseconds from now. */
static inline void
wait_past(program_t *p, uint64_t us)
{
	pair_in(p, STRING(2), us);
	smlm_op_due(&p->code, STRING(2), STRING(2));
	smlm_op_sleep(&p->code, STRING(2));
}

#endif /* !SPEAKING_PROGRAMS_H */
