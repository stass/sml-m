/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The stand-in of a HUB75 panel and what sends to it: hub75_stand_in.h. */

#include <string.h>

#include "hub75_stand_in.h"
#include "pins.h"

smlm_hub75_stand_in_t smlm_hub75_stand_in;
static smlm_hub75_stand_in_t *const s = &smlm_hub75_stand_in;

/* The report of an end, which takes a while, and the DMA's error. */
static struct {
	bool		owed;		/* an end to report */
	uint32_t	owed_in;	/* transfers */
	bool		reported;	/* and not taken */
	bool		reports;
	bool		failed;
	bool		halted;
} dma;

/*
 * The panel: what is shifted in and what is latched, a word's color lines for each
 * column, and the refresh that a latched pair of rows is of, 0 for one of before
 * the start.
 */
static struct {
	uint8_t			shifted[SMLM_HUB75_COLUMNS];
	uint32_t		next;		/* the oldest one shifted in */
	uint8_t			latched[SMLM_HUB75_COLUMNS];
	uint32_t		latched_of;
	uint32_t		word;		/* the last one */
	uint32_t		address;
	uint32_t		clocks;		/* lit since the latch */
	uint32_t		refresh;	/* that is being sent */
	bool			whole;
	smlm_hub75_light_t	light;
} panel;

/* Adds the light that the latched pair of rows has had. */
static void
add_light(void)
{
	for (uint32_t i = 0; panel.clocks != 0 && i < SMLM_HUB75_PIXELS; i++) {
		const uint32_t row = i / SMLM_HUB75_COLUMNS;
		const uint32_t lines = panel.latched[i % SMLM_HUB75_COLUMNS] >>
		    (row < SMLM_HUB75_PAIRS ? 0 : SMLM_HUB75_LOWER_SHIFT);

		if (row % SMLM_HUB75_PAIRS != panel.address)
			continue;
		for (uint32_t line = 0; line < 3; line++)
			panel.light.clocks[i][s->wires[line]] +=
			    panel.clocks * (lines >> line & 1);
	}
	panel.clocks = 0;
}

/* The rows of the refresh before are gone from the panel: its light is complete. */
static void
end_refresh(void)
{
	if (panel.latched_of != 0)
		s->refreshed(&panel.light, panel.whole);
	memset(&panel.light, 0, sizeof(panel.light));
	panel.whole = s->lit;
}

static void
latch(void)
{
	add_light();
	if (panel.latched_of != panel.refresh)
		end_refresh();
	panel.latched_of = panel.refresh;
	for (uint32_t i = 0; i < SMLM_HUB75_COLUMNS; i++)
		panel.latched[i] =
		    panel.shifted[(panel.next + i) % SMLM_HUB75_COLUMNS];
}

static void
clock_word(uint32_t word)
{
	const uint32_t before = panel.word;
	const uint32_t address = word >> SMLM_HUB75_ADDRESS_SHIFT & 0xf;
	const bool lit = s->lit && (word & SMLM_HUB75_DARK) == 0;

	panel.word = word;
	panel.shifted[panel.next] = word & 077;
	panel.next = (panel.next + 1) % SMLM_HUB75_COLUMNS;
	if (address != panel.address) {
		add_light();
		panel.address = address;
	}
	if ((word & SMLM_HUB75_LATCH) != 0)
		latch();
	if (!lit)
		return;
	panel.clocks++;
	/* An earlier holder's rows, or a change of rows, in the light. */
	if (panel.latched_of == 0 ||
	    ((word | before) & SMLM_HUB75_LATCH) != 0 ||
	    address != (before >> SMLM_HUB75_ADDRESS_SHIFT & 0xf))
		s->refused++;
}

static void
send(const uint16_t *words)
{
	for (uint32_t i = 0; i < SMLM_HUB75_PLANE_WORDS; i++)
		clock_word(words[i]);
	if (!s->lit)
		panel.whole = false;
}

static void
interrupt(void)
{
	if (s->handling || !(dma.failed || dma.reported) ||
	    !(dma.reports || (dma.failed && smlm_hub75_dma_errors_interrupt)))
		return;
	s->interrupts++;
	s->handling = true;
	smlm_hub75_interrupted(s->panel);
	s->handling = false;
}

void
smlm_hub75_stand_in_run(uint32_t count)
{
	for (; count != 0 && s->running && !dma.halted; count--) {
		send(smlm_hub75_dma_words());
		if (dma.owed && dma.owed_in != 0)
			dma.owed_in--;
		if (smlm_hub75_dma_advance()) {
			s->ends++;
			panel.refresh++;
			if (!dma.owed)
				dma.owed_in = s->late;
			dma.owed = true;
		}
		if (dma.owed && dma.owed_in == 0) {
			dma.reported = true;
			dma.owed = false;
		}
		interrupt();
	}
}

void
smlm_hub75_stand_in_halt(bool error)
{
	dma.halted = true;
	dma.failed = error;
	interrupt();
}

static bool
is_plane_of(const uint16_t *words, const void *frame)
{
	const uint16_t *const first = ((const smlm_hub75_frame_t *)frame)->words[0][0];

	return (words >= first &&
	    words < first + SMLM_HUB75_PLANES * SMLM_HUB75_PLANE_WORDS);
}

bool
smlm_hub75_stand_in_reaches(const smlm_hub75_frame_t *frame)
{
	return (s->running && smlm_hub75_dma_visit(is_plane_of, frame));
}

bool
smlm_hub75_stand_in_is_dark(void)
{
	return (!s->running && !s->lit && smlm_hub75_dma_line_is_high());
}

void
smlm_hub75_stand_in_reset(smlm_hub75_t *of)
{
	memset(s, 0, sizeof(*s));
	memset(&dma, 0, sizeof(dma));
	memset(&panel, 0, sizeof(panel));
	memset(panel.latched, 077, sizeof(panel.latched));
	for (uint32_t line = 0; line < 3; line++)
		s->wires[line] = line;
	s->panel = of;
	smlm_hub75_dma_rest_line();
}

void
smlm_hub75_block_start(const smlm_hub75_list_t *list)
{
	if (s->running || dma.reports)
		s->refused++;
	memset(&dma, 0, sizeof(dma));
	smlm_hub75_dma_start(list);
	panel.latched_of = 0;
	panel.refresh = 1;
	panel.clocks = 0;
	memset(&panel.light, 0, sizeof(panel.light));
	smlm_pin_drive(SMLM_HUB75_STAND_IN_PAD, true);
	s->running = true;
	s->lit = false;
}

void
smlm_hub75_block_light(void)
{
	if (!s->running)
		s->refused++;
	s->lights++;
	s->lit = true;
}

void
smlm_hub75_block_dark(void)
{
	s->lit = false;
}

uint32_t
smlm_hub75_block_stop(void)
{
	if ((s->running && s->lit) || dma.reports)
		s->refused++;
	s->running = false;
	smlm_hub75_dma_rest_line();
	memset(&dma, 0, sizeof(dma));
	return (0);
}

void
smlm_hub75_block_report(bool interrupts)
{
	dma.reports = interrupts;
	interrupt();
}

smlm_hub75_end_t
smlm_hub75_block_ended(const smlm_hub75_list_t *list)
{
	if (dma.failed || !dma.reported)
		return (SMLM_HUB75_NO_END);
	dma.reported = false;
	return (smlm_hub75_dma_is_in(list) ? SMLM_HUB75_END_IN : SMLM_HUB75_END);
}

bool
smlm_hub75_block_failed(void)
{
	return (dma.failed);
}

void
smlm_color_led_ring(void)
{
	s->rings++;
}
