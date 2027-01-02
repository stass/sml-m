/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The runners' radio for messages and voices between boards: the devices of every port
 * (ports/bluetooth/messages_device.h), and the air with one other board of its group.  Time
 * passes for it at the readings of the clock alone, a tick for a thousandth of a second, and
 * a message of the program's is sent in 200 of them.  Each form and each length goes out and
 * comes in as the bytes of an advertisement.
 *
 * What it does with voices is in runner_voice.h; the two kinds do not wait for each other
 * here.  Of messages the other board is a parrot: it says what it heard once more, as a
 * message of its own, of whose six times the air loses the first and doubles each second
 * one.  Three texts are asked of it instead:
 *
 * - "strangers": every advertisement of spec/bluetooth's case of messages, those that are
 *   none among them, and then a text and two names that are no UTF-8;
 * - "burst": ten texts, 0 to 9, each said six times in turns of 33 ticks;
 * - "hush": nothing.
 *
 * It prints what is lent and given back as runner_streams.h states, and its end as an
 * output of waves does.
 */

#ifndef SMLM_RUNNER_RADIO_H
#define SMLM_RUNNER_RADIO_H

#include <stdbool.h>
#include <stdint.h>

#include "runner_devices.h"
#include "smlmicro.h"

enum { RUNNER_RADIO_GROUP = 7 };

/*
 * Makes *device, an entry with its name, the image's one radio for messages or for voices,
 * held by held.
 */
void	runner_radio_of(const runner_device_state_t *held, bool is_voice,
	    smlm_device_t *device);

/* The clock has come to now. */
void	runner_radio_until(uint64_t now);

#endif /* !SMLM_RUNNER_RADIO_H */
