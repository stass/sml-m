/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The parts that a page draws, each apart from any program: how bright a light is and
 * how high a buzzer sounds by the wave on its pin, the level of a button, what a
 * converter counts of a potentiometer, what a strip shows of the bytes on its line and a
 * panel of the words on its socket's, the dots of a screen by the bytes that it is sent,
 * which part of an I2C bus answers, the reading in a thermometer's pulses; and the rule
 * that places the parts, on the programs of spec/page (smlm_page_vectors.h).
 */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "dht.h"
#include "hand.h"
#include "hub75.h"
#include "i2c_pair.h"
#include "light.h"
#include "matrix.h"
#include "page.h"
#include "panel.h"
#include "pins.h"
#include "smlm_kind_ColorLed_strip.h"
#include "smlm_kind_I2c_device.h"
#include "smlm_page_vectors.h"
#include "ssd1306.h"
#include "strip.h"
#include "unit.h"

/* The board asks for a clock, and nothing here runs. */
double
smlm_page_clock(void)
{
	return (0);
}

static void
test_level(smlm_unit_t *unit)
{
	smlm_page_light_t light = { .began = 0 };

	SMLM_CHECK(unit, smlm_page_light_share(&light, 0) == 0);
	smlm_page_light_set(&light, true, 0);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 0) == 1);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 100) == 1);
	/* High for 25 of 100, in two parts, and set twice to what it is. */
	smlm_page_light_set(&light, true, 110);
	smlm_page_light_set(&light, false, 120);
	smlm_page_light_set(&light, false, 130);
	smlm_page_light_set(&light, true, 195);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 200) == 0.25);
	/* What was before the span counts no more, but for the level. */
	smlm_page_light_set(&light, false, 250);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 300) == 0.5);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 400) == 0);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 400) == 0);
}


/* The share of a wave is that of the time in it that is high, however it is asked. */
static void
test_wave(smlm_unit_t *unit)
{
	smlm_page_light_t light = { .began = 0 };

	/* A quarter of each 1 ms, from 100 us on, over whole periods. */
	smlm_page_light_wave(&light, 1000000, 250000, 100);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 100) == 0);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 10100) == 0.25);
	/* A period in three parts: high, half of the fall, and low. */
	SMLM_CHECK(unit, smlm_page_light_share(&light, 10300) == 1);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 10400) == 0.5);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 11100) == 0);
	/* The same wave again changes nothing. */
	smlm_page_light_wave(&light, 1000000, 250000, 11600);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 12100) == 0.25);
	/* Another waits for the end of the period, and the last of several has it. */
	smlm_page_light_wave(&light, 2000000, 2000000, 12600);
	smlm_page_light_wave(&light, 2000000, 1000000, 12700);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 13100) == 0.25);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 14100) == 1);
	/* A level is there at once. */
	smlm_page_light_wave(&light, 1000000, 500000, 14100);
	smlm_page_light_set(&light, false, 14100);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 20000) == 0);
	/* A wave that is changed more often than it has periods is as bright as it says. */
	for (uint64_t now = 20000; now < 220000; now += 1000)
		smlm_page_light_wave(&light, 20000000,
		    now / 1000 % 2 == 0 ? 2000000 : 2000001, now);
	SMLM_CHECK(unit, fabs(smlm_page_light_share(&light, 220000) - 0.1) < 1e-6);
	smlm_page_light_set(&light, false, 220000);
	/* The latest time that the clock has. */
	smlm_page_light_wave(&light, 1000000, 500000, 220000);
	SMLM_CHECK(unit, smlm_page_light_share(&light, (UINT64_C(1) << 53) - 1) > 0.49);
}

static void
test_pitch(smlm_unit_t *unit)
{
	smlm_page_light_t light = { .began = 0 };

	SMLM_CHECK(unit, smlm_page_light_pitch(&light) == 0);
	smlm_page_light_wave(&light, 2000000, 1000000, 0);
	SMLM_CHECK(unit, smlm_page_light_pitch(&light) == 500);
	smlm_page_light_wave(&light, 2000000, 1, 0);
	SMLM_CHECK(unit, smlm_page_light_pitch(&light) == 500);
	smlm_page_light_set(&light, true, 0);
	SMLM_CHECK(unit, smlm_page_light_pitch(&light) == 0);
	smlm_page_light_set(&light, false, 0);
	SMLM_CHECK(unit, smlm_page_light_pitch(&light) == 0);
}

