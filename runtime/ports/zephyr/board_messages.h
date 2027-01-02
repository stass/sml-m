/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Messages between boards in the radio driver of the Zephyr port: bluetooth.h has the
 * radio's start and its end, which are those of messages too.  The engine's thread has
 * the first part.  The driver's thread has the second, and does it between what else
 * the radio owes, so none of it waits.  In a driver that is built without
 * SMLM_ZEPHYR_MESSAGES nobody holds messages.
 */

#ifndef SMLM_ZEPHYR_BOARD_MESSAGES_H
#define	SMLM_ZEPHYR_BOARD_MESSAGES_H

#include <stdbool.h>
#include <stdint.h>

#include "messages.h"
#include "smlm_zephyr.h"

/* What the radio did since messages were held, each a count that wraps. */
typedef struct smlm_messages_counts {
	uint32_t	sent;		/* messages that had each of their starts */
	uint32_t	given_up;	/* and those that the radio refused for too long */
	uint32_t	packets;	/* starts that the radio says it did, */
	uint32_t	untold;		/* and those whose end it did not tell */
	uint32_t	refused;	/* starts that the radio refused */
	uint32_t	older;		/* heard: advertisements of the older form */
	uint32_t	fates[SMLM_MESSAGE_FATES];	/* and of the longer one */
} smlm_messages_counts_t;

/*
 * Has the radio listen for messages of a group and take them, from its start on.  To be
 * called before smlm_bluetooth_start; the port's quiet ends it.
 */
void	smlm_messages_hold(uint8_t group);

/*
 * Takes a message to be sent, whose number the driver draws, or answers false where as
 * many wait as may.  It goes out behind those before it: with all its repeats, or once
 * and as soon as the radio is free.
 */
bool	smlm_messages_send(const smlm_message_t *message, bool once);

/* The oldest message that was heard and not taken, or false. */
bool	smlm_messages_take(smlm_message_t *message);

/*
 * How long the receiver is on, in units of 625 microseconds: a window of each interval,
 * whose end has it take the next of the three channels.  Without a window it is off.
 */
void	smlm_messages_listen(uint16_t interval, uint16_t window);

smlm_messages_counts_t	smlm_messages_count(void);

/*
 * The driver's thread: whether anybody holds messages; what they need behind a start of
 * Zephyr's host, at which a message that was on its way is lost; what is due, which
 * answers the time to look again; and the end, behind that of the host.
 */
#ifdef SMLM_ZEPHYR_MESSAGES
bool		smlm_messages_held(void);
bool		smlm_messages_begin(void);
uint64_t	smlm_messages_work(void);
void		smlm_messages_forget(void);
#else
static inline bool
smlm_messages_held(void)
{
	return (false);
}

static inline bool
smlm_messages_begin(void)
{
	return (true);
}

static inline uint64_t
smlm_messages_work(void)
{
	return (UINT64_MAX);
}

static inline void
smlm_messages_forget(void)
{
}
#endif

#endif /* !SMLM_ZEPHYR_BOARD_MESSAGES_H */
