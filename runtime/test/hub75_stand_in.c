/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The stand-in of a HUB75 panel and what sends to it: hub75_stand_in.h. */

#include <string.h>

#include "hub75_stand_in.h"

enum {
	WORDS = SMLM_HUB75_PAIRS * SMLM_HUB75_CLOCKS,
	ENDS_LIST = 1 << 16,		/* in a transfer's control, over its bytes */
};

smlm_hub75_stand_in_t smlm_hub75_stand_in;
static smlm_hub75_stand_in_t *const s = &smlm_hub75_stand_in;

/* The DMA: the transfer that it sends, and those whose links it has read. */
static struct {
	const smlm_hub75_transfer_t	*fetched[1 + SMLM_HUB75_STAND_IN_AHEAD];
	const smlm_hub75_transfer_t	*owed;		/* an end to report */
	uint32_t			 owed_in;
	const smlm_hub75_transfer_t	*reported;	/* and not taken */
	bool				 reports;
	bool				 failed;
	bool				 halted;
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
send(const smlm_hub75_transfer_t *transfer)
{
	if ((transfer->control & (ENDS_LIST - 1)) != WORDS * sizeof(uint16_t))
		s->refused++;
	for (uint32_t i = 0; i < WORDS; i++)
		clock_word(transfer->words[i]);
	if (!s->lit)
		panel.whole = false;
}

/* The DMA reads the link of the transfer at place, for the next one. */
static void
fetch_after(uint32_t place)
{
	dma.fetched[place + 1] = atomic_load(&dma.fetched[place]->next);
}

/* Goes on to the next transfer, whose link was read before or is read now. */
static void
advance(void)
{
	if (s->ahead == 0)
		fetch_after(0);
	memmove(&dma.fetched[0], &dma.fetched[1],
	    sizeof(dma.fetched) - sizeof(dma.fetched[0]));
	if (s->ahead != 0)
		fetch_after(s->ahead - 1);
}

static void
interrupt(void)
{
	if (s->handling || (!dma.failed && !(dma.reports && dma.reported != NULL)))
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
		const smlm_hub75_transfer_t *const sent = dma.fetched[0];

		send(sent);
		advance();
		if ((sent->control & ENDS_LIST) != 0) {
			s->ends++;
			panel.refresh++;
			dma.owed = sent;
			dma.owed_in = s->late;
		} else if (dma.owed_in != 0) {
			dma.owed_in--;
		}
		if (dma.owed != NULL && dma.owed_in == 0) {
			dma.reported = dma.owed;
			dma.owed = NULL;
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

/* Whether a transfer sends one of the planes of frame. */
static bool
sends(const smlm_hub75_transfer_t *transfer, const smlm_hub75_frame_t *frame)
{
	for (uint32_t plane = 0; plane < SMLM_HUB75_PLANES; plane++)
		if (transfer->words == frame->words[plane][0])
			return (true);
	return (false);
}

bool
smlm_hub75_stand_in_reaches(const smlm_hub75_frame_t *frame)
{
	const smlm_hub75_transfer_t *at;

	if (!s->running)
		return (false);
	for (uint32_t i = 0; i <= s->ahead; i++) {
		at = dma.fetched[i];
		/* Two lists, so no way is longer than both. */
		for (uint32_t n = 0; n <= 2 * SMLM_HUB75_TRANSFERS; n++) {
			if (sends(at, frame))
				return (true);
			at = atomic_load(&at->next);
		}
	}
	return (false);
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
	s->released = true;
}

uint32_t
smlm_hub75_block_control(uint32_t bytes, bool last)
{
	return (bytes | (last ? ENDS_LIST : 0));
}

void
smlm_hub75_block_start(const smlm_hub75_transfer_t *first)
{
	if (s->running)
		s->refused++;
	memset(&dma, 0, sizeof(dma));
	dma.fetched[0] = first;
	for (uint32_t i = 0; i < s->ahead; i++)
		fetch_after(i);
	panel.latched_of = 0;
	panel.refresh = 1;
	panel.clocks = 0;
	memset(&panel.light, 0, sizeof(panel.light));
	/* For the library to release. */
	smlm_pin_drive(s->panel->generator->pin, true);
	s->running = true;
	s->released = false;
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

void
smlm_hub75_block_stop(void)
{
	if (s->running && s->lit)
		s->refused++;
	s->running = false;
	s->released = true;
	memset(&dma, 0, sizeof(dma));
}

void
smlm_hub75_block_report(bool interrupts)
{
	dma.reports = interrupts;
	interrupt();
}

const smlm_hub75_transfer_t *
smlm_hub75_block_ended(void)
{
	const smlm_hub75_transfer_t *const last = dma.reported;

	dma.reported = NULL;
	return (last);
}

bool
smlm_hub75_block_failed(void)
{
	const bool failed = dma.failed;

	dma.failed = false;
	return (failed);
}

void
smlm_color_led_ring(void)
{
	s->rings++;
}
