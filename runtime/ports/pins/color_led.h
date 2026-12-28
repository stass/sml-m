/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Color LEDs on every port: the one driver of the kind ColorLed.strip, the
 * functions that a port gives it for each kind of generator and the report that
 * it takes, and the rows of which a board's table is made.
 *
 * What makes the signal is a generator, which serves one strip at a time.  The
 * strip's place has its frame, the colors of its pixels in the form that the port's
 * block sends, as long as the strip.  The frame is the program's or the wire's: the
 * driver changes it only while no frame is out, and the block reads it only from a
 * start to its report.  A block that goes on sending after the report reads a second
 * frame, the port's own.
 */

#ifndef SMLM_COLOR_LED_H
#define	SMLM_COLOR_LED_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pins.h"
#include "smlm_kind_ColorLed_strip.h"

/*
 * The signal, from the datasheet of the WS2812B, whose family the LEDs are of: a
 * bit is a high time and a low time, each within the tolerance, and a line that
 * is low for the latch time shows what was sent.  That datasheet asks for a latch
 * time above 50 us, and other parts of the family for more.
 */
#define	SMLM_COLOR_LED_ZERO_HIGH_NS	400
#define	SMLM_COLOR_LED_ZERO_LOW_NS	850
#define	SMLM_COLOR_LED_ONE_HIGH_NS	800
#define	SMLM_COLOR_LED_ONE_LOW_NS	450
#define	SMLM_COLOR_LED_TOLERANCE_NS	150
#define	SMLM_COLOR_LED_LATCH_NS		300000

/* Whether a time that a port makes is within the tolerance of one above. */
#define	SMLM_COLOR_LED_WITHIN(made, wanted)				\
	((made) >= (wanted) - SMLM_COLOR_LED_TOLERANCE_NS &&		\
	(made) <= (wanted) + SMLM_COLOR_LED_TOLERANCE_NS)

typedef struct smlm_color_led_generator smlm_color_led_generator_t;

/*
 * What a port gives the driver for a kind of generator.  None of these waits, and none
 * is called while a frame of the generator is out.  Each is handed the strip's place,
 * whose frame it reads or writes for as many pixels as the generator's strip has, and
 * for none past them, since other memory of the engine follows; start and darken alone
 * may leave its address with the hardware, until the report.
 *
 * store keeps the pixel of that number, from 0: its bytes are those of wire from the
 * high one down, in the order in which they are sent, and the lowest is 0 for a pixel
 * of three.
 *
 * off turns each pixel of the strip off, within the price of a reset.
 *
 * start takes the generator's pad from whoever drove it and sends the strip's pixels,
 * each of bytes bytes, 3 or 4, with no work of the processor for a bit or a pixel.
 * Once the last bit is out and the line has been low for the latch time, and not
 * before, the port's handler calls smlm_color_led_ended once.  LEDs that keep no color
 * are sent the frame again and again, and the call comes once it is sent in place of
 * the one before and the storage that is the program's holds the same pixels.  The
 * handler interrupts the engine's thread, on its core.  smlm_color_led_ended may
 * start the next frame before it returns, so the handler has done with its interrupt
 * by then; where it starts none, the generator is quiet from its return.
 *
 * darken makes the LEDs dark, with the frame all off, and answers whether a frame is
 * out for it.  LEDs that keep their colors are sent the frame, as start does with the
 * same arguments, and it is out until its report; the driver releases the pad then,
 * where the strip has ended.  Those that keep none are no longer sent any: they are
 * dark at the return, no report follows, and the pads are as their board needs them.
 */
typedef struct smlm_color_led_functions {
	void	(*store)(const smlm_color_led_generator_t *generator,
		    void *place, uint32_t pixel, uint32_t wire);
	void	(*off)(const smlm_color_led_generator_t *generator,
		    void *place);
	void	(*start)(smlm_color_led_generator_t *generator, void *place,
		    uint32_t bytes);
	bool	(*darken)(smlm_color_led_generator_t *generator, void *place,
		    uint32_t bytes);
} smlm_color_led_functions_t;

/*
 * A generator, of which a board states the functions that serve it and its port's
 * part, which they alone read.  The driver keeps the rest for the strip that is
 * configured.  A handler and the engine's thread share the atomic words; dark changes
 * only while no frame is out, and the others do not change after the configuration.
 * ready is the flag of the strip that is configured.
 *
 * out is the place whose frame is the wire's, and null while the frame is the
 * program's: a generator with no frame out holds the address of no place, so the
 * memory of an engine that is given up is free once its generators are quiet.
 */
