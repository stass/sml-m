/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A made-up voice that says "hello", first as a question and then as an answer, and begins
 * anew behind a pause.  Nobody has spoken it: it is a row of pulses, as of a throat, and some
 * noise, as of breath, behind three resonances that move from sound to sound.  The voice is a
 * function of the samples that it has said, alike on every machine.
 */

#ifndef SMLM_PAGE_GREETING_H
#define	SMLM_PAGE_GREETING_H

#include <stdint.h>

#define	SMLM_PAGE_GREETING_A_SECOND	16000	/* samples */

/* Where the voice is.  All zeros is its beginning. */
typedef struct smlm_page_greeting {
	uint32_t	sample;		/* of the round of both words */
	uint32_t	chance;
	double		phase;		/* of the throat, from 0 to 1 */
	double		throat[2];
	double		mouth[3][2];	/* the last two values of each resonance */
	double		last;
} smlm_page_greeting_t;

/* The next level of the voice, which is at most 12000 to either side. */
int32_t	smlm_page_greeting_next(smlm_page_greeting_t *greeting);

#endif /* !SMLM_PAGE_GREETING_H */
