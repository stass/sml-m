/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Messages between boards: the data of the advertisement that is one, both ways; the
 * messages that were heard and wait to be taken, with the numbers by which a repeat is
 * known; and the moments of a message's repeats.  The bytes are those of spec/bluetooth.
 * Nothing here waits, and nothing is locked: the driver has one caller at a time.
 */

#ifndef SMLM_BLUETOOTH_MESSAGES_H
#define	SMLM_BLUETOOTH_MESSAGES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "smlm_bluetooth.h"

/*
 * A message, but for its content.  What a program has of it is the end of this: of a text
 * its form, and of a block of a voice all from the number on, whose low byte comes first.
 */
typedef struct smlm_message_header {
	uint32_t	content_bytes;
	uint32_t	number;
	uint8_t		group;
	uint8_t		part;
	uint8_t		parts;
	uint8_t		form;		/* a smlm_bluetooth_message_form_t's code */
} smlm_message_header_t;

typedef struct smlm_message {
	smlm_message_header_t	header;
	uint8_t			content[SMLM_BLUETOOTH_MESSAGE_CONTENT_BYTES];
} smlm_message_t;

/* The bytes that a program has of the header, with the content right behind them. */
static inline uint32_t
smlm_message_head_bytes(bool is_voice)
{
	return ((uint32_t)(offsetof(smlm_message_t, content) - (is_voice ?
	    offsetof(smlm_message_t, header.number) : offsetof(smlm_message_t, header.form))));
}
static_assert(offsetof(smlm_message_t, header.form) + 1 == offsetof(smlm_message_t, content));
static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);

static inline uint8_t *
smlm_message_said(smlm_message_t *message, bool is_voice)
{
	return (message->content - smlm_message_head_bytes(is_voice));
}

/* Whether a message with so many bytes of content can be that part of one of the form. */
bool	smlm_message_form_has(uint8_t form, uint32_t part, uint32_t parts,
	    uint32_t content_bytes);

/* Whether one of the form is a block of a voice. */
bool	smlm_message_form_is_voice(uint8_t form);

/* Lays the data of the message's advertisement and answers its bytes. */
uint32_t	smlm_message_lay(const smlm_message_t *message,
		    uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES]);

/*
 * Reads the data of an advertisement, which are a stranger's.  Answers whether they are
 * one whole message, whose content then stands at SMLM_BLUETOOTH_MESSAGE_CONTENT_AT.
 */
bool	smlm_message_read(const uint8_t *data, uint32_t bytes,
	    smlm_message_header_t *header);

/* What was heard, of texts or of voices.  All zeros is an empty one of texts. */
typedef struct smlm_messages_heard {
	bool		is_voice;
	smlm_message_t	waiting[SMLM_BLUETOOTH_MESSAGES_IN];
	uint32_t	first, count;
	/*
	 * The numbers of the last messages that are heard no more, the oldest at next: of
	 * texts those that found room, and of voices those that were said to be over.
	 */
	uint32_t	numbers[SMLM_BLUETOOTH_MESSAGES_REMEMBERED];
	uint32_t	number_count, next;
} smlm_messages_heard_t;

/* What became of an advertisement's data. */
typedef enum smlm_message_fate {
	SMLM_MESSAGE_NONE,		/* no message, or not one of these */
	SMLM_MESSAGE_OTHER_GROUP,
	SMLM_MESSAGE_REPEAT,		/* or a block of a voice that is over */
	SMLM_MESSAGE_NO_ROOM,		/* a later repeat of it is a new one */
	SMLM_MESSAGE_NEW,
	SMLM_MESSAGE_FATES
} smlm_message_fate_t;

/*
 * Takes a message of the group that was not heard before, where there is room.  Each block
 * of a voice is one, as often as it comes, until the voice is over.
 */
smlm_message_fate_t	smlm_messages_hear(smlm_messages_heard_t *heard,
			    uint8_t group, const uint8_t *data, uint32_t bytes);

/* The voice with the number is over: nothing more of it is taken or found here. */
void		smlm_messages_end_voice(smlm_messages_heard_t *heard, uint32_t number);

/*
 * The oldest message that waits, where it lies until it is dropped, or null; and its
 * end, or that of them all with the numbers that are remembered.
 */
smlm_message_t	*smlm_messages_oldest_heard(smlm_messages_heard_t *heard);
void		smlm_messages_drop_heard(smlm_messages_heard_t *heard);
void		smlm_messages_forget_heard(smlm_messages_heard_t *heard);

/*
 * The moment of a start of a message, in milliseconds from its first: the spread has an
 * equal part for each of its starts, and chance draws the moment within that part.
 */
uint32_t	smlm_message_moment(uint32_t start, uint32_t chance);

#endif /* !SMLM_BLUETOOTH_MESSAGES_H */