struct smlm_color_led_generator {
	const smlm_color_led_functions_t *functions;
	const void			*port;
	uint32_t			 pin;
	uint32_t			 pixels;	/* the strip's */
	uint32_t			 order;		/* a word but default */
	uint32_t			 end;		/* an end policy */
	_Atomic(void *)			 out;
	bool				 dark;		/* a reset's frame */
	_Atomic(uint32_t)		 ending;	/* 1 while a reset is due */
	_Atomic(uint32_t)		 refused;	/* 1 while it owes a signal */
	smlm_ready_t			 ready;
};

/*
 * The state of a strip's entry: the generator that serves it, the pad, and the order
 * of colors that its line means when it states none, a word of the kind.
 *
 * A strip's place begins with the address of its generator, as this does, by which
 * the driver finds the generator of what it is handed: the place, or this where the
 * entry states no storage since the port keeps the frame itself.  The driver writes
 * that word at the configuration, and what follows it is the port's.
 */
typedef struct smlm_color_led_strip {
	smlm_color_led_generator_t	*generator;
	uint32_t			 pin;
	uint32_t			 usual_order;
} smlm_color_led_strip_t;
static_assert(offsetof(smlm_color_led_strip_t, generator) == 0,
    "found as in a place");

/*
 * smlm_color_led_ended is the report of a frame that was out, and changes nothing
 * with none out.  smlm_color_led_ring is the port's, and rings its doorbell, from the
 * handler or the engine's thread.
 *
 * A configuration comes with no frame out: a host that gives an engine up waits
 * until its generators are quiet before it starts another.
 */
void		smlm_color_led_ring(void);
void		smlm_color_led_ended(smlm_color_led_generator_t *generator);

/* The driver, for an entry whose state is a smlm_color_led_strip_t. */
extern smlm_kinds_calls_ColorLed_strip_t smlm_color_led_calls;
smlm_device_configure_t		smlm_color_led_configure;
smlm_device_reset_t		smlm_color_led_reset;

/* Every end policy of the kind, which each entry admits. */
extern const uint8_t	smlm_color_led_every_end[SMLM_KINDS_ENDS_ColorLed_strip];

/*
 * The unit id of a strip on the pad pin, of the generator whose number among the
 * board's pins is generator_pin: a second strip of one generator is refused as a
 * second use of a pad is.
 */
#define	SMLM_COLOR_LED_UNIT(id, pin, generator_pin)			\
	[id] = { .pins = (const uint16_t[]){ (pin), (generator_pin) },	\
	    .pin_count = 2 },

/*
 * The entry of a strip of the unit in: its generator by, its usual order, and the
 * orders that it admits, from least to greatest in the kind's numbers, which are
 * the words' places in the kind's list.  An entry that admits a line without an
 * order has the word default among them, which stands beside grb and rgb.  A port's
 * declaration of a generator also declares three constants: by_pixels, the most
 * pixels of a strip; by_place_bytes, the bytes of a strip's place without its pixels;
 * and by_pixel_bytes, those of each pixel.  The entry's state is never written, and
 * lies with the board's table.
 */
#define	SMLM_COLOR_LED_ENTRY(in, printed, pad, by, usual, least_order,	\
	    greatest_order)						\
	SMLM_COLOR_LED_ENTRY_OF(in, printed, pad, by, usual,		\
	    least_order, greatest_order, 1, smlm_color_led_every_end,	\
	    SMLM_KINDS_ENDS_ColorLed_strip,				\
	    .storage = { .fixed = by##_place_bytes,			\
		.each = by##_pixel_bytes,				\
		.counted = SMLM_KINDS_PARAMETER_ColorLed_strip_pixels })

/*
 * The same of a generator that asks for more: the least pixels, and the count end
 * policies that it admits, of the array policies.  What follows is the entry's
 * storage, or nothing where the port keeps the frame itself.
 */
#define	SMLM_COLOR_LED_ENTRY_OF(in, printed, pad, by, usual,		\
	    least_order, greatest_order, least_pixels, policies, count, ...) \
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_ColorLed_strip],	\
	    .calls = smlm_color_led_calls, .reset = smlm_color_led_reset, \
	    .state = (void *)(uintptr_t)&(const smlm_color_led_strip_t){ \
		.generator = &(by), .pin = (pad),			\
		.usual_order = (usual) },				\
	    .configure = smlm_color_led_configure,			\
	    .ready = &(by).ready, .name = (printed),			\
	    .admits = (const smlm_range_t[]){				\
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] = {		\
		    (least_order), (greatest_order) },			\
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = {	\
		    (least_pixels), by##_pixels } },			\
	    .ends = (policies), .end_count = (count),			\
	    .unit = (in), .places = 1, __VA_ARGS__ },

#endif /* !SMLM_COLOR_LED_H */
