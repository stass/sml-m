/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of color LEDs over the scripted port.  The driver's source is
 * compiled in here with its atomic words and its starts instrumented, so that a
 * frame can end before any access and right after a start, as a handler may
 * interrupt the driver.
 */

#include <stdatomic.h>
#include <string.h>

#include "color_led_script.h"
#include "host_waits.h"
#include "pin.h"
#include "unit.h"

/*
 * The points, counted from 1 since the last arming, at which a frame that is out
 * ends; 0 for none.  The driver has none while it handles an end.
 */
static uint32_t ends_at[2];
static uint32_t point;
static bool handling;

static void
arm(uint32_t first, uint32_t second)
{
	ends_at[0] = first;
	ends_at[1] = second;
	point = 0;
}

static void
interrupted(void)
{
	if (handling || (++point != ends_at[0] && point != ends_at[1]))
		return;
	handling = true;
	(void)smlm_color_led_script_end();
	handling = false;
}

#undef atomic_load
#undef atomic_store
#define	atomic_load(word)						\
	(interrupted(), atomic_load_explicit((word), memory_order_seq_cst))
#define	atomic_store(word, value)					\
	(interrupted(),							\
	atomic_store_explicit((word), (value), memory_order_seq_cst))

#include SMLM_COLOR_LED_SOURCE

/* The scripted generator's functions, with a frame that may end as one returns. */
static void
start_and_interrupt(smlm_color_led_generator_t *generator, void *place,
    uint32_t bytes)
{
	smlm_rp2_generator_functions.start(generator, place, bytes);
	interrupted();
}

static bool
darken_and_interrupt(smlm_color_led_generator_t *generator, void *place,
    uint32_t bytes)
{
	const bool out = smlm_rp2_generator_functions.darken(generator, place,
	    bytes);

	interrupted();
	return (out);
}

enum {
	PAD = 5,
	PIXELS = 3,
	OK = 0,
	SET_BUSY = SMLM_KINDS_ERROR_ColorLed_strip_set_Busy,
	SET_RANGE = SMLM_KINDS_ERROR_ColorLed_strip_set_Range,
	SHOW_BUSY = SMLM_KINDS_ERROR_ColorLed_strip_show_Busy,
	OFF = SMLM_KINDS_END_ColorLed_strip_off,
	HOLD = SMLM_KINDS_END_ColorLed_strip_hold,
	GRB = SMLM_KINDS_WORD_ColorLed_strip_order_grb,
};

static smlm_color_led_functions_t functions;
static smlm_color_led_generator_t generator;
static smlm_color_led_strip_t strip = { &generator, PAD, GRB };
/* The strip's place, of which the driver has the first word and the port none. */
static smlm_color_led_generator_t *place;
static smlm_color_led_script_t *const port = &smlm_color_led_script;

static uint32_t
set(uint32_t index, uint32_t color)
{
	return ((uint32_t)
	    smlm_color_led_calls[SMLM_KINDS_OPERATION_ColorLed_strip_set](
	    &place, index, color, 0));
}

static uint32_t
show(void)
{
	return ((uint32_t)
	    smlm_color_led_calls[SMLM_KINDS_OPERATION_ColorLed_strip_show](
	    &place, 0, 0, 0));
}

/* No frame is out, for the program or for a reset, so nothing leads to a place. */
static bool
is_quiet(void)
{
	return (atomic_load(&generator.out) == NULL &&
	    atomic_load(&generator.ending) == 0);
}

/* The host that waits for that. */
static smlm_host_waits_t host = { .quiet = is_quiet };

static void
rung(void)
{
	(void)smlm_host_reads(&host);
}

/* A strip of PIXELS pixels whose configuration's frame is out, or has ended. */
static void
configure(uint32_t order, uint32_t end)
{
	const int64_t parameters[] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] = order,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = PIXELS,
	};

	memset(port, 0, sizeof(*port));
	functions = smlm_rp2_generator_functions;
	functions.start = start_and_interrupt;
	functions.darken = darken_and_interrupt;
	generator = (smlm_color_led_generator_t){ .functions = &functions };
	/* What a chip that lost no power may have left. */
	memset(port->frame, 0xff, sizeof(port->frame));
	place = NULL;
	smlm_color_led_configure(&strip, NULL, &place, parameters, NULL, end);
}

static bool
sent(uint32_t first, uint32_t second, uint32_t third)
{
	return (port->sent[0] == first && port->sent[1] == second &&
	    port->sent[2] == third);
}

