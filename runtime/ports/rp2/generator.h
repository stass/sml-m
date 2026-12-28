/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A generator of a color LED's signal on the RP2040 (color_led.c), as a board's
 * table states one: a state machine with the DMA channel of its number; and the
 * place of a strip.
 */

#ifndef SMLM_RP2_GENERATOR_H
#define	SMLM_RP2_GENERATOR_H

#include <stddef.h>
#include <stdint.h>

#include "color_led.h"

/* The generators that the port has, numbered from 0. */
#define	SMLM_RP2_GENERATORS	2

/* The most pixels of a frame, whose bits a halfword counts, 32 for a pixel. */
#define	SMLM_RP2_FRAME_PIXELS_MAX	2048

typedef struct smlm_rp2_generator {
	uint32_t	 machine;	/* below SMLM_RP2_GENERATORS */
} smlm_rp2_generator_t;

/*
 * A strip's place.  The channel reads the frame from its head on, whose halfwords
 * tell the state machine the frame's bits and the latch time.
 */
typedef struct smlm_rp2_place {
	smlm_color_led_generator_t *generator;	/* the driver's */
	volatile uint32_t head;
	volatile uint32_t pixels[];	/* as many as the strip has */
} smlm_rp2_place_t;
static_assert(offsetof(smlm_rp2_place_t, generator) == 0,
    "where the driver has it");
static_assert(offsetof(smlm_rp2_place_t, pixels) ==
    offsetof(smlm_rp2_place_t, head) + sizeof(uint32_t), "a frame of words");

extern const smlm_color_led_functions_t	smlm_rp2_generator_functions;

/* The generator name on machine number, for strips of up to count pixels. */
#define	SMLM_RP2_GENERATOR(name, number, count)				\
		static_assert((number) < SMLM_RP2_GENERATORS &&		\
	    (count) <= SMLM_RP2_FRAME_PIXELS_MAX,			\
	    "a generator that the port lacks");				\
	enum { name##_pixels = (count),					\
		name##_place_bytes = offsetof(smlm_rp2_place_t, pixels), \
		name##_pixel_bytes = sizeof(uint32_t) };		\
	/* Named, so that the board's table goes to flash without it. */ \
	static const smlm_rp2_generator_t name##_port = {		\
		.machine = (number) };					\
	static smlm_color_led_generator_t name = {			\
		.functions = &smlm_rp2_generator_functions,		\
		.port = &name##_port }

#endif /* !SMLM_RP2_GENERATOR_H */
