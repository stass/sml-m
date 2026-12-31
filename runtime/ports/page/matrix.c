/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * LEDs in rows and columns: matrix.h.
 *
 * Seeded faults: SMLM_PAGE_SEED_LED_RIGHT has each LED show what the one before it in its
 * row is to; SMLM_PAGE_SEED_ANY_TIME takes an LED that was lit at all in a round for one
 * that was for all of its turn.
 */

#include "matrix.h"

enum { ROWS = SMLM_PAGE_MATRIX_ROWS, COLUMNS = SMLM_PAGE_MATRIX_COLUMNS, RED = 0 };

static_assert(ROWS <= 32 && COLUMNS <= 32, "a bit for each");

smlm_page_matrix_t
smlm_page_matrix_from(uint64_t now)
{
	return ((smlm_page_matrix_t){ .began = now, .counted = now });
}

/* Counts for each LED that is lit the time until now. */
static void
count_to(smlm_page_matrix_t *matrix, uint64_t now)
{
	const uint32_t time = (uint32_t)(now - matrix->counted);

	for (uint32_t y = 0; y < ROWS; y++)
		for (uint32_t x = 0; x < COLUMNS; x++)
			if ((matrix->high >> y & matrix->low >> x & 1) != 0)
				matrix->lit[y * COLUMNS + x] += time;
	matrix->counted = now;
}

static_assert((uint64_t)SMLM_PAGE_MATRIX_ROUND_US * SMLM_PAGE_MATRIX_FULL_PART *
    UINT8_MAX <= UINT32_MAX, "the light of a whole round");

/* The light of an LED that was lit for so long in a round of so long, of 255. */
static uint8_t
light_of(uint32_t lit, uint32_t round)
{
#ifdef SMLM_PAGE_SEED_ANY_TIME
	return (lit > 0 && round > 0 ? UINT8_MAX : 0);
#else
	const uint32_t light = lit * SMLM_PAGE_MATRIX_FULL_PART * UINT8_MAX / round;

	return (light < UINT8_MAX ? (uint8_t)light : UINT8_MAX);
#endif
}

/* The LED whose light the one of that number shows. */
static uint32_t
shown_at(uint32_t led)
{
#ifdef SMLM_PAGE_SEED_LED_RIGHT
	return (led / COLUMNS * COLUMNS + (led + COLUMNS - 1) % COLUMNS);
#else
	return (led);
#endif
}

/* Ends the round at the time now, up to which all is counted, and begins another. */
static void
end_round(smlm_page_matrix_t *matrix, uint64_t now)
{
	const uint32_t round = (uint32_t)(now - matrix->began);

	for (uint32_t led = 0; led < SMLM_PAGE_MATRIX_LEDS && round > 0; led++)
		matrix->colors[3 * led + RED] =
		    light_of(matrix->lit[shown_at(led)], round);
	__builtin_memset(matrix->lit, 0, sizeof(matrix->lit));
	matrix->risen = 0;
	matrix->began = now;
}

/*
 * Counts until now, and ends the rounds that are over by their time.  Nothing changed since
 * the last count, so of all rounds behind the first the last shows what each does.
 */
static void
pass_to(smlm_page_matrix_t *matrix, uint64_t now)
{
	const uint64_t longest = SMLM_PAGE_MATRIX_ROUND_US;

	if (now - matrix->began >= longest) {
		count_to(matrix, matrix->began + longest);
		end_round(matrix, matrix->counted);
	}
	if (now - matrix->began >= longest) {
		matrix->began += ((now - matrix->began) / longest - 1) * longest;
		matrix->counted = matrix->began;
		count_to(matrix, matrix->began + longest);
		end_round(matrix, matrix->counted);
	}
	count_to(matrix, now);
}

static uint32_t
with_bit(uint32_t bits, uint32_t bit, bool is_set)
{
	return ((bits & ~(1u << bit)) | (uint32_t)is_set << bit);
}

/* Whether no LED shows any light, and none was lit in the round so far. */
static bool
is_dark(const smlm_page_matrix_t *matrix)
{
	uint32_t light = 0;

	for (uint32_t led = 0; led < SMLM_PAGE_MATRIX_LEDS; led++)
		light |= matrix->lit[led] | matrix->colors[3 * led + RED];
	return (light == 0);
}

/* Behind a dark time the first round begins with its first row. */
static void
drive_row(smlm_page_matrix_t *matrix, uint32_t row, bool high, uint64_t now)
{
	if (high && (matrix->high >> row & 1) == 0) {
		if ((matrix->risen >> row & 1) != 0 && row != matrix->last)
			end_round(matrix, now);
		else if (is_dark(matrix))
			matrix->began = now;
		matrix->risen |= 1u << row;
		matrix->last = row;
	}
	matrix->high = with_bit(matrix->high, row, high);
}

void
smlm_page_matrix_drive(smlm_page_matrix_t *matrix,
    const smlm_page_matrix_wires_t *wires, uint32_t pin, smlm_page_level_t level,
    uint64_t now)
{
	pass_to(matrix, now);
	for (uint32_t y = 0; y < ROWS; y++)
		if (wires->rows[y] == pin)
			drive_row(matrix, y, level == SMLM_PAGE_LEVEL_HIGH, now);
	for (uint32_t x = 0; x < COLUMNS; x++)
		if (wires->columns[x] == pin)
			matrix->low = with_bit(matrix->low, x,
			    level == SMLM_PAGE_LEVEL_LOW);
}

const uint8_t *
smlm_page_matrix_colors(smlm_page_matrix_t *matrix, uint64_t now)
{
	pass_to(matrix, now);
	return (matrix->colors);
}