static void
test_level_of_a_button(smlm_unit_t *unit)
{
	SMLM_CHECK(unit, smlm_page_button_level(true, false));
	SMLM_CHECK(unit, !smlm_page_button_level(true, true));
	SMLM_CHECK(unit, !smlm_page_button_level(false, false));
	SMLM_CHECK(unit, smlm_page_button_level(false, true));
}

static void
test_turn(smlm_unit_t *unit)
{
	SMLM_CHECK_EQ(unit, smlm_page_turned_count(0), 0);
	SMLM_CHECK_EQ(unit, smlm_page_turned_count(32768), 2048);
	SMLM_CHECK_EQ(unit, smlm_page_turned_count(UINT16_MAX), 4095);
	for (uint32_t turn = 1; turn <= UINT16_MAX; turn++)
		SMLM_CHECK(unit, smlm_page_turned_count(turn) -
		    smlm_page_turned_count(turn - 1) <= 1);
}

/* A time by which the line has rested behind all that a test sends. */
#define	LATER	UINT64_C(1000000000)

static void
send(smlm_page_strip_t *strip, const uint8_t bytes[], uint32_t count, uint64_t now)
{
	for (uint32_t i = 0; i < count; i++)
		smlm_page_strip_byte(strip, bytes[i], now);
}

/* An LED takes 9, 5, 2 and, of a white one, 200, in the order of its bytes. */
static void
test_order_of_colors(smlm_unit_t *unit)
{
	static const struct {
		uint32_t	order;
		uint8_t		red, green, blue;
	} orders[] = {
		{ SMLM_KINDS_WORD_ColorLed_strip_order_grb, 5, 9, 2 },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_rgb, 9, 5, 2 },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_rbg, 9, 2, 5 },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_gbr, 2, 9, 5 },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_brg, 5, 2, 9 },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_bgr, 2, 5, 9 },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_grbw, 205, 209, 202 },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_rgbw, 209, 205, 202 },
	};
	static const uint8_t bytes[] = { 9, 5, 2, 200, 100, 0, 0, 200 };
	static smlm_page_strip_t strip;

	for (size_t i = 0; i < sizeof(orders) / sizeof(orders[0]); i++) {
		const bool white = orders[i].red > 200;

		smlm_page_strip_lay(&strip, 1, orders[i].order);
		send(&strip, bytes, white ? 4 : 3, 0);
		SMLM_CHECK_EQ(unit, smlm_page_strip_colors(&strip, LATER)[0],
		    orders[i].red);
		SMLM_CHECK_EQ(unit, smlm_page_strip_colors(&strip, LATER)[1],
		    orders[i].green);
		SMLM_CHECK_EQ(unit, smlm_page_strip_colors(&strip, LATER)[2],
		    orders[i].blue);
	}
	/* No color is above the greatest. */
	smlm_page_strip_lay(&strip, 1, SMLM_KINDS_WORD_ColorLed_strip_order_rgbw);
	send(&strip, &bytes[4], 4, 0);
	SMLM_CHECK_EQ(unit, smlm_page_strip_colors(&strip, LATER)[0], UINT8_MAX);
	SMLM_CHECK_EQ(unit, smlm_page_strip_colors(&strip, LATER)[1], 200);
}

/*
 * Two LEDs: what is sent for a third is gone, what is sent for one alone leaves the other
 * as it was, and bytes behind a rest that is too short are still those of the same frame.
 */
static void
test_frames_of_a_strip(smlm_unit_t *unit)
{
	static const uint8_t three[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9 };
	static const uint8_t one[] = { 11, 12, 13 };
	enum { BYTE_NS = 10000, LATCH_NS = 300000 };
	static smlm_page_strip_t strip;
	const uint64_t sent = sizeof(three) * BYTE_NS;
	const uint8_t *shown;

	smlm_page_strip_lay(&strip, 2, SMLM_KINDS_WORD_ColorLed_strip_order_rgb);
	send(&strip, three, sizeof(three), 0);
	shown = smlm_page_strip_colors(&strip, sent + LATCH_NS - 1);
	SMLM_CHECK_EQ(unit, shown[0], 0);
	shown = smlm_page_strip_colors(&strip, sent + LATCH_NS);
	SMLM_CHECK_EQ(unit, memcmp(shown, three, 6), 0);
	SMLM_CHECK_EQ(unit, shown[6], 0);

	send(&strip, one, sizeof(one), LATER);
	shown = smlm_page_strip_colors(&strip, 2 * LATER);
	SMLM_CHECK_EQ(unit, memcmp(shown, one, 3), 0);
	SMLM_CHECK_EQ(unit, memcmp(&shown[3], &three[3], 3), 0);

	send(&strip, three, 6, 2 * LATER);
	send(&strip, one, 3, 2 * LATER + 6 * BYTE_NS + LATCH_NS - 1);
	shown = smlm_page_strip_colors(&strip, 3 * LATER);
	SMLM_CHECK_EQ(unit, memcmp(shown, three, 6), 0);
}

