/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What of a drawn board goes on by itself while its program waits: a frame on its way, a run
 * of sound, a packet in the air.  Nothing interrupts a run, so the board serves each of them
 * before the program's next one.  Each board's table names those that it has.
 */

#ifndef SMLM_PAGE_CLOCKWORK_H
#define	SMLM_PAGE_CLOCKWORK_H

#include <stdint.h>

/*
 * serve does what is due by now, a time in microseconds, and due says when it has something to
 * do next, or SMLM_NEVER.  end brings it to rest once the devices of the program were reset:
 * it touches nothing of theirs behind that.
 */
typedef struct smlm_page_clockwork {
	void		(*serve)(uint64_t now);
	uint64_t	(*due)(void);
	void		(*end)(void);
} smlm_page_clockwork_t;

/* Those of the board (board_NAME.c), with a null behind the last. */
extern const smlm_page_clockwork_t *const	smlm_page_clockworks[];

#endif /* !SMLM_PAGE_CLOCKWORK_H */
