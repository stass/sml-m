/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The test firmware of an engine that is given up on the Interstate 75 W while a show of
 * its panel awaits the proof that the list goes round: a hundred engines in their first show,
 * each some time later into the first refresh than the one before, and a hundred in their
 * second, whose panel is lit.  Behind the port's quiesce both DMA channels stand still,
 * and still do with other words where their lists were, the line that turns the LEDs off is
 * high, the frame is the program's again, and the port takes the next engine.
 *
 * The panel is dark for two or three seconds and then flickers for some eight, with one
 * dim red LED in the top left corner.  The last engine shows that LED for two seconds
 * more, by which a reader sees that a panel that was given up serves the next engine, and
 * the panel is dark again.
 */

#include <string.h>

#include "hardware/structs/dma.h"
#include "hardware/structs/io_bank0.h"

#include "color_led.h"
#include "facts.h"
#include "panel.h"

const uint64_t smlm_rp2_run_deadline_us = SMLM_RP2_RUN_DEADLINE_US;

enum {
	ENGINES = 100,
	/* A refresh takes 6.9 ms, and the proof is no sooner than its end. */
	LATER_US = 60,
	/* Longer than a refresh, and than any change of frames. */
	STILL_US = 10000,
	SETTLED_US = 50000,
	DIM = 0x100000,
	CHANNELS = 2,		/* of the block */
};
static_assert(ENGINES * LATER_US * (SMLM_HUB75_CLOCK_HZ / 1000000u) <
    SMLM_HUB75_TRANSFERS * SMLM_HUB75_PLANE_WORDS, "each before the first proof");

SMLM_RP2350_OWN_PANEL(panel);
static const smlm_device_t table[] = {
	SMLM_HUB75_ENTRY(0, "HUB75", SMLM_PANEL_DARK, panel)
};

/* The place that an engine would reserve, which each one here has after the last. */
static smlm_hub75_place_t place;

static void
wait_us(uint32_t time)
{
	const uint64_t from = smlm_rp2_now_us();

	while (smlm_rp2_now_us() - from < time)
		smlm_rp2_feed();
}

/* An operation of the panel.  The stack bound knows what this one function calls. */
[[gnu::noinline]] static bool
call_strip(uint32_t operation, uint32_t first, uint32_t second)
{
	return (smlm_color_led_calls[operation](&place, first, second, 0) == 0);
}

/* Whether the frame was the program's. */
static bool
set_corner(void)
{
	return (call_strip(SMLM_KINDS_OPERATION_ColorLed_strip_set, 0, DIM));
}

static bool
show_corner(void)
{
	return (set_corner() &&
	    call_strip(SMLM_KINDS_OPERATION_ColorLed_strip_show, 0, 0));
}

/* An engine whose program has just shown the corner; false if there is none. */
static bool
begin_engine(void)
{
	static const int64_t parameters[] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] =
		    SMLM_KINDS_WORD_ColorLed_strip_order_rbg,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = SMLM_HUB75_PIXELS,
	};
	const smlm_config_t config = { .apps = 1 };
	smlm_engine_t *engine;

	if (smlm_rp2_init(&engine, &config) != SMLM_OK)
		return (false);
	memset(&place, 0, sizeof(place));
	smlm_color_led_configure(table[0].state, NULL, &place, parameters, NULL,
	    SMLM_KINDS_END_ColorLed_strip_off);
	return (show_corner());
}

/* The end of an engine, in a host's order. */
static void
give_up(void)
{
	smlm_color_led_reset(&place, SMLM_KINDS_END_ColorLed_strip_off);
	smlm_rp2_quiesce();
}

/* Whether the words have the line that turns the LEDs off, and not the processor. */
static bool
is_lit(void)
{
	return ((io_bank0_hw->io[SMLM_PANEL_DARK].ctrl &
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_BITS) ==
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PIO1_0);
}

/* Whether the line's pad is driven high, by its status: the pad's own input is off. */
static bool
is_held_high(void)
{
	const uint32_t both = IO_BANK0_GPIO0_STATUS_OUTTOPAD_BITS |
	    IO_BANK0_GPIO0_STATUS_OETOPAD_BITS;

	return ((io_bank0_hw->io[SMLM_PANEL_DARK].status & both) == both);
}

/* Whether neither channel moves for longer than a refresh. */
static bool
stands_still(void)
{
	const dma_channel_hw_t *const channels = &dma_hw->ch[SMLM_HUB75_CHANNEL];
	uint32_t places[CHANNELS];
	bool still = true;

	for (uint32_t i = 0; i < CHANNELS; i++)
		places[i] = channels[i].read_addr;
	for (uint32_t waited = 0; waited < STILL_US; waited += 100) {
		wait_us(100);
		for (uint32_t i = 0; i < CHANNELS; i++)
			still = still && places[i] == channels[i].read_addr;
	}
	return (still);
}

/*
 * Writes another's words over the place, unless the port is not quiet, since a channel
 * at work would take from them where to write.  Returns whether neither channel has
 * moved or failed behind it.
 */
static bool
hand_on(void)
{
	if (!smlm_rp2_quiet())
		return (false);
	memset(&place, 0xa5, sizeof(place));
	return (stands_still() && smlm_rp2_quiet() && !smlm_hub75_block_failed());
}

/*
 * Engines given up in their first show, or in the second, with the panel lit by the
 * first.  The proof of a second show may come at once, where it meets the end of a
 * refresh, so not all of those wait.
 */
static void
run_engines(bool second)
{
	const uint32_t least = second ? ENGINES / 2 : ENGINES;
	uint32_t begun = 0, lit = 0, waited = 0;
	uint32_t quiet = 0, still = 0, dark = 0, given = 0, handed_on = 0;

	for (uint32_t i = 0; i < ENGINES; i++) {
		/* Behind an engine that did not begin, the frames may be overwritten. */
		if (!begin_engine())
			break;
		begun++;
		wait_us(i * LATER_US);
		if (second) {
			wait_us(SETTLED_US);
			begun -= !show_corner();
		}
		lit += is_lit();
		waited += !set_corner();
		give_up();
		quiet += smlm_rp2_quiet();
		still += stands_still();
		dark += !is_lit() && is_held_high();
		given += set_corner();
		handed_on += hand_on();
	}
	smlm_rp2_run_out(second ? "in the second show" : "in the first show");
	hold("engines", begun, begun == ENGINES);
	hold("lit", lit, lit == (second ? ENGINES : 0));
	hold("given up before the proof", waited, waited >= least);
	hold("quiet at once", quiet, quiet == ENGINES);
	hold("DMA at rest", still, still == ENGINES);
	hold("dark", dark, dark == ENGINES);
	hold("frame given back", given, given == ENGINES);
	hold("memory handed on", handed_on, handed_on == ENGINES);
}

void
smlm_rp2_main(void)
{
	bool begun, lit;

	smlm_rp2_console_init();
	smlm_rp2_run_begin(SMLM_RP2_BUILD);
	run_engines(false);
	run_engines(true);
	begun = begin_engine();
	wait_us(SETTLED_US);
	lit = is_lit();
	hold("the next engine's panel is lit", lit, begun && lit);
	smlm_rp2_run_out("one dim red LED in the top left corner");
	wait_us(2000000);
	give_up();
	lit = is_lit();
	hold("lit after its end", lit, !lit);
	smlm_rp2_run_end(every_fact_holds ? SMLM_RUN_RESULT_PASSED :
	    SMLM_RUN_RESULT_FAILED, 0);
}
