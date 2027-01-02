/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the other board of the runners' air (runner_radio.h) does with voices: it is a
 * parrot of these too, and a stranger by order.
 *
 * It says a voice again, as a message of its own, once no block of it came for as long as
 * a sender holds a voice, a packet in each 10 ticks, as many as it heard and in their
 * order.  Of the first half the air loses each third block, and of the second each fifth,
 * so the 15th block of a message that is said twice is lost both times.
 *
 * A message with the number 0 is no voice: each of its blocks is an order of 15 bytes,
 * numbers with their low byte first, for packets of a stranger's:
 *
 *	at 2	the ticks from here to the first one
 *	number 4, step 2, count 2, part 1, parts 1
 *	bytes 1	the length of its block, whose every byte is the part
 *	parts up 1, number up 1		what the next one's part and number are more
 *
 * Packets of several orders come in the order of their moments.
 */

#ifndef SMLM_RUNNER_VOICE_H
#define SMLM_RUNNER_VOICE_H

#include <stdint.h>

#include "messages_device.h"

/* Forgets what was heard and ordered: the program's messages come from this device now. */
void	runner_voice_begin(smlm_messages_device_t *device);

/* The other board hears a block of the program's. */
void	runner_voice_hears(const smlm_message_t *block, uint64_t now);

/* It says to the device what is to be said by now. */
void	runner_voice_until(uint64_t now);

#endif /* !SMLM_RUNNER_VOICE_H */