/* The apps' start sends a dark frame, whatever the end policy. */
static void
test_configuration(smlm_unit_t *unit)
{
	for (uint32_t end = HOLD; end <= OFF; end++) {
		configure(GRB, end);
		SMLM_CHECK_EQ(unit, port->starts, 1);
		SMLM_CHECK(unit, sent(0, 0, 0));
		SMLM_CHECK_EQ(unit, port->pin, PAD);
		SMLM_CHECK_EQ(unit, port->pixels, PIXELS);
		SMLM_CHECK_EQ(unit, port->bytes, 3);
		SMLM_CHECK_EQ(unit, set(0, 1), SET_BUSY);
		SMLM_CHECK_EQ(unit, show(), SHOW_BUSY);
		SMLM_CHECK(unit, smlm_color_led_script_end());
		SMLM_CHECK_EQ(unit, port->starts, 1);
		SMLM_CHECK(unit, smlm_posix_pin_driven(PAD));
		SMLM_CHECK_EQ(unit, set(0, 1), OK);
		SMLM_CHECK_EQ(unit, port->forbidden, 0);
	}
}

/*
 * A set changes the frame alone; a show sends it as it is; from there both are
 * busy and nothing reaches the port; and then the frame is as it was sent.
 */
static void
test_frame(smlm_unit_t *unit)
{
	uint32_t stores;

	configure(GRB, OFF);
	SMLM_CHECK(unit, smlm_color_led_script_end());
	SMLM_CHECK_EQ(unit, set(0, 0x112233), OK);
	SMLM_CHECK_EQ(unit, set(2, 0x445566), OK);
	SMLM_CHECK_EQ(unit, port->starts, 1);
	SMLM_CHECK_EQ(unit, show(), OK);
	SMLM_CHECK_EQ(unit, port->starts, 2);
	SMLM_CHECK(unit, sent(0x22113300, 0, 0x55446600));
	stores = port->stores;
	SMLM_CHECK_EQ(unit, stores, 2);
	SMLM_CHECK_EQ(unit, set(1, 0xffffff), SET_BUSY);
	SMLM_CHECK_EQ(unit, set(PIXELS, 0), SET_BUSY);
	SMLM_CHECK_EQ(unit, show(), SHOW_BUSY);
	SMLM_CHECK_EQ(unit, port->stores, stores);
	SMLM_CHECK_EQ(unit, port->starts, 2);
	SMLM_CHECK(unit, smlm_color_led_script_end());
	SMLM_CHECK_EQ(unit, set(1, 0x778899), OK);
	SMLM_CHECK_EQ(unit, show(), OK);
	SMLM_CHECK(unit, sent(0x22113300, 0x88779900, 0x55446600));
	SMLM_CHECK_EQ(unit, port->offs, 1);
	SMLM_CHECK_EQ(unit, port->forbidden, 0);
}

/*
 * The bytes in each order, white sent only by a strip that has it, and those of a line
 * without an order, which are the entry's usual ones.
 */
static void
test_orders(smlm_unit_t *unit)
{
	static const struct {
		uint32_t	usual;
		uint32_t	order;
		uint32_t	bytes;
		uint32_t	wire;
	} orders[] = {
		{ GRB, GRB, 3, 0x22113300 },
		{ GRB, SMLM_KINDS_WORD_ColorLed_strip_order_rgb, 3, 0x11223300 },
		{ GRB, SMLM_KINDS_WORD_ColorLed_strip_order_rbg, 3, 0x11332200 },
		{ GRB, SMLM_KINDS_WORD_ColorLed_strip_order_gbr, 3, 0x22331100 },
		{ GRB, SMLM_KINDS_WORD_ColorLed_strip_order_brg, 3, 0x33112200 },
		{ GRB, SMLM_KINDS_WORD_ColorLed_strip_order_bgr, 3, 0x33221100 },
		{ GRB, SMLM_KINDS_WORD_ColorLed_strip_order_grbw, 4, 0x22113344 },
		{ GRB, SMLM_KINDS_WORD_ColorLed_strip_order_rgbw, 4, 0x11223344 },
		{ GRB, SMLM_KINDS_WORD_ColorLed_strip_order_default, 3, 0x22113300 },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_bgr,
		    SMLM_KINDS_WORD_ColorLed_strip_order_default, 3, 0x33221100 },
	};

	for (size_t i = 0; i < sizeof(orders) / sizeof(orders[0]); i++) {
		strip.usual_order = orders[i].usual;
		configure(orders[i].order, OFF);
		SMLM_CHECK(unit, smlm_color_led_script_end());
		SMLM_CHECK_EQ(unit, set(1, 0x44112233), OK);
		SMLM_CHECK_EQ(unit, show(), OK);
		SMLM_CHECK(unit, sent(0, orders[i].wire, 0));
		SMLM_CHECK_EQ(unit, port->bytes, orders[i].bytes);
	}
	strip.usual_order = GRB;
}

