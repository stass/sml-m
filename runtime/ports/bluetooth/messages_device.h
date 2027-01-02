/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The devices of the kinds Packet.messages and Packet.voice, on every port: the messages, or
 * the blocks of voices, that were heard and wait for the program, and those that the program
 * sent and the radio has yet to send.  All of it is the device's place, which lies where the
 * engine put it.  A block of a voice is a message whose number and part are the program's.
 *
 * Three contexts meet here: the engine's thread, in the functions of the operations and the
 * reset; the radio stack's, which hands over what it heard; and the driver's thread, which
 * sends.  What two of them share, the messages heard and the count of those to be sent, is
 * read and written under the port's lock (bluetooth_port.h), and no function waits.
 *
 * A message that a program reads or writes lies in the room itself, as the end of its header
 * with the content behind it.  Such a room is no other context's: of those heard, the oldest
 * stays until the engine's thread drops it, and of those to be sent the next one is the
 * driver's only once it is accepted, which the count says.
 */

#ifndef SMLM_BLUETOOTH_MESSAGES_DEVICE_H
#define	SMLM_BLUETOOTH_MESSAGES_DEVICE_H

#include <stdbool.h>
#include <stdint.h>

#include "messages.h"
#include "smlm_kind_Packet_messages.h"
#include "smlm_kind_Packet_voice.h"
#include "smlm_kinds.h"
#include "smlmicro.h"

/* A message on its way out. */
typedef struct smlm_message_going {
	smlm_message_t	message;
	bool		once;		/* and not as often as a text */
} smlm_message_going_t;

/* The first group stands from the configuration on, and the last is the engine thread's. */
typedef struct smlm_messages_device {
	smlm_ready_t		*ready;
	uint8_t			group;

	smlm_messages_heard_t	heard;
	smlm_message_going_t	going[SMLM_BLUETOOTH_MESSAGES_OUT];
	uint32_t		first, count;	/* of those to be sent */
	bool			send_refused;	/* for want of room, and not yet told of any */

	bool			lent;
} smlm_messages_device_t;

void	smlm_messages_configure(smlm_messages_device_t *messages, smlm_ready_t *ready,
	    uint8_t group, bool is_voice);

/*
 * The engine's thread.  Both openings answer false and lend nothing where there is nothing
 * to lend, and while a span of the device is lent.  A room's close accepts the message, if its
 * bytes are one of a form of the kind, or as one that is sent once and as soon as the radio is
 * free.  The oldest message's close drops it.
 *
 * The reset drops what was heard, with the numbers.  What was accepted stays and is sent.
 */
bool			smlm_messages_lend_room(smlm_messages_device_t *messages,
			    smlm_lent_t *lent);
smlm_scope_close_t	smlm_messages_accept;
smlm_scope_close_t	smlm_messages_accept_once;
smlm_scope_discard_t	smlm_messages_discard;
bool			smlm_messages_lend_oldest(smlm_messages_device_t *messages,
			    smlm_lent_t *lent);
smlm_scope_close_t	smlm_messages_taken;
smlm_device_reset_t	smlm_messages_reset;

/* The radio stack: the data of an advertisement, which are a stranger's. */
smlm_message_fate_t	smlm_messages_hear_for(smlm_messages_device_t *messages,
			    const uint8_t *data, uint32_t bytes);

/*
 * The driver's thread: the message whose turn it is, or null, which is the driver's until it
 * says that it is done with it, sent or given up.
 */
smlm_message_going_t	*smlm_messages_next(smlm_messages_device_t *messages);
void			smlm_messages_done(smlm_messages_device_t *messages);

/* What a board's table states of the entry, the same on every board. */
extern const smlm_range_t	smlm_messages_admits[
    SMLM_KINDS_PARAMETERS_Packet_messages];
extern const uint8_t		smlm_messages_ends[SMLM_KINDS_ENDS_Packet_messages];
extern smlm_kinds_calls_Packet_messages_t	smlm_messages_calls;
extern smlm_kinds_scopes_Packet_messages_t	smlm_messages_scopes;
extern const smlm_range_t	smlm_voice_messages_admits[SMLM_KINDS_PARAMETERS_Packet_voice];
extern const uint8_t		smlm_voice_messages_ends[SMLM_KINDS_ENDS_Packet_voice];
extern smlm_kinds_calls_Packet_voice_t	smlm_voice_messages_calls;
extern smlm_kinds_scopes_Packet_voice_t	smlm_voice_messages_scopes;

/*
 * The entry of either kind, of the unit in, as the board prints it, whose place by configures
 * (smlm_messages_configure) beside what the port has to know.
 */
#define	SMLM_MESSAGES_DEVICE_ENTRY(in, printed, by, flag)		\
	SMLM_MESSAGES_DEVICE_ENTRY_OF(Packet_messages, smlm_messages, in, printed, by, flag)
#define	SMLM_VOICE_MESSAGES_DEVICE_ENTRY(in, printed, by, flag)		\
	SMLM_MESSAGES_DEVICE_ENTRY_OF(Packet_voice, smlm_voice_messages, in, printed, by, flag)
#define	SMLM_MESSAGES_DEVICE_ENTRY_OF(which, prefix, in, printed, by, flag)	\
	{								\
		.kind = &smlm_kinds_table[SMLM_KINDS_KIND_##which],	\
		.calls = prefix##_calls, .scopes = prefix##_scopes,	\
		.reset = smlm_messages_reset, .configure = (by),	\
		.ready = (flag), .name = (printed), .places = 1,	\
		.admits = prefix##_admits, .ends = prefix##_ends,	\
		.end_count = SMLM_KINDS_ENDS_##which, .unit = (in),	\
		.storage = { .fixed = sizeof(smlm_messages_device_t) }	\
	}

#endif /* !SMLM_BLUETOOTH_MESSAGES_DEVICE_H */
