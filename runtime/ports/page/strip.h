/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A strip of color LEDs, from the bytes on its data line.  Each LED takes the first bytes
 * that reach it, as many as it has colors, and passes on what follows; behind the last
 * LED they are gone.  Once the line has rested for the latch time, each LED shows what it
 * has, and the next byte is the first LED's again.  It has no clock of its own.
 */

#ifndef SMLM_PAGE_STRIP_H
#define	SMLM_PAGE_STRIP_H

#include <stdint.h>

#include "smlm_page.h"

enum {
	SMLM_PAGE_LED_BYTES = 4,	/* the most that an LED takes */
	SMLM_PAGE_COLOR_BYTES = 3,	/* red, green and blue */
};

/* A strip of null bytes has no LEDs. */
typedef struct smlm_page_strip {
	uint32_t	leds;
	const char	*letters;	/* the color of each of an LED's bytes */
	uint32_t	led_bytes;
	uint64_t	rests_from;	/* the end of the last byte: nanoseconds */
	uint32_t	taken;		/* by the LEDs, since the line rested last */
	uint8_t		held[SMLM_PAGE_STRIP_LEDS * SMLM_PAGE_LED_BYTES];
	uint8_t		shown[SMLM_PAGE_STRIP_LEDS * SMLM_PAGE_COLOR_BYTES];
} smlm_page_strip_t;

/*
 * The colors of an LED's bytes in the order of a word of the kind but default, a letter
 * for each: r, g, b or w.
 */
const char	*smlm_page_letters_of(uint32_t order);

/*
 * Makes *strip a dark one of leds LEDs, at most SMLM_PAGE_STRIP_LEDS, whose bytes have
 * this order: a word of the kind but default.
 */
void	smlm_page_strip_lay(smlm_page_strip_t *strip, uint32_t leds, uint32_t order);

/*
 * A byte on the line, which begins at the time now in nanoseconds, or behind the byte
 * before it where that ends later.
 */
void	smlm_page_strip_byte(smlm_page_strip_t *strip, uint8_t byte, uint64_t now);

/*
 * When the LEDs show what was sent, in nanoseconds, if nothing follows: the end of the
 * last byte and the latch time.
 */
uint64_t	smlm_page_strip_shows_at(const smlm_page_strip_t *strip);

/*
 * The colors that the LEDs show at the time now in nanoseconds: three bytes for each,
 * red, green and blue.  What an LED has of white is in each of the three.
 */
const uint8_t	*smlm_page_strip_colors(smlm_page_strip_t *strip, uint64_t now);

#endif /* !SMLM_PAGE_STRIP_H */
