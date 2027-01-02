/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the test of messages between two boards (test_messages.c) needs of its board: a
 * button, a light, the console both ways, a counter as fast as the chip has, and what
 * the radio's controller does in time.
 */

#ifndef SMLM_ZEPHYR_TEST_MESSAGE_PAD_H
#define	SMLM_ZEPHYR_TEST_MESSAGE_PAD_H

#include <stdbool.h>
#include <stdint.h>

typedef enum smlm_test_light {
	SMLM_TEST_DARK,
	SMLM_TEST_SENT,
	SMLM_TEST_HEARD
} smlm_test_light_t;

void		smlm_test_pad_ready(void);

/* Ticks of the fastest counter, which wrap, and how many a microsecond has. */
uint32_t	smlm_test_ticks(void);
uint32_t	smlm_test_ticks_in_us(void);

bool		smlm_test_button_down(void);

/* To be called for each row of a picture, about every 3 ms. */
void		smlm_test_show(smlm_test_light_t light);

/* The next byte that was typed, or -1. */
int32_t		smlm_test_typed(void);

/*
 * What the test says is kept, and some bytes of it go out at each call.  Behind
 * say_at_once each byte goes out as it is said.
 */
void		smlm_test_say_some(void);
void		smlm_test_say_at_once(void);

/*
 * Advertises what a phone can connect to, beside all else.  Behind each packet of it the
 * board listens, and the controller's interrupt has to be done before: the latest yet,
 * and the time that it has, in microseconds behind the packet.
 */
void		smlm_test_offer(void);
bool		smlm_test_offer_refused(void);	/* since this was asked last */
uint32_t	smlm_test_turn_us(void);
uint32_t	smlm_test_turn_most_us(void);

#endif /* !SMLM_ZEPHYR_TEST_MESSAGE_PAD_H */
