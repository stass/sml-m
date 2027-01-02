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

#include "messages_device.h"
#include "smlm_kinds.h"
#include "smlm_zephyr.h"

/*
 * What the radio did for messages since they were held, each a count that wraps.  Each block
 * of a voice is a message.
 */
typedef struct smlm_messages_counts {
	uint32_t	sent;		/* messages that had each of their starts */
	uint32_t	given_up;	/* and those that the radio refused for too long */
	uint32_t	packets;	/* starts that the radio says it did, */
	uint32_t	untold;		/* and those whose end it did not tell */
	uint32_t	refused;	/* starts that the radio refused */
	uint32_t	stops;		/* of listening, for the time that was kept */
	uint32_t	older;		/* heard: advertisements of the older form */
	uint32_t	fates[SMLM_MESSAGE_FATES];	/* and of the longer one */
} smlm_messages_counts_t;

/*
 * Has the radio listen for messages of a group, or for voices, and hand them to the place,
 * and send those that are accepted there, from its start on.  There is one place for each.
 * To be called before smlm_bluetooth_start; the port's quiet ends it, and until then the
 * radio's threads have the place.
 */
void	smlm_messages_hold(smlm_messages_device_t *place, smlm_ready_t *ready,
	    uint8_t group, bool is_voice);

/* The entry of the kind in a board's table, for the radio's unit there. */
#define	SMLM_MESSAGES_ENTRY(radio)					\
	{								\
		.kind = &smlm_kinds_table[				\
		    SMLM_KINDS_KIND_Packet_messages],			\
		.calls = smlm_messages_calls,				\
		.scopes = smlm_messages_scopes,				\
		.reset = smlm_messages_reset,				\
		.configure = smlm_board_messages_configure,		\
		.ready = &smlm_messages_ready,				\
		.name = "RADIO",					\
		.places = 1,						\
		.admits = smlm_messages_admits,				\
		.ends = smlm_messages_ends,				\
		.end_count = SMLM_KINDS_ENDS_Packet_messages,		\
		.unit = (radio),					\
		.storage = { .fixed = sizeof(smlm_messages_device_t) },	\
	}
#define	SMLM_VOICE_MESSAGES_ENTRY(radio)				\
	{								\
		.kind = &smlm_kinds_table[				\
		    SMLM_KINDS_KIND_Packet_voice],			\
		.calls = smlm_voice_messages_calls,			\
		.scopes = smlm_voice_messages_scopes,			\
		.reset = smlm_messages_reset,				\
		.configure = smlm_board_voice_messages_configure,	\
		.ready = &smlm_voice_messages_ready,			\
		.name = "RADIO",					\
		.places = 1,						\
		.admits = smlm_voice_messages_admits,			\
		.ends = smlm_voice_messages_ends,			\
		.end_count = SMLM_KINDS_ENDS_Packet_voice,		\
		.unit = (radio),					\
		.storage = { .fixed = sizeof(smlm_messages_device_t) },	\
	}

extern smlm_ready_t	smlm_messages_ready;
extern smlm_ready_t	smlm_voice_messages_ready;
smlm_device_configure_t	smlm_board_messages_configure;
smlm_device_configure_t	smlm_board_voice_messages_configure;

/*
 * How long the receiver is on, in units of 625 microseconds: a window of each interval,
 * whose end has it take the next of the three channels.  Without a window it is off.
 */
void	smlm_messages_listen(uint16_t interval, uint16_t window, bool is_bounded);

smlm_messages_counts_t	smlm_messages_count(void);

/*
 * The driver's thread: whether anybody holds messages; what they need behind a start of
 * Zephyr's host, at which a message that was on its way is lost; what is due, which
 * answers the time to look again; the end of all that wait to be sent, where the host does
 * not start; and the end, behind that of the host.
 */
#ifdef SMLM_ZEPHYR_MESSAGES
bool		smlm_messages_held(void);
bool		smlm_messages_begin(void);
uint64_t	smlm_messages_work(void);
void		smlm_messages_give_up(void);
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
smlm_messages_give_up(void)
{
}

static inline void
smlm_messages_forget(void)
{
}
#endif

#endif /* !SMLM_ZEPHYR_BOARD_MESSAGES_H */