/* An index outside the strip that was configured stores nothing. */
static void
test_range(smlm_unit_t *unit)
{
	static const uint32_t outside[] = { PIXELS, UINT32_MAX, INT32_MAX,
	    (uint32_t)INT32_MIN };

	configure(GRB, OFF);
	SMLM_CHECK(unit, smlm_color_led_script_end());
	SMLM_CHECK_EQ(unit, (uint32_t)smlm_color_led_calls[
	    SMLM_KINDS_OPERATION_ColorLed_strip_length](&place, 0, 0, 0),
	    PIXELS);
	for (size_t i = 0; i < sizeof(outside) / sizeof(outside[0]); i++)
		SMLM_CHECK_EQ(unit, set(outside[i], 0xffffff), SET_RANGE);
	SMLM_CHECK_EQ(unit, port->stores, 0);
	SMLM_CHECK_EQ(unit, set(PIXELS - 1, 0xffffff), OK);
	SMLM_CHECK_EQ(unit, port->forbidden, 0);
}

/*
 * A holder ends with no frame out: the frame is turned off once, and under off it
 * is sent and the pad released.  The next holder's frame has its pixel alone.
 */
static void
test_end(smlm_unit_t *unit)
{
	for (uint32_t end = HOLD; end <= OFF; end++) {
		configure(GRB, end);
		SMLM_CHECK(unit, smlm_color_led_script_end());
		SMLM_CHECK_EQ(unit, set(0, 0x112233), OK);
		smlm_color_led_reset(&place, end);
		SMLM_CHECK_EQ(unit, port->offs, 2);
		SMLM_CHECK_EQ(unit, port->starts, end == OFF ? 2 : 1);
		if (end == OFF) {
			SMLM_CHECK(unit, sent(0, 0, 0));
			SMLM_CHECK_EQ(unit, set(1, 1), SET_BUSY);
			SMLM_CHECK(unit, smlm_color_led_script_end());
		}
		SMLM_CHECK_EQ(unit, smlm_posix_pin_driven(PAD), end == HOLD);
		SMLM_CHECK_EQ(unit, set(1, 0x112233), OK);
		SMLM_CHECK_EQ(unit, show(), OK);
		SMLM_CHECK(unit, sent(0, 0x22113300, 0));
		SMLM_CHECK(unit, smlm_posix_pin_driven(PAD));
		SMLM_CHECK_EQ(unit, port->forbidden, 0);
	}
}

/*
 * One reset, or two, of a holder whose frame is out, two frames ending at every
 * pair of points: no reset is lost, the frame that was out ends, the dark one
 * follows once for each reset that the one before had not left to do, and the
 * driver is quiet after it.
 */
static void
test_reset_during_frame(smlm_unit_t *unit)
{
	enum { POINTS = 14 };

	for (uint32_t end = HOLD; end <= OFF; end++)
	for (uint32_t resets = 1; resets <= 2; resets++)
	for (uint32_t first = 0; first <= POINTS; first++)
	for (uint32_t second = first; second <= POINTS; second++) {
		arm(0, 0);
		configure(GRB, end);
		SMLM_CHECK(unit, smlm_color_led_script_end());
		SMLM_CHECK_EQ(unit, set(0, 0x112233), OK);
		SMLM_CHECK_EQ(unit, show(), OK);
		arm(first, second);
		for (uint32_t i = 0; i < resets; i++)
			smlm_color_led_reset(&place, end);
		arm(0, 0);
		if (port->out != NULL)
			SMLM_CHECK_EQ(unit, show(), SHOW_BUSY);
		while (smlm_color_led_script_end())
			SMLM_CHECK(unit, port->starts <= 4);
		SMLM_CHECK_EQ(unit, port->forbidden, 0);
		SMLM_CHECK(unit, port->offs >= 2 && port->offs <= 1 + resets);
		if (first == 0 && second == 0)
			SMLM_CHECK_EQ(unit, port->offs, 2);
		SMLM_CHECK_EQ(unit, port->starts,
		    end == OFF ? 1 + port->offs : 2);
		if (end == OFF)
			SMLM_CHECK(unit, sent(0, 0, 0));
		SMLM_CHECK_EQ(unit, smlm_posix_pin_driven(PAD), end == HOLD);
		SMLM_CHECK_EQ(unit, set(1, 0x112233), OK);
		SMLM_CHECK_EQ(unit, show(), OK);
		SMLM_CHECK(unit, sent(0, 0x22113300, 0));
		SMLM_CHECK(unit, smlm_color_led_script_end());
		SMLM_CHECK_EQ(unit, show(), OK);
	}
}

