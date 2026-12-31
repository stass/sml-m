/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The contacts that a hand changes: hand.h.
 *
 * Seeded faults: SMLM_PAGE_SEED_PULLED gives a button that is down the level of the
 * pull, and SMLM_PAGE_SEED_HALF_TURN a potentiometer that reaches half the supply.
 */

#include "analog.h"
#include "chip.h"
#include "hand.h"
#include "input.h"
#include "smlm_page.h"

enum { GREATEST = 4095 };	/* of the converter of the board's chip */

const uint32_t smlm_analog_greatest = GREATEST;

/* A contact begins anew when a program has it, so nothing is left of one before. */
static struct {
	uint32_t		value;		/* what the hand set last */
	bool			rests_high;
	smlm_page_level_t	asked;		/* to be told of, or released */
} contacts[SMLM_PINS];

bool
smlm_page_button_level(bool rests_high, bool pressed)
{
#ifdef SMLM_PAGE_SEED_PULLED
	(void)pressed;
	return (rests_high);
#else
	return (rests_high != pressed);
#endif
}

uint32_t
smlm_page_turned_count(uint32_t turn)
{
#ifdef SMLM_PAGE_SEED_HALF_TURN
	turn /= 2;
#endif
	return (turn / ((UINT16_MAX + 1) / (GREATEST + 1)));
}

/* What a part has before a hand moves it. */
static uint32_t
value_at_first(smlm_page_takes_t what)
{
	smlm_page_takes_info_t row = { .start = 0 };

	(void)smlm_page_takes_lookup((uint8_t)what, &row);
	return ((uint32_t)row.start);
}

static bool
rests_high(uint32_t pull)
{
	smlm_page_rest_info_t row = { .high = false };
	smlm_page_rest_t rest;

	switch (pull) {
	case SMLM_KINDS_WORD_Pin_input_pull_up:
		rest = SMLM_PAGE_REST_UP;
		break;
	case SMLM_KINDS_WORD_Pin_input_pull_down:
		rest = SMLM_PAGE_REST_DOWN;
		break;
	default:
		rest = SMLM_PAGE_REST_NONE;
		break;
	}
	(void)smlm_page_rest_lookup(rest, &row);
	return (row.high);
}

/* Tells the driver of the level that it asked for, once and if it is there. */
static bool
tell(uint32_t pin)
{
	const smlm_page_level_t level = smlm_input_level(pin) ?
	    SMLM_PAGE_LEVEL_HIGH : SMLM_PAGE_LEVEL_LOW;

	if (contacts[pin].asked != level)
		return (false);
	contacts[pin].asked = SMLM_PAGE_LEVEL_RELEASED;
	smlm_input_changed(pin);
	return (true);
}

bool
smlm_page_hand_sets(uint32_t pin, uint32_t value)
{
	contacts[pin].value = value;
	return (tell(pin));
}

void
smlm_input_claim(uint32_t pin, uint32_t pull)
{
	contacts[pin].value = value_at_first(SMLM_PAGE_TAKES_PRESSED);
	contacts[pin].rests_high = rests_high(pull);
	contacts[pin].asked = SMLM_PAGE_LEVEL_RELEASED;
}

bool
smlm_input_level(uint32_t pin)
{
	return (smlm_page_button_level(contacts[pin].rests_high,
	    contacts[pin].value != 0));
}

void
smlm_input_ask(uint32_t pin, bool high)
{
	contacts[pin].asked = high ? SMLM_PAGE_LEVEL_HIGH : SMLM_PAGE_LEVEL_LOW;
	(void)tell(pin);
}

void
smlm_input_forget(uint32_t pin)
{
	contacts[pin].asked = SMLM_PAGE_LEVEL_RELEASED;
}

/* An input's pad is where the chip has it, and nothing on it is asked for. */
void
smlm_analog_claim(uint32_t input)
{
	contacts[SMLM_CHIP_FIRST_ANALOG + input].value =
	    value_at_first(SMLM_PAGE_TAKES_TURN);
	contacts[SMLM_CHIP_FIRST_ANALOG + input].asked = SMLM_PAGE_LEVEL_RELEASED;
}

uint32_t
smlm_analog_count(uint32_t input)
{
	return (smlm_page_turned_count(
	    contacts[SMLM_CHIP_FIRST_ANALOG + input].value));
}
