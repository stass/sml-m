/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Another board that is a parrot: it says each voice that it hears once more, as one of its own.
 * A voice is a message of many blocks with one number.  It is over once no block of it came for a pause that the caller chooses; then its blocks are
 * said as often as they were heard and in that order, one in each part of time of a sender.
 * What is heard meanwhile takes the place of what was left to say.
 *
 * Times are in thousandths of a second.  The model keeps all in the caller's place and loses
 * nothing: an air that loses packets is the caller's.
 */

#ifndef SMLM_PAGE_PARROT_H
#define	SMLM_PAGE_PARROT_H

#include <stdbool.h>
#include <stdint.h>

#include "messages.h"

/* The blocks of the longest voice, which is said twice. */
#define	SMLM_PAGE_PARROT_BLOCKS	(2 * 255)

typedef struct smlm_page_parrot {
	uint32_t	pause;
	uint32_t	number;		/* of its own last message */
	uint32_t	count, said;	/* blocks that it keeps, and those of them said */
	uint64_t	last_at;	/* when the last one came or was said */
	bool		answers;
	smlm_message_t	blocks[SMLM_PAGE_PARROT_BLOCKS];
} smlm_page_parrot_t;

/* A parrot that has heard nothing.  Its messages have the numbers from number + 1 on. */
void		smlm_page_parrot_begin(smlm_page_parrot_t *parrot, uint32_t pause,
		    uint32_t number);

void		smlm_page_parrot_hears(smlm_page_parrot_t *parrot,
		    const smlm_message_t *block, uint64_t now);

/* Gives the next block that is to be said by now, or false for none. */
bool		smlm_page_parrot_says(smlm_page_parrot_t *parrot, uint64_t now,
		    smlm_message_t *block);

/* When that is, or UINT64_MAX while it has nothing to say. */
uint64_t	smlm_page_parrot_due(const smlm_page_parrot_t *parrot);

#endif /* !SMLM_PAGE_PARROT_H */