/* Whether the strip has signaled, and rung the bell, since the last look. */
static bool
signaled(void)
{
	const bool ready = generator.ready.signaled != 0;
	const bool rung = port->rings != 0;

	generator.ready.signaled = 0;
	port->rings = 0;
	return (ready && rung);
}

/*
 * The frame of a show, of the configuration and of a reset is followed by a signal
 * where a set or a show was refused during it, not before its end, and by none
 * where nothing was.
 */
static void
test_signal(smlm_unit_t *unit)
{
	enum { NOTHING, A_SET, A_SHOW, CASES };

	for (uint32_t during = 0; during < 3; during++)
	for (uint32_t refused = NOTHING; refused < CASES; refused++) {
		configure(GRB, OFF);
		if (during > 0) {
			SMLM_CHECK(unit, smlm_color_led_script_end());
			SMLM_CHECK_EQ(unit, show(), OK);
		}
		if (during > 1) {
			SMLM_CHECK(unit, smlm_color_led_script_end());
			smlm_color_led_reset(&place, OFF);
		}
		if (refused == A_SET)
			SMLM_CHECK_EQ(unit, set(0, 1), SET_BUSY);
		if (refused == A_SHOW)
			SMLM_CHECK_EQ(unit, show(), SHOW_BUSY);
		SMLM_CHECK(unit, !signaled());
		SMLM_CHECK(unit, smlm_color_led_script_end());
		SMLM_CHECK_EQ(unit, signaled(), refused != NOTHING);
		SMLM_CHECK_EQ(unit, set(0, 1), OK);
		SMLM_CHECK(unit, !signaled());
	}
	/* One of an index that is none asks for nothing. */
	SMLM_CHECK_EQ(unit, set(PIXELS, 1), SET_RANGE);
	SMLM_CHECK_EQ(unit, show(), OK);
	SMLM_CHECK(unit, smlm_color_led_script_end());
	SMLM_CHECK(unit, !signaled());
	/* A refusal during a frame that a reset follows is told behind the reset. */
	SMLM_CHECK_EQ(unit, show(), OK);
	smlm_color_led_reset(&place, OFF);
	SMLM_CHECK_EQ(unit, set(0, 1), SET_BUSY);
	SMLM_CHECK(unit, smlm_color_led_script_end());
	SMLM_CHECK(unit, !signaled());
	SMLM_CHECK(unit, smlm_color_led_script_end());
	SMLM_CHECK(unit, signaled());
}

/*
 * The frame ends at every point of a set and of a show: one that is refused is
 * told, now or when the frame has ended.
 */
static void
test_signal_race(smlm_unit_t *unit)
{
	enum { POINTS = 6 };
	uint32_t refused;

	for (uint32_t shows = 0; shows <= 1; shows++)
	for (uint32_t at = 0; at <= POINTS; at++) {
		arm(0, 0);
		configure(GRB, OFF);
		arm(at, 0);
		refused = shows != 0 ? show() : set(0, 1);
		arm(0, 0);
		(void)smlm_color_led_script_end();
		SMLM_CHECK_EQ(unit, signaled(), refused != OK);
	}
}

/* A frame that ends as soon as it starts leaves the driver ready for the next. */
static void
test_short_frame(smlm_unit_t *unit)
{
	for (uint32_t i = 1; i <= 4; i++) {
		arm(i, 0);
		configure(GRB, OFF);
		(void)smlm_color_led_script_end();
		arm(i, 0);
		SMLM_CHECK_EQ(unit, show(), OK);
		(void)smlm_color_led_script_end();
		arm(0, 0);
		SMLM_CHECK_EQ(unit, show(), OK);
		SMLM_CHECK_EQ(unit, port->starts, 3);
		SMLM_CHECK_EQ(unit, port->forbidden, 0);
	}
}

