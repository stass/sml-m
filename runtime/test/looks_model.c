/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A port of the looks for tests: looks_model.h. */

#include <string.h>

#include "looks_model.h"
#include "smlmicro.h"

static looks_model_t *
model_of(smlm_looks_t *looks)
{
	return ((looks_model_t *)looks);
}

/* How late the next handler runs. */
static uint32_t
lateness(looks_model_t *m)
{
	if (!m->late_varies)
		return (m->late);
	m->series = m->series * 1103515245 + 12345;
	return ((m->series >> 16) % (m->late + 1));
}

/* A handler is to run for the pad, if none is yet. */
static void
raise(looks_model_t *m, looks_pad_t *pad)
{
	if (pad->pending)
		return;
	pad->pending = true;
	pad->entered_at = m->now + lateness(m);
}

static void
notice_level(looks_model_t *m, looks_pad_t *pad)
{
	if (pad->asked && pad->high == pad->wanted)
		raise(m, pad);
}

static void
change(looks_model_t *m, looks_pad_t *pad)
{
	pad->high = !pad->high;
	notice_level(m, pad);
}

/* Each call that is about a pad, before which a case may have pad 0 change. */
static looks_pad_t *
called(looks_model_t *m, uint32_t pad)
{
	if (m->depth == 0)
		m->unlocked++;
	if (++m->calls == m->change_at)
		change(m, &m->pads[0]);
	return (&m->pads[pad]);
}

/* ------------------------------------------------------------- the port */

static uint64_t
port_clock(smlm_looks_t *looks)
{
	looks_model_t *m = model_of(looks);

	if (m->depth == 0)
		m->unlocked++;
	return (m->now);
}

static bool
port_level(smlm_looks_t *looks, uint32_t number)
{
	looks_model_t *m = model_of(looks);
	looks_pad_t *pad = called(m, number);

	if (m->restless)
		change(m, pad);
	return (pad->high);
}

static void
port_ask(smlm_looks_t *looks, uint32_t number, bool high)
{
	looks_model_t *m = model_of(looks);
	looks_pad_t *pad = called(m, number);

	m->asked++;
	pad->asked = true;
	pad->wanted = high;
	if (pad->high != high)
		return;
#ifndef SMLM_LOOKS_SEED_EDGE
	if (m->chip == LOOKS_CHIP_LEVEL) {
		raise(m, pad);
	} else {
		pad->asked = false;
		smlm_looks_reported(looks);
	}
#else
	/* Seeded fault: an edge alone is asked for, and it has passed. */
#endif
}

static void
port_forget(smlm_looks_t *looks, uint32_t number)
{
	called(model_of(looks), number)->asked = false;
}

static void
port_alarm(smlm_looks_t *looks, uint64_t at)
{
	looks_model_t *m = model_of(looks);

	if (m->depth == 0)
		m->unlocked++;
	m->alarm = at;
	if (at == SMLM_NEVER)
		return;
	m->alarms++;
	m->alarm_at = (at > m->now ? at : m->now) + lateness(m);
}

static uint32_t
port_lock(smlm_looks_t *looks)
{
	return (model_of(looks)->depth++);
}

static void
port_unlock(smlm_looks_t *looks, uint32_t before)
{
	model_of(looks)->depth = before;
}

static const smlm_looks_port_t port = { .clock = port_clock,
	.level = port_level, .ask = port_ask, .forget = port_forget,
	.alarm = port_alarm, .lock = port_lock, .unlock = port_unlock };

/* ------------------------------------------------------------- the test's */

void
looks_model_open(looks_model_t *model, looks_chip_t chip)
{
	memset(model, 0, sizeof(*model));
	model->looks = (smlm_looks_t){ .port = &port,
	    .apart = SMLM_LOOKS_APART_US, .rest = SMLM_LOOKS_REST_US };
	model->chip = chip;
	model->alarm = SMLM_NEVER;
	model->nearest = UINT32_MAX;
	for (uint32_t i = 0; i < SMLM_LOOKS_PADS; i++) {
		model->pads[i].high = true;
		model->pads[i].next = SMLM_NEVER;
	}
}

void
looks_model_wire(looks_model_t *model, uint32_t pad, const uint32_t gaps[],
    uint32_t gap_count, bool again)
{
	looks_pad_t *p = &model->pads[pad];

	p->gaps = gaps;
	p->gap_count = gap_count;
	p->gap = 0;
	p->again = again;
	p->next = model->now + gaps[0];
}

void
looks_model_change(looks_model_t *model, uint32_t pad)
{
	change(model, &model->pads[pad]);
}

/* The wire's change that is due, and when the one behind it is. */
static void
move_wire(looks_model_t *m, looks_pad_t *pad)
{
	change(m, pad);
	if (++pad->gap == pad->gap_count && pad->again)
		pad->gap = 0;
	pad->next = pad->gap < pad->gap_count ?
	    m->now + pad->gaps[pad->gap] : SMLM_NEVER;
}

/* The handler of the pads.  A level that is asked for still brings it again. */
static void
enter(looks_model_t *m, looks_pad_t *pad)
{
	pad->pending = false;
	if (m->chip == LOOKS_CHIP_LATCH)
		pad->asked = false;
	m->entries++;
	smlm_looks_reported(&m->looks);
	notice_level(m, pad);
}

static void
expire(looks_model_t *m)
{
	const uint64_t since = m->now - m->looked_at;

	if (m->looks_made != 0 && since < m->nearest)
		m->nearest = (uint32_t)since;
	m->looks_made++;
	m->looked_at = m->now;
	m->alarm = SMLM_NEVER;
	smlm_looks_due(&m->looks);
}

void
looks_model_run(looks_model_t *model, uint64_t us)
{
	const uint64_t end = model->now + us;

	for (; model->now < end; model->now++) {
		for (uint32_t i = 0; i < SMLM_LOOKS_PADS; i++)
			if (model->pads[i].next <= model->now)
				move_wire(model, &model->pads[i]);
		for (uint32_t i = 0; i < SMLM_LOOKS_PADS; i++)
			if (model->pads[i].pending &&
			    model->pads[i].entered_at <= model->now)
				enter(model, &model->pads[i]);
		if (model->alarm != SMLM_NEVER && model->alarm_at <= model->now)
			expire(model);
	}
}

void
looks_model_stale_alarm(looks_model_t *model)
{
	smlm_looks_due(&model->looks);
}

bool
looks_model_quiet(const looks_model_t *model)
{
	for (uint32_t i = 0; i < SMLM_LOOKS_PADS; i++)
		if (model->pads[i].asked)
			return (false);
	return (model->alarm == SMLM_NEVER);
}
