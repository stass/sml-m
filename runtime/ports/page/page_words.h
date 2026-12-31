/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What smlm says of the program on the board that a page draws.  The words are smlm's
 * own (program_words.h), and so is the way to them: the report that a board's
 * ready-made firmware writes, read as smlm reads it from a board.
 */

#ifndef SMLM_PAGE_WORDS_H
#define	SMLM_PAGE_WORDS_H

#include "judge.h"
#include "smlmicro.h"

/* Forgets the program and its project file. */
void	smlm_page_words_clear(void);

/*
 * The words are of this image from now on, which was judged, and which the engine of
 * config loaded with the answer loaded.  It takes the text of the project file that was
 * given since the last clear.  Of a refused one the engine is read here alone.
 */
void	smlm_page_words_begin(const smlm_config_t *config, smlm_engine_t *engine,
	    const smlm_image_t *image, smlm_err loaded);

/* The words are of an image that the verdict did not admit, and are said once. */
void	smlm_page_words_refused(const smlm_verdict_t *verdict);

/*
 * Makes the words of what became of the program since the last call, and gives their
 * bytes' count.  No line that the program said may wait: they would be lost.
 */
uint32_t	smlm_page_words_make(uint64_t now);

#endif /* !SMLM_PAGE_WORDS_H */