/* The longest strip, each LED of four bytes. */
static void
test_longest_strip(smlm_unit_t *unit)
{
	static smlm_page_strip_t strip;
	const uint8_t *shown;

	smlm_page_strip_lay(&strip, SMLM_PAGE_STRIP_LEDS,
	    SMLM_KINDS_WORD_ColorLed_strip_order_grbw);
	for (uint32_t i = 0; i < SMLM_PAGE_STRIP_LEDS + 1; i++)
		send(&strip, (const uint8_t[]){ 0, i % 251, 0, 0 }, 4, 0);
	shown = smlm_page_strip_colors(&strip, LATER);
	for (uint32_t i = 0; i < SMLM_PAGE_STRIP_LEDS; i++)
		SMLM_CHECK_EQ(unit, shown[3 * i], i % 251);
}

/* Rows on the pins from 1 on, and columns on those from 11 on. */
static const smlm_page_matrix_wires_t in_rows = {
	.rows = { 1, 2, 3, 4, 5 }, .columns = { 11, 12, 13, 14, 15 }
};
enum { A_ROW_US = 3000, WHOLE = 255 };

static void
drive(smlm_page_matrix_t *matrix, uint32_t pin, bool high, uint64_t now)
{
	smlm_page_matrix_drive(matrix, &in_rows, pin, high ? SMLM_PAGE_LEVEL_HIGH :
	    SMLM_PAGE_LEVEL_LOW, now);
}

/* Lights the row y for its turn, with the LED of the column x in it for the time lit. */
static void
light_row(smlm_page_matrix_t *matrix, uint32_t y, uint32_t x, uint32_t lit,
    uint64_t *now)
{
	for (uint32_t i = 0; i < SMLM_PAGE_MATRIX_COLUMNS; i++)
		drive(matrix, in_rows.columns[i], i != x, *now);
	drive(matrix, in_rows.rows[y], true, *now);
	drive(matrix, in_rows.columns[x], true, *now + lit);
	*now += A_ROW_US;
	drive(matrix, in_rows.rows[y], false, *now);
}

static uint32_t
red_of(smlm_page_matrix_t *matrix, uint32_t y, uint32_t x, uint64_t now)
{
	return (smlm_page_matrix_colors(matrix, now)[
	    3 * (y * SMLM_PAGE_MATRIX_COLUMNS + x)]);
}

/* A picture whose LED in each row is another, one of them lit for a third of its turn. */
static uint64_t
light_round(smlm_page_matrix_t *matrix, uint64_t now, uint32_t shift)
{
	for (uint32_t y = 0; y < SMLM_PAGE_MATRIX_ROWS; y++)
		light_row(matrix, y, (2 * y + shift) % SMLM_PAGE_MATRIX_COLUMNS,
		    y == 3 ? A_ROW_US / 3 : A_ROW_US, &now);
	return (now);
}

/*
 * Each round is told once the next one begins, whole and with nothing of another; an LED
 * that is lit for less of its row's turn is less bright.
 */
static void
test_matrix(smlm_unit_t *unit)
{
	uint64_t now = 1234567;
	smlm_page_matrix_t matrix = smlm_page_matrix_from(0);

	now = light_round(&matrix, now, 1);
	SMLM_CHECK_EQ(unit, red_of(&matrix, 0, 1, now), 0);
	for (uint32_t shift = 2; shift < 5; shift++) {
		now = light_round(&matrix, now, shift);
		for (uint32_t y = 0; y < SMLM_PAGE_MATRIX_ROWS; y++)
			for (uint32_t x = 0; x < SMLM_PAGE_MATRIX_COLUMNS; x++)
				SMLM_CHECK_EQ(unit, red_of(&matrix, y, x, now),
				    (2 * y + shift - 1) % 5 != x ? 0 :
				    y == 3 ? 8 * WHOLE / 15 : WHOLE);
	}
	SMLM_CHECK_EQ(unit, smlm_page_matrix_colors(&matrix, now)[4], 0);
}

