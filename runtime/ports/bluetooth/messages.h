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

/* A message, but for its content.  The form is the last of it, for what a program has. */
typedef struct smlm_message_header {
	uint32_t	number;
	uint32_t	content_bytes;
	uint8_t		group;
	uint8_t		part;
	uint8_t		parts;
	uint8_t		form;		/* a smlm_bluetooth_message_form_t's code */
} smlm_message_header_t;

typedef struct smlm_message {
	smlm_message_header_t	header;
	uint8_t			content[SMLM_BLUETOOTH_MESSAGE_CONTENT_BYTES];
} smlm_message_t;

/* What a program has of a message: its form, and the content right behind it. */
enum {
	SMLM_MESSAGE_SAID_AT = offsetof(smlm_message_t, header.form),
	SMLM_MESSAGE_SAID_BYTES = 1 + SMLM_BLUETOOTH_MESSAGE_CONTENT_BYTES
};
static_assert(SMLM_MESSAGE_SAID_AT + 1 == offsetof(smlm_message_t, content));

static inline uint8_t *
smlm_message_said(smlm_message_t *message)
{
	return ((uint8_t *)message + SMLM_MESSAGE_SAID_AT);
}

/* Whether a message of so many parts and bytes of content can be of the form. */
bool	smlm_message_form_has(uint8_t form, uint32_t parts, uint32_t content_bytes);

/* Lays the data of the message's advertisement and answers its bytes. */
uint32_t	smlm_message_lay(const smlm_message_t *message,
		    uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES]);

/*
 * Reads the data of an advertisement, which are a stranger's.  Answers whether they are
 * one whole message, whose content then stands at SMLM_BLUETOOTH_MESSAGE_CONTENT_AT.
 */
bool	smlm_message_read(const uint8_t *data, uint32_t bytes,
	    smlm_message_header_t *header);

/* What was heard.  All zeros is an empty one. */
typedef struct smlm_messages_heard {
	smlm_message_t	waiting[SMLM_BLUETOOTH_MESSAGES_IN];
	uint32_t	first, count;
	/* The numbers of the last messages that found room, the oldest at next. */
	uint32_t	numbers[SMLM_BLUETOOTH_MESSAGES_REMEMBERED];
	uint32_t	number_count, next;
} smlm_messages_heard_t;

/* What became of an advertisement's data. */
typedef enum smlm_message_fate {
	SMLM_MESSAGE_NONE,		/* no message */
	SMLM_MESSAGE_OTHER_GROUP,
	SMLM_MESSAGE_REPEAT,
	SMLM_MESSAGE_NO_ROOM,		/* a later repeat of it is a new one */
	SMLM_MESSAGE_NEW,
	SMLM_MESSAGE_FATES
} smlm_message_fate_t;

/* Takes a message of the group that was not heard before, where there is room. */
smlm_message_fate_t	smlm_messages_hear(smlm_messages_heard_t *heard,
			    uint8_t group, const uint8_t *data, uint32_t bytes);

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
