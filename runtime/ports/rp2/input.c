/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The input pins of the port's chips (input.h): a pin is its GPIO.
 *
 * A pin is asked for the edge that leads to the level, and never for the level
 * itself: a level that is over before the handler looks leaves no trace of whose it
 * was, so its asking would stay and the next pulse interrupt again.  An edge is
 * latched, so the handler finds the pin of every interrupt and ends its asking.
 */

#include "input.h"
#include "input_block.h"
#include "rp2.h"
#ifdef SMLM_RP2_SEED_KINDS_IN_HANDLER
#include "smlm_kinds.h"
#endif

void
smlm_input_forget(uint32_t pin)
{
	input_block_withdraw(pin / INPUT_BLOCK_PINS, (uint32_t)INPUT_BLOCK_EVERY <<
	    pin % INPUT_BLOCK_PINS * INPUT_BLOCK_BITS);
}

void
smlm_input_claim(uint32_t pin, uint32_t pull)
{
	smlm_input_forget(pin);
	input_block_give_pad(pin, pull == SMLM_KINDS_WORD_Pin_input_pull_up,
	    pull == SMLM_KINDS_WORD_Pin_input_pull_down);
	input_block_listen();
}

bool
smlm_input_level(uint32_t pin)
{
	return (input_block_level(pin));
}

/*
 * What came before is forgotten first and then the pin is looked at, so a change is
 * seen by the look or latched behind it.  A level that is there needs no interrupt.
 */
void
smlm_input_ask(uint32_t pin, bool high)
{
	smlm_input_forget(pin);
#ifdef SMLM_RP2_SEED_INPUT_LEVEL
	/* Seeded fault: the level is asked for, which no latch keeps. */
	input_block_ask(pin, high ? INPUT_BLOCK_HIGH : INPUT_BLOCK_LOW);
	return;
#endif
#ifndef SMLM_RP2_SEED_INPUT_STALE
	input_block_clear_edges(pin);
#endif
#ifndef SMLM_RP2_SEED_INPUT_UNSEEN
	if (input_block_level(pin) == high) {
		smlm_input_changed(pin);
		smlm_rp2_doorbell_ring();
		return;
	}
#endif
	input_block_ask(pin, high ? INPUT_BLOCK_RISE : INPUT_BLOCK_FALL);
}

/* The bank's interrupt, which stays until no latched edge is asked for. */
void
smlm_rp2_input_irq(void)
{
#ifdef SMLM_RP2_SEED_KINDS_IN_HANDLER
	/* Seeded fault: a handler that reads what lies in flash. */
	if (smlm_kinds_table[SMLM_KINDS_KIND_Pin_input].end_count == UINT8_MAX)
		return;
#endif
	for (uint32_t i = 0; i < SMLM_RP2_INPUT_REGISTERS; i++) {
		uint32_t found = input_block_found(i);

#ifdef SMLM_RP2_SEED_INPUT_LOOKED_TWICE
		/* Seeded fault: what came since the look is taken back untold. */
		input_block_withdraw(i, input_block_found(i));
#else
		input_block_withdraw(i, found);
#endif
		for (uint32_t pin = i * INPUT_BLOCK_PINS; found != 0;
		    pin++, found >>= INPUT_BLOCK_BITS)
			if ((found & INPUT_BLOCK_EVERY) != 0)
				smlm_input_changed(pin);
	}
#ifndef SMLM_RP2_SEED_INPUT_UNRUNG
	smlm_rp2_doorbell_ring();
#endif
}
