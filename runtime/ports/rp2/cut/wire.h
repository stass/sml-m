/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The serial line between the two boards of the rig that cuts a Pico's power (README.md),
 * as both of their firmwares use it, by looking and with no interrupt.
 *
 * Toward the Pico go frames of CUT_FRAME_BYTES: a command in CUT_TEXT_BYTES of text and
 * their CRC-32, and behind the commands that say so the bytes of pages.  A frame is sent
 * whole, so a silence within one says that a byte of it was none.  Back come lines of
 * text, each with its CRC-32 at its end, and single bytes that mark the time of an
 * operation: that one is to come in CUT_LEAD_US, that it begins and that it has ended.
 */

#ifndef SMLM_RP2_CUT_WIRE_H
#define	SMLM_RP2_CUT_WIRE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rp2.h"
#include "uart_block.h"

enum {
	CUT_UART = 0,
	CUT_SENDS = 0,			/* the pads GP0 and GP1 on either board */
	CUT_HEARS = 1,
	CUT_BAUD = 1000000,
	CUT_FRAME_BYTES = 32,
	CUT_TEXT_BYTES = 24,		/* the rest is the CRC-32, to the base 16 */
	CUT_SILENCE_US = 1000,
	CUT_SETTLE_US = 100,		/* for a pad's pull or its driver to win */
	CUT_LEAD_US = 50000,

	CUT_MARK_LEAD = 1,
	CUT_MARK_BEGINS = 2,
	CUT_MARK_ENDED = 3,
};

static inline void
cut_wait(uint32_t us)
{
	const uint64_t from = smlm_rp2_now_us();

	while (smlm_rp2_now_us() - from < us)
		continue;
}

/*
 * The line at work; the sending pad is its board's to give.  The receiver begins once the
 * pull has the line high, which while it rises would read as a byte's beginning.
 */
static inline void
cut_wire_begin(void)
{
	uart_block_pull_up(CUT_HEARS);
	cut_wait(CUT_SETTLE_US);
	uart_block_begin(CUT_UART, UART_BLOCK_CLOCK_HZ / (CUT_BAUD / 4));
	uart_block_give(CUT_HEARS);
	uart_block_receive(CUT_UART);
	uart_block_transmit(CUT_UART);
}

static inline void
cut_wire_send(const void *bytes, size_t count)
{
	const uint8_t *from = bytes;

	while (count > 0) {
		if (!uart_block_room(CUT_UART))
			continue;
		uart_block_send(CUT_UART, *from++);
		count--;
	}
}

/* The next byte that arrived, or -1; lost is set where the queue was full before it. */
static inline int32_t
cut_wire_take(bool *lost)
{
	uint32_t taken;

	if (!uart_block_arrived(CUT_UART))
		return (-1);
	taken = uart_block_take(CUT_UART);
	*lost = *lost || (taken & UART_BLOCK_OVERRUN) != 0;
	return ((int32_t)(taken & 0xff));
}

/* The number that digits digits to the base 16 state; false where one is none. */
static inline bool
cut_hex(const uint8_t *from, uint32_t digits, uint32_t *value)
{
	*value = 0;
	for (uint32_t i = 0; i < digits; i++) {
		const uint8_t c = from[i];

		if (c >= '0' && c <= '9')
			*value = *value << 4 | (uint32_t)(c - '0');
		else if (c >= 'a' && c <= 'f')
			*value = *value << 4 | (uint32_t)(c - 'a' + 10);
		else
			return (false);
	}
	return (true);
}

static inline char *
cut_put_hex(char *to, uint32_t value, uint32_t digits)
{
	while (digits-- > 0)
		*to++ = "0123456789abcdef"[value >> digits * 4 & 0xf];
	return (to);
}

static inline char *
cut_put_text(char *to, const char *text)
{
	while (*text != '\0')
		*to++ = *text++;
	return (to);
}

#endif /* !SMLM_RP2_CUT_WIRE_H */