/*
 * An LED that is lit and stays so is seen within a round's longest time, and stays seen
 * however long nobody looks; and it is dark as soon behind the last of it.
 */
static void
test_matrix_at_rest(smlm_unit_t *unit)
{
	const uint64_t hour = 3600ull * 1000000;
	smlm_page_matrix_t matrix = smlm_page_matrix_from(0);

	drive(&matrix, in_rows.rows[4], true, 100);
	SMLM_CHECK_EQ(unit, red_of(&matrix, 4, 0, hour), 0);
	drive(&matrix, in_rows.columns[0], false, hour);
	SMLM_CHECK_EQ(unit, red_of(&matrix, 4, 0, hour + 100000), WHOLE);
	SMLM_CHECK_EQ(unit, red_of(&matrix, 4, 0, 3 * hour + 1), WHOLE);
	SMLM_CHECK_EQ(unit, red_of(&matrix, 3, 0, 3 * hour + 1), 0);
	smlm_page_matrix_drive(&matrix, &in_rows, in_rows.rows[4],
	    SMLM_PAGE_LEVEL_RELEASED, 3 * hour + 2);
	SMLM_CHECK_EQ(unit, red_of(&matrix, 4, 0, 3 * hour + 100002), 0);
}

/* A row that is pulsed within its turn, as to dim it, is still one row of the round. */
static void
test_matrix_pulsed(smlm_unit_t *unit)
{
	enum { PULSE_US = 200, PULSES = 6 };
	uint64_t now = 0;
	smlm_page_matrix_t matrix = smlm_page_matrix_from(0);

	drive(&matrix, in_rows.columns[2], false, now);
	for (uint32_t turn = 0; turn < 3 * SMLM_PAGE_MATRIX_ROWS; turn++) {
		for (uint32_t i = 0; i < 2 * PULSES; i++, now += PULSE_US)
			drive(&matrix, in_rows.rows[turn % SMLM_PAGE_MATRIX_ROWS],
			    i % 2 == 0, now);
		for (uint32_t y = 0; y < SMLM_PAGE_MATRIX_ROWS &&
		    turn >= SMLM_PAGE_MATRIX_ROWS; y++)
			SMLM_CHECK_EQ(unit, red_of(&matrix, y, 2, now),
			    8 * WHOLE / 10);
	}
}

/* The status of a screen: lit, and dark. */
enum { STATUS_LIT = 0x03, STATUS_DARK = 0x43 };

/*
 * The chip's voltage on, bytes to the right and then down, column 0 at the left and row 0
 * at the top, and lit; and a window of the columns 5 and 6 in the pages 2 and 3, whose
 * bytes are the third.
 */
static const uint8_t lights_up[] = { 0x00, 0x8d, 0x14, 0x20, 0x00, 0xa1, 0xc8, 0xaf };
static const uint8_t opens[] = { 0x00, 0x21, 5, 6, 0x22, 2, 3 };
static const uint8_t fills[] = { 0x40, 0x01, 0x80, 0xff, 0x00 };

/* A color for each part of each LED, unlike those of the LEDs around it. */
static uint32_t
color_part(uint32_t led, uint32_t part)
{
	return ((led * (7 + 6 * part) + led / SMLM_HUB75_COLUMNS * 31) % 256);
}

SMLM_HUB75_PANEL(wall);

/*
 * The board's own driver of such a panel writes the words, and each LED shows the color
 * that it was set to; with two of the lines exchanged, those two colors are.
 */
static void
test_panel(smlm_unit_t *unit)
{
	static smlm_hub75_place_t place;
	static uint8_t colors[SMLM_PAGE_PANEL_BYTES];
	const smlm_hub75_list_t *const list = &place.frames[0].list;

	(void)smlm_hub75_functions.darken(&wall, &place, 3);
	for (uint32_t i = 0; i < SMLM_HUB75_PIXELS; i++)
		smlm_hub75_functions.store(&wall, &place, i, color_part(i, 0) << 24 |
		    color_part(i, 1) << 16 | color_part(i, 2) << 8);
	smlm_page_panel_light(list, "rgb", colors);
	for (uint32_t i = 0; i < SMLM_PAGE_PANEL_BYTES; i++)
		SMLM_CHECK_EQ(unit, colors[i], color_part(i / 3, i % 3));
	/* An order that is not its own inverse: the first color sent is an LED's green. */
	smlm_page_panel_light(list, "gbr", colors);
	for (uint32_t i = 0; i < SMLM_PAGE_PANEL_BYTES; i++)
		SMLM_CHECK_EQ(unit, colors[i], color_part(i / 3, (i + 2) % 3));
}

