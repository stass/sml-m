/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's block that sends a HUB75 panel's frames: a state machine of the second
 * programmable I/O block puts a halfword on the panel's lines at each clock and makes
 * the clock itself, and two DMA channels feed it by a list, with no work of the
 * processor.  The sending channel sends one plane's halfwords.  The reading channel
 * hands it the next transfer of the list.  A list ends in its link, a transfer of
 * one word: the list to send next, into the place that the reading channel reads from.
 *
 * Bit i of a halfword is the line on pad i (panel_lines.h).  The clock's bit is ignored.
 */

#ifndef SMLM_HUB75_BLOCK_H
#define	SMLM_HUB75_BLOCK_H

#include <stdatomic.h>
#include <stdint.h>

/* A refresh sends this many planes, of so many halfwords each, an even count. */
enum {
	SMLM_HUB75_TRANSFERS = 65,
	SMLM_HUB75_PLANE_WORDS = 16 * 66,
};

/* The first of the two channels, for a test that looks at them. */
enum { SMLM_HUB75_CHANNEL = 2 };

/* The panel's clocks in a second, and the most readings that a stop takes. */
#define	SMLM_HUB75_CLOCK_HZ	10000000u
#define	SMLM_HUB75_REST_LIMIT	1000u

/* A transfer, in the order of the sending channel's registers. */
typedef struct smlm_hub75_transfer {
	const volatile void	*from;
	volatile void		*to;
	uint32_t		 count;
	uint32_t		 control;
} smlm_hub75_transfer_t;

/* A list, whose link sends the word next. */
typedef struct smlm_hub75_list {
	smlm_hub75_transfer_t			planes[SMLM_HUB75_TRANSFERS];
	smlm_hub75_transfer_t			link;
	_Atomic(const smlm_hub75_transfer_t *)	next;
} smlm_hub75_list_t;

/* What the end of a list says of where the DMA is. */
typedef enum smlm_hub75_end {
	SMLM_HUB75_NO_END,
	SMLM_HUB75_END,			/* in which list is not known */
	SMLM_HUB75_END_INTO,		/* and the DMA is in the list asked for */
} smlm_hub75_end_t;

/*
 * None of these waits but the stop.
 *
 * smlm_hub75_block_plane has the list send words at place.  smlm_hub75_block_link
 * makes next follow list, at once where list is being sent.
 *
 * smlm_hub75_block_start sends from list on, at rest, with the LEDs held off whatever
 * the words say, until smlm_hub75_block_light gives that line to them.
 * smlm_hub75_block_dark takes it back, in any state.
 *
 * smlm_hub75_block_stop brings the block to rest, in any state.  At its return the DMA
 * reads no memory, the line that turns the LEDs off is held high, the others are
 * released, and no end and no error of before is reported.  It returns the readings that
 * it took of the DMA until both channels were at rest; past SMLM_HUB75_REST_LIMIT it
 * forces the reset.
 *
 * smlm_hub75_block_ended takes the report that a list has ended since the last call.
 * smlm_hub75_block_failed says whether the DMA met an error and halted.
 */
void		smlm_hub75_block_plane(smlm_hub75_list_t *list, uint32_t place,
		    const uint16_t *words);
void		smlm_hub75_block_link(smlm_hub75_list_t *list,
		    const smlm_hub75_list_t *next);
void		smlm_hub75_block_start(const smlm_hub75_list_t *list);
void		smlm_hub75_block_light(void);
void		smlm_hub75_block_dark(void);
uint32_t	smlm_hub75_block_stop(void);
smlm_hub75_end_t smlm_hub75_block_ended(const smlm_hub75_list_t *list);
bool		smlm_hub75_block_failed(void);

#endif /* !SMLM_HUB75_BLOCK_H */
