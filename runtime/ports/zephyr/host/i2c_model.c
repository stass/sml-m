/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The wires and the kernel of i2c_model.h. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "i2c_model.h"
#include "smlm_zephyr.h"

wires_t wires[FAKE_BUSES];
fake_line_t fake_lines[FAKE_LINES];

static uint32_t masked;
static bool handling;
static struct k_timer *timers[FAKE_BUSES];

/*
 * The time, and the last of which the kernel has told its timers.  A passed time is
 * the tick behind the latter, and the next interrupt is no nearer than this.
 */
enum { LEAST_TO_AN_INTERRUPT = I2C_MODEL_TICKS(90) };
static uint64_t now, announced, interrupt_from;
static uint64_t leapt;		/* the end of the last leap */
static bool announcing;

const uint32_t smlm_zephyr_tick_hz = I2C_MODEL_TICK_HZ;

void
i2c_model_expect(bool condition, const char *what)
{
	if (condition)
		return;
	fprintf(stderr, "the controller: %s\n", what);
	exit(EXIT_FAILURE);
}

/* The handlers whose time it is, one after the other. */
void
i2c_model_serve(void)
{
	bool found = true;

	if (masked > 0 || handling)
		return;
	handling = true;
	while (found) {
		found = false;
		for (uint32_t i = 0; i < FAKE_LINES; i++) {
			if (!fake_lines[i].on ||
			    (!fake_lines[i].pending && !i2c_controllers_ask(i)))
				continue;
			fake_lines[i].pending = false;
			fake_lines[i].serve(i);
			found = true;
		}
	}
	handling = false;
}

static struct k_timer *
first_due(void)
{
	struct k_timer *first = NULL;

	for (uint32_t i = 0; i < FAKE_BUSES; i++)
		if (timers[i] != NULL && timers[i]->running && timers[i]->at <= (int64_t)now &&
		    (first == NULL || timers[i]->at < first->at))
			first = timers[i];
	return (first);
}

/* The clock's interrupt: each alarm at its own time, those too that one sets. */
static void
announce(void)
{
	struct k_timer *timer = first_due();

	if (timer == NULL)
		return;
	announcing = true;
	handling = true;
	for (; timer != NULL; timer = first_due()) {
		announced = (uint64_t)timer->at;
		timer->running = false;
		timer->expired(timer);
	}
	announced = now;
	announcing = false;
	handling = false;
	interrupt_from = now + LEAST_TO_AN_INTERRUPT;
	i2c_model_serve();
}

void
i2c_model_reset(void)
{
	memset(wires, 0, sizeof(wires));
	for (uint32_t i = 0; i < FAKE_LINES; i++)
		fake_lines[i].pending = false;
	for (uint32_t i = 0; i < FAKE_BUSES; i++)
		if (timers[i] != NULL)
			timers[i]->running = false;
	now = announced = interrupt_from = leapt = 0;
	i2c_controllers_reset();
}

uint64_t
i2c_model_now(void)
{
	return (now);
}

bool
i2c_model_is_due_in(uint32_t bus, uint64_t ticks)
{
	return (timers[bus]->running && timers[bus]->at <= (int64_t)(now + ticks));
}

void
i2c_model_clock_moved(uint32_t bus, bool rises)
{
	i2c_model_expect(wires[bus].moved_at <= leapt ||
	    now - wires[bus].moved_at >= I2C_MODEL_TICKS(5),
	    "half a clock that frees the data line is shorter than a part follows");
	wires[bus].moved_at = now;
	if (!rises)
		return;
	wires[bus].clocks++;
	if (wires[bus].data_held > 0)
		wires[bus].data_held--;
}

void
i2c_model_pass(uint64_t until)
{
	while (now < until) {
		now++;
		if (now >= interrupt_from)
			announce();
	}
}

void
i2c_model_leap(uint64_t until)
{
	now = leapt = until;
	announce();
}

/* ---- the kernel ---- */

void (*i2c_model_plays)(void);

uint64_t
smlm_zephyr_now(void)
{
	if (i2c_model_plays != NULL && masked == 0 && !handling) {
		i2c_model_pass(now + 1);
		i2c_model_plays();
	}
	return (announcing ? announced : now);
}

void (*i2c_model_rung)(void);

void
smlm_zephyr_doorbell_ring(void)
{
	if (i2c_model_rung != NULL)
		i2c_model_rung();
}

uint32_t
irq_lock(void)
{
	return (masked++);
}

void
irq_unlock(uint32_t before)
{
	masked = before;
	i2c_model_serve();
}

void
k_timer_init(struct k_timer *timer, void (*expired)(struct k_timer *),
    void (*stopped)(struct k_timer *))
{
	static uint32_t count;

	(void)stopped;
	*timer = (struct k_timer){ .expired = expired };
	timers[count++] = timer;
}

void
k_timer_start(struct k_timer *timer, k_timeout_t at, k_timeout_t period)
{
	(void)period;
	timer->running = true;
	timer->at = -2 - at.ticks;
	if (timer->at <= (int64_t)announced)
		timer->at = (int64_t)announced + 1;
}

void
k_timer_stop(struct k_timer *timer)
{
	timer->running = false;
}