static void
test_screen(smlm_unit_t *unit)
{
	smlm_ssd1306_t chip;
	uint8_t status;

	smlm_ssd1306_power_on(&chip);
	smlm_ssd1306_exchange(&chip, opens, sizeof(opens), &status, 1);
	SMLM_CHECK_EQ(unit, status, STATUS_DARK);
	SMLM_CHECK_EQ(unit, smlm_ssd1306_glass(&chip, 2, 5), 0);
	smlm_ssd1306_exchange(&chip, lights_up, sizeof(lights_up), &status, 1);
	SMLM_CHECK_EQ(unit, status, STATUS_LIT);
	smlm_ssd1306_exchange(&chip, opens, sizeof(opens), NULL, 0);
	smlm_ssd1306_exchange(&chip, fills, sizeof(fills), NULL, 0);
	SMLM_CHECK_EQ(unit, smlm_ssd1306_glass(&chip, 2, 5), 0x01);
	SMLM_CHECK_EQ(unit, smlm_ssd1306_glass(&chip, 2, 6), 0x80);
	SMLM_CHECK_EQ(unit, smlm_ssd1306_glass(&chip, 3, 5), 0xff);
	SMLM_CHECK_EQ(unit, smlm_ssd1306_glass(&chip, 3, 6), 0x00);
	/* The word for the dark, and then a byte that is no first one. */
	smlm_ssd1306_exchange(&chip, (const uint8_t[]){ 0x00, 0xae }, 2, NULL, 0);
	SMLM_CHECK_EQ(unit, smlm_ssd1306_glass(&chip, 3, 5), 0);
	smlm_ssd1306_exchange(&chip, lights_up, sizeof(lights_up), NULL, 0);
	SMLM_CHECK_EQ(unit, smlm_ssd1306_glass(&chip, 3, 5), 0xff);
	smlm_ssd1306_exchange(&chip, (const uint8_t[]){ 0x01 }, 1, NULL, 0);
	SMLM_CHECK_EQ(unit, smlm_ssd1306_glass(&chip, 3, 5), 0);
}

/* The board's entry of the bus, or null. */
static const smlm_device_t *
bus_entry(void)
{
	for (uint32_t i = 0; i < smlm_board.device_count; i++)
		if (strcmp(smlm_board.devices[i].name, "I2C") == 0)
			return (&smlm_board.devices[i]);
	return (NULL);
}

/*
 * Sends the bytes to the address, by the driver as the engine calls it, for a reply of
 * wanted bytes: the first of them; or NOTHING for none; or the case of the answer's error
 * above ERROR; or BROKEN, where the driver takes no exchange or lends another count.
 */
enum { ERROR = 0x100, NOTHING = 0x200, BROKEN = 0x300 };

static uint32_t
exchange_at(uint32_t address, const uint8_t *sent, uint32_t count, uint32_t wanted)
{
	static alignas(SMLM_ARENA_ALIGN) uint8_t place[256];
	const smlm_device_t *const entry = bus_entry();
	const smlm_scope_t *const exchange =
	    &entry->scopes[SMLM_KINDS_OPERATION_I2c_device_exchange];
	const smlm_scope_t *const outcome =
	    &entry->scopes[SMLM_KINDS_OPERATION_I2c_device_answer];
	const int64_t parameters[SMLM_KINDS_PARAMETERS_I2c_device] = {
		[SMLM_KINDS_PARAMETER_I2c_device_address] = address,
		[SMLM_KINDS_PARAMETER_I2c_device_speed] = 400000 };
	smlm_lent_t lent;
	uint32_t answer;

	if (entry->storage.fixed > sizeof(place))
		return (BROKEN);
	memset(place, 0, sizeof(place));
	entry->configure(entry->state, entry->ready, place, parameters, NULL, 0);
	if (exchange->open(place, wanted, 0, 0, &lent) != 0 || lent.length < count)
		return (BROKEN);
	memcpy(lent.room, sent, count);
	exchange->close(place, count);
	/* No time passes before the outcome is there. */
	answer = (uint32_t)outcome->open(place, 0, 0, 0, &lent);
	if (answer != 0)
		return (ERROR | answer);
	answer = lent.length != wanted ? BROKEN : wanted == 0 ? NOTHING : lent.bytes[0];
	outcome->close(place, lent.length);
	return (answer);
}

