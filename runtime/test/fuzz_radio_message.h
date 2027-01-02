/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fuzz target of what a board hears (ports/bluetooth/messages.h): any bytes, as the
 * data of one advertisement after another, each behind a byte with its length, where a
 * length of 0 takes a message.  What is read as a message lays the same data again; one
 * is new only if its number is not among those of the last sixteen and eight do not
 * wait; and what is taken is the oldest that was heard, as it was heard.  The same bytes
 * are then those of voices, whose blocks are new until the program says that a voice is
 * over, which it does here behind a block of an odd length, and none of it is then taken.
 * It aborts where one of these does not hold.
 */

#ifndef SMLM_FUZZ_RADIO_MESSAGE_H
#define	SMLM_FUZZ_RADIO_MESSAGE_H

#include <stddef.h>
#include <stdint.h>

enum { SMLM_FUZZ_RADIO_MESSAGE_GROUP = 7 };

void	smlm_fuzz_radio_message(const uint8_t *data, size_t size);

#endif /* !SMLM_FUZZ_RADIO_MESSAGE_H */