/* Each of three holders, one after the other, ends with its own dark frame. */
static void
test_holders(smlm_unit_t *unit)
{
	arm(0, 0);
	configure(GRB, OFF);
	SMLM_CHECK(unit, smlm_color_led_script_end());
	for (uint32_t holder = 0; holder < 3; holder++) {
		SMLM_CHECK_EQ(unit, set(holder, 0x112233), OK);
		SMLM_CHECK_EQ(unit, show(), OK);
		SMLM_CHECK(unit, port->sent[holder] == 0x22113300);
		SMLM_CHECK(unit, port->sent[(holder + 1) % PIXELS] == 0);
		SMLM_CHECK(unit, port->sent[(holder + 2) % PIXELS] == 0);
		SMLM_CHECK(unit, smlm_color_led_script_end());
		SMLM_CHECK(unit, smlm_posix_pin_driven(PAD));
		smlm_color_led_reset(&place, OFF);
		SMLM_CHECK_EQ(unit, port->starts, 3 + 2 * holder);
		SMLM_CHECK(unit, smlm_color_led_script_end());
		SMLM_CHECK(unit, !smlm_posix_pin_driven(PAD));
	}
}

/* A second reset while the first one's dark frame is out changes nothing. */
static void
test_reset_during_reset(smlm_unit_t *unit)
{
	arm(0, 0);
	configure(GRB, OFF);
	SMLM_CHECK(unit, smlm_color_led_script_end());
	smlm_color_led_reset(&place, OFF);
	smlm_color_led_reset(&place, OFF);
	SMLM_CHECK(unit, smlm_color_led_script_end());
	SMLM_CHECK(unit, !smlm_color_led_script_end());
	SMLM_CHECK_EQ(unit, port->offs, 2);
	SMLM_CHECK_EQ(unit, port->starts, 2);
	SMLM_CHECK_EQ(unit, port->forbidden, 0);
}

/*
 * An engine given up while a frame is out: its place is the port's until the last
 * frame has ended, of which the host learns by a ring though nothing was refused.
 * From there no call leads to it, that of a port's quiesce among them.  The next
 * engine's place, of the same generator, is the only one that its calls reach.
 */
static void
test_places(smlm_unit_t *unit)
{
	const int64_t parameters[] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] = GRB,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = PIXELS,
	};
	smlm_color_led_generator_t *next = NULL;

	for (uint32_t end = HOLD; end <= OFF; end++) {
		configure(GRB, end);
		SMLM_CHECK(unit, smlm_color_led_script_end());
		SMLM_CHECK_EQ(unit, show(), OK);
		smlm_color_led_reset(&place, end);
		port->rung = rung;
		SMLM_CHECK(unit, !smlm_host_reads(&host));
		do {
			SMLM_CHECK(unit, port->place == &place);
			SMLM_CHECK(unit, atomic_load(&generator.out) == &place);
		} while (smlm_color_led_script_end() && port->out != NULL);
		SMLM_CHECK(unit, atomic_load(&generator.out) == NULL);
		SMLM_CHECK(unit, host.knows);
		SMLM_CHECK_EQ(unit, port->starts, end == OFF ? 3 : 2);
		/* The arena is another engine's, and the pad too. */
		place = NULL;
		smlm_pin_drive(PAD, false);
		smlm_color_led_ended(&generator);
		SMLM_CHECK_EQ(unit, port->starts, end == OFF ? 3 : 2);
		SMLM_CHECK_EQ(unit, port->offs, 2);
		SMLM_CHECK(unit, smlm_posix_pin_driven(PAD));
		next = NULL;
		smlm_color_led_configure(&strip, NULL, &next, parameters, NULL,
		    end);
		SMLM_CHECK(unit, port->place == &next && next == &generator);
		SMLM_CHECK(unit, smlm_color_led_script_end());
		SMLM_CHECK_EQ(unit, (uint32_t)smlm_color_led_calls[
		    SMLM_KINDS_OPERATION_ColorLed_strip_set](&next, 0, 1, 0), OK);
		SMLM_CHECK(unit, port->place == &next && place == NULL);
		SMLM_CHECK_EQ(unit, port->forbidden, 0);
	}
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_configuration),
		SMLM_UNIT_CASE(test_frame),
		SMLM_UNIT_CASE(test_orders),
		SMLM_UNIT_CASE(test_range),
		SMLM_UNIT_CASE(test_end),
		SMLM_UNIT_CASE(test_reset_during_frame),
		SMLM_UNIT_CASE(test_reset_during_reset),
		SMLM_UNIT_CASE(test_signal),
		SMLM_UNIT_CASE(test_signal_race),
		SMLM_UNIT_CASE(test_short_frame),
		SMLM_UNIT_CASE(test_holders),
		SMLM_UNIT_CASE(test_places),
	};

	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]),
	    argc, argv));
}