/* Two screens, each at its address and with a glass of its own, and nobody at others. */
static void
test_addresses(smlm_unit_t *unit)
{
	enum { NOBODY = ERROR | SMLM_KINDS_ERROR_I2c_device_answer_NoAnswer };

	smlm_page_i2c_clear();
	SMLM_CHECK_EQ(unit, exchange_at(0x3e, opens, sizeof(opens), 1), NOBODY);
	SMLM_CHECK_EQ(unit, exchange_at(0x3c, lights_up, sizeof(lights_up), 1),
	    STATUS_LIT);
	SMLM_CHECK_EQ(unit, exchange_at(0x3d, opens, sizeof(opens), 1), STATUS_DARK);
	SMLM_CHECK_EQ(unit, exchange_at(0x68, opens, 0, 1), NOBODY);
	/* As the board's controller has it, an address alone is no question. */
	SMLM_CHECK_EQ(unit, exchange_at(0x68, opens, 0, 0), NOTHING);
	(void)exchange_at(0x3c, opens, sizeof(opens), 1);
	(void)exchange_at(0x3c, fills, sizeof(fills), 1);
	/* The first byte of the picture is the column 5 from the row 16 down. */
	for (uint32_t row = 16; row < 24; row++)
		SMLM_CHECK_EQ(unit, smlm_page_i2c_dots(0x3c)[
		    row * SMLM_PAGE_SCREEN_COLUMNS + 5], row == 16);
	SMLM_CHECK_EQ(unit, smlm_page_i2c_dots(0x3c)[23 * SMLM_PAGE_SCREEN_COLUMNS + 6],
	    1);
	SMLM_CHECK_EQ(unit, smlm_page_i2c_dots(0x3d)[23 * SMLM_PAGE_SCREEN_COLUMNS + 6],
	    0);
	SMLM_CHECK(unit, smlm_page_i2c_dots(0x3e) == NULL);
	/* The next program finds each of them as it is with its first power. */
	smlm_page_i2c_clear();
	SMLM_CHECK_EQ(unit, exchange_at(0x3c, opens, sizeof(opens), 1), STATUS_DARK);
}

/*
 * The bits in the sensor's times behind a pulse, by the windows of the sheets: false
 * where a time is in none, or the last byte is not the sum of the others.
 */
static bool
read_bits(smlm_dht_t sensor, const smlm_dht_bits_t *sent, uint8_t out[SMLM_DHT_BYTES])
{
	const uint32_t wait = smlm_dht_time(sensor, sent, 0);
	const uint32_t low = smlm_dht_time(sensor, sent, 1);
	const uint32_t high = smlm_dht_time(sensor, sent, 2);

	if (wait < 10 || wait > 200 || low < 75 || low > 88 || high < 75 || high > 92)
		return (false);
	for (uint32_t bit = 0; bit < 40; bit++) {
		const uint32_t before = smlm_dht_time(sensor, sent, 3 + 2 * bit);
		const uint32_t time = smlm_dht_time(sensor, sent, 4 + 2 * bit);
		const bool is_one = time >= 68 && time <= 75;

		if (before < 48 || before > 58 ||
		    (!is_one && (time < 22 || time > 30)))
			return (false);
		out[bit / 8] = (uint8_t)(out[bit / 8] << 1 | (is_one ? 1 : 0));
	}
	return ((uint8_t)(out[0] + out[1] + out[2] + out[3]) == out[4]);
}

/* Whether the pulses of a DHT22 with the reading are read as that. */
static bool
dht22_says(int32_t temperature, uint32_t humidity)
{
	const smlm_dht_bits_t sent = smlm_dht_bits(&(const smlm_dht_reading_t){
	    .sensor = SMLM_DHT22, .temperature = temperature,
	    .humidity = humidity });
	uint8_t b[SMLM_DHT_BYTES];
	int32_t size;

	if (!read_bits(SMLM_DHT22, &sent, b))
		return (false);
	size = (b[2] & 0x7f) * 256 + b[3];
	return (b[0] * 256u + b[1] == humidity &&
	    ((b[2] & 0x80) != 0 ? -size : size) == temperature);
}

/* The same of a DHT11, whose humidity is in whole percents. */
static bool
dht11_says(int32_t temperature, uint32_t humidity)
{
	const smlm_dht_bits_t sent = smlm_dht_bits(&(const smlm_dht_reading_t){
	    .sensor = SMLM_DHT11, .temperature = temperature,
	    .humidity = humidity });
	uint8_t b[SMLM_DHT_BYTES];
	int32_t size;

	if (!read_bits(SMLM_DHT11, &sent, b))
		return (false);
	size = b[2] * 10 + (b[3] & 0x7f);
	return (b[0] * 10u == humidity && b[1] == 0 && (b[3] & 0x7f) < 10 &&
	    ((b[3] & 0x80) != 0 ? -size : size) == temperature);
}

/* An example of each maker's sheet, as the sheet has its bytes. */
static void
test_dht_sheets(smlm_unit_t *unit)
{
	static const smlm_dht_reading_t dht22 = { .sensor = SMLM_DHT22,
	    .temperature = -101, .humidity = 652 };
	static const smlm_dht_reading_t dht11 = { .sensor = SMLM_DHT11,
	    .temperature = 260, .humidity = 330 };
	const smlm_dht_bits_t of_dht22 = smlm_dht_bits(&dht22);
	const smlm_dht_bits_t of_dht11 = smlm_dht_bits(&dht11);

	SMLM_CHECK(unit, memcmp(of_dht22.bytes, "\x02\x8c\x80\x65\x73",
	    SMLM_DHT_BYTES) == 0);
	SMLM_CHECK(unit, memcmp(of_dht11.bytes, "\x21\x00\x1a\x00\x3b",
	    SMLM_DHT_BYTES) == 0);
}

/* Each value of a slider beside one of the other. */
static void
test_dht_reading(smlm_unit_t *unit)
{
	for (uint32_t humidity = 0; humidity <= 1000; humidity++)
		SMLM_CHECK(unit, dht22_says(210, humidity));
	for (int32_t temperature = -400; temperature <= 800; temperature++)
		SMLM_CHECK(unit, dht22_says(temperature, 450));
	for (uint32_t humidity = 50; humidity <= 1000; humidity += 10)
		SMLM_CHECK(unit, dht11_says(210, humidity));
	for (int32_t temperature = -200; temperature <= 600; temperature++)
		SMLM_CHECK(unit, dht11_says(temperature, 450));
}

/* The least pulse of each. */
static void
test_dht_answers(smlm_unit_t *unit)
{
	SMLM_CHECK(unit, !smlm_dht_answers(SMLM_DHT22, 999));
	SMLM_CHECK(unit, smlm_dht_answers(SMLM_DHT22, 1000));
	SMLM_CHECK(unit, !smlm_dht_answers(SMLM_DHT11, 17999));
	SMLM_CHECK(unit, smlm_dht_answers(SMLM_DHT11, 18000));
}

static void
test_placing(smlm_unit_t *unit)
{
	for (size_t i = 0; i < sizeof(smlm_page_vectors) /
	    sizeof(smlm_page_vectors[0]); i++) {
		const smlm_page_vector_t *v = &smlm_page_vectors[i];
		const smlm_page_part_t part =
		    smlm_page_part_of(&v->held, v->of_kind, v->libraries);

		if (part != v->part)
			printf("%s:\n", v->name);
		SMLM_CHECK_EQ(unit, part, v->part);
	}
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_level),
		SMLM_UNIT_CASE(test_wave),
		SMLM_UNIT_CASE(test_pitch),
		SMLM_UNIT_CASE(test_level_of_a_button),
		SMLM_UNIT_CASE(test_turn),
		SMLM_UNIT_CASE(test_order_of_colors),
		SMLM_UNIT_CASE(test_frames_of_a_strip),
		SMLM_UNIT_CASE(test_longest_strip),
		SMLM_UNIT_CASE(test_panel),
		SMLM_UNIT_CASE(test_matrix),
		SMLM_UNIT_CASE(test_matrix_at_rest),
		SMLM_UNIT_CASE(test_matrix_pulsed),
		SMLM_UNIT_CASE(test_screen),
		SMLM_UNIT_CASE(test_addresses),
		SMLM_UNIT_CASE(test_dht_answers),
		SMLM_UNIT_CASE(test_dht_sheets),
		SMLM_UNIT_CASE(test_dht_reading),
		SMLM_UNIT_CASE(test_placing),
	};

	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
