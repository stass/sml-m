/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The model of twim_model.h. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "smlm_zephyr.h"
#include "twim_model.h"

typedef struct pad {
	bool		configured;
	bool		driven;
	bool		high;		/* of the output's level */
	uint32_t	bus;
	bool		clock;		/* and not the data line */
} pad_t;

NRF_TWIM_Type fake_twims[FAKE_BUSES];
wires_t wires[FAKE_BUSES];

static pad_t pads[FAKE_PADS];
static struct {
	fake_isr_t	*isr;
	const void	*which;
	bool		enabled;
	bool		pending;
} lines[FAKE_BUSES];
static uint32_t masked;
static bool handling;
static struct k_timer *timers[FAKE_BUSES];

/*
 * The time, and the last of which the kernel has told its timers.  A passed time is
 * the tick behind the latter, and the next interrupt is no nearer than some ticks.
 */
enum { LEAST_TICKS_TO_AN_INTERRUPT = 3 };
static uint64_t now, announced, interrupt_from;
static bool announcing;

const uint32_t smlm_zephyr_tick_hz = 32768;

static void
expect(bool condition, const char *what)
{
	if (condition)
		return;
	fprintf(stderr, "the controller: %s\n", what);
	exit(EXIT_FAILURE);
}

/* The handlers whose time it is, one after the other. */
static void
serve(void)
{
	bool found = true;

	if (masked > 0 || handling)
		return;
	handling = true;
	while (found) {
		found = false;
		for (uint32_t i = 0; i < FAKE_BUSES; i++) {
			const NRF_TWIM_Type *const t = &fake_twims[i];
			bool asked = lines[i].pending;

			for (uint32_t event = 0; event < FAKE_EVENTS; event++)
				asked |= t->events[event] &&
				    (t->interrupts >> event & 1) != 0;
			if (!asked || !lines[i].enabled)
				continue;
			lines[i].pending = false;
			lines[i].isr(lines[i].which);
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
		if (timers[i]->running && timers[i]->at <= (int64_t)now &&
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
	interrupt_from = now + LEAST_TICKS_TO_AN_INTERRUPT;
	serve();
}

void
twim_model_reset(void)
{
	memset(fake_twims, 0, sizeof(fake_twims));
	memset(wires, 0, sizeof(wires));
	memset(pads, 0, sizeof(pads));
	for (uint32_t i = 0; i < FAKE_BUSES; i++) {
		lines[i].enabled = false;
		lines[i].pending = false;
		timers[i]->running = false;
	}
	now = announced = interrupt_from = 0;
}

uint64_t
twim_model_now(void)
{
	return (now);
}

bool
twim_model_running(uint32_t bus)
{
	return (fake_twims[bus].started);
}

void
twim_model_whole(uint32_t bus, const uint8_t *reply)
{
	NRF_TWIM_Type *const t = &fake_twims[bus];

	expect(t->started && t->enabled, "a transfer that has begun");
	expect(t->rx_bytes == 0 ? t->shorts == NRF_TWIM_SHORT_LASTTX_STOP_MASK :
	    (t->shorts & NRF_TWIM_SHORT_LASTRX_STOP_MASK) != 0,
	    "a stop behind the last byte");
	expect(t->reads || t->rx_bytes == 0 ||
	    (t->shorts & NRF_TWIM_SHORT_LASTTX_STARTRX_MASK) != 0,
	    "a repeated start behind the last byte sent");
	/* The amount of a way that it has not stays the last transfer's. */
	if (!t->reads)
		t->tx_amount = t->tx_bytes;
	if (t->rx_bytes > 0) {
		memcpy(t->rx, reply, t->rx_bytes);
		t->rx_amount = t->rx_bytes;
	}
	t->started = false;
	t->events[NRF_TWIM_EVENT_STOPPED] = true;
	serve();
}

void
twim_model_break(uint32_t bus, uint32_t error, const uint8_t *reply,
    uint32_t arrived)
{
	NRF_TWIM_Type *const t = &fake_twims[bus];

	expect(t->started && t->enabled, "a transfer that has begun");
	memcpy(t->rx, reply, arrived);
	t->tx_amount = t->reads ? t->tx_amount : t->tx_bytes;
	t->rx_amount = arrived;
	if (error != 0) {
		/* A write's one refused byte is its last, behind which the stop comes. */
		const bool asked = error == NRF_TWIM_ERROR_DATA_NACK &&
		    t->shorts == NRF_TWIM_SHORT_LASTTX_STOP_MASK && !t->stopping;

		t->events[NRF_TWIM_EVENT_LASTTX] |= asked;
		t->stopping |= asked;
		t->error |= error;
		t->events[NRF_TWIM_EVENT_ERROR] = true;
		serve();
		expect(t->stopping, "a stop is asked for behind an error");
		expect(!asked || t->stops == 0, "a stop is asked for once");
	}
	t->started = false;
	t->events[NRF_TWIM_EVENT_STOPPED] = true;
	serve();
}

void
twim_model_pass(uint64_t until)
{
	while (now < until) {
		now++;
		if (now >= interrupt_from)
			announce();
	}
}

void
twim_model_leap(uint64_t until)
{
	now = until;
	announce();
}

/* ---- the kernel ---- */

uint64_t
smlm_zephyr_now(void)
{
	return (announcing ? announced : now);
}

void
smlm_zephyr_doorbell_ring(void)
{
}

void
fake_connect(uint32_t number, fake_isr_t *isr, const void *which)
{
	lines[number - FAKE_FIRST_IRQ].isr = isr;
	lines[number - FAKE_FIRST_IRQ].which = which;
}

void
irq_enable(uint32_t number)
{
	lines[number - FAKE_FIRST_IRQ].enabled = true;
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
	serve();
}

void
NVIC_SetPendingIRQ(IRQn_Type number)
{
	lines[number - FAKE_FIRST_IRQ].pending = true;
	serve();
}

void
NVIC_ClearPendingIRQ(IRQn_Type number)
{
	lines[number - FAKE_FIRST_IRQ].pending = false;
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

/* ---- the controller ---- */

void
nrf_twim_task_trigger(NRF_TWIM_Type *t, nrf_twim_task_t task)
{
	expect(t->enabled, "a task of one that is on");
	if (task == NRF_TWIM_TASK_STOP) {
		t->stopping = true;
		t->stops++;
		return;
	}
	expect(!t->started, "one transfer at a time");
	expect(t->interrupts == (NRF_TWIM_INT_STOPPED_MASK |
	    NRF_TWIM_INT_ERROR_MASK), "its interrupts are on");
	expect(t->frequency != 0, "its rate");
	expect(pads[t->clock].configured && !pads[t->clock].driven &&
	    pads[t->data].configured && !pads[t->data].driven,
	    "its pads are left to it");
	t->started = true;
	t->stopping = false;
	t->stops = 0;
	t->reads = task == NRF_TWIM_TASK_STARTRX;
	wires[t - fake_twims].begins++;
}

void
nrf_twim_event_clear(NRF_TWIM_Type *t, nrf_twim_event_t event)
{
	t->events[event] = false;
}

bool
nrf_twim_event_check(const NRF_TWIM_Type *t, nrf_twim_event_t event)
{
	return (t->events[event]);
}

void
nrf_twim_shorts_set(NRF_TWIM_Type *t, uint32_t mask)
{
	t->shorts = mask;
}

void
nrf_twim_int_enable(NRF_TWIM_Type *t, uint32_t mask)
{
	t->interrupts |= mask;
}

void
nrf_twim_int_disable(NRF_TWIM_Type *t, uint32_t mask)
{
	t->interrupts &= ~mask;
}

void
nrf_twim_enable(NRF_TWIM_Type *t)
{
	t->enabled = true;
}

/* Whatever it was at is over, with no event. */
void
nrf_twim_disable(NRF_TWIM_Type *t)
{
	t->enabled = false;
	t->started = false;
	t->stopping = false;
}

void
nrf_twim_pins_set(NRF_TWIM_Type *t, uint32_t clock, uint32_t data)
{
	expect(!t->enabled, "its pads are chosen while it is off");
	t->clock = clock;
	t->data = data;
	pads[clock].bus = pads[data].bus = (uint32_t)(t - fake_twims);
	pads[clock].clock = true;
}

void
nrf_twim_frequency_set(NRF_TWIM_Type *t, nrf_twim_frequency_t frequency)
{
	expect(!t->enabled, "its rate is chosen while it is off");
	t->frequency = frequency;
}

uint32_t
nrf_twim_errorsrc_get_and_clear(NRF_TWIM_Type *t)
{
	const uint32_t error = t->error;

	t->error = 0;
	return (error);
}

void
nrf_twim_address_set(NRF_TWIM_Type *t, uint8_t address)
{
	t->address = address;
}

void
nrf_twim_tx_buffer_set(NRF_TWIM_Type *t, const uint8_t *bytes, size_t count)
{
	t->tx = bytes;
	t->tx_bytes = count;
}

void
nrf_twim_rx_buffer_set(NRF_TWIM_Type *t, uint8_t *bytes, size_t count)
{
	t->rx = bytes;
	t->rx_bytes = count;
}

size_t
nrf_twim_txd_amount_get(const NRF_TWIM_Type *t)
{
	return (t->tx_amount);
}

size_t
nrf_twim_rxd_amount_get(const NRF_TWIM_Type *t)
{
	return (t->rx_amount);
}

/* ---- the pads ---- */

/* A clock line that rises is a clock to a part that holds the data line. */
static void
clock_moves(uint32_t pad, bool was_low)
{
	wires_t *const w = &wires[pads[pad].bus];

	if (!pads[pad].clock || !was_low ||
	    (pads[pad].driven && !pads[pad].high))
		return;
	w->clocks++;
	if (w->data_held > 0)
		w->data_held--;
}

void
nrf_gpio_cfg(uint32_t pad, uint32_t direction, uint32_t input, uint32_t pull,
    uint32_t drive, uint32_t sense)
{
	const bool low = pads[pad].driven && !pads[pad].high;

	expect(input == NRF_GPIO_PIN_INPUT_CONNECT && pull == NRF_GPIO_PIN_NOPULL &&
	    drive == NRF_GPIO_PIN_S0D1 && sense == NRF_GPIO_PIN_NOSENSE,
	    "a pad that is read, and pulls low alone");
	pads[pad].configured = true;
	pads[pad].driven = direction == NRF_GPIO_PIN_DIR_OUTPUT;
	clock_moves(pad, low);
}

void
nrf_gpio_pin_dir_set(uint32_t pad, uint32_t direction)
{
	expect(pads[pad].configured, "a pad is configured before it is driven");
	pads[pad].driven = direction == NRF_GPIO_PIN_DIR_OUTPUT;
}

void
nrf_gpio_pin_set(uint32_t pad)
{
	const bool low = pads[pad].driven && !pads[pad].high;

	pads[pad].high = true;
	clock_moves(pad, low);
}

void
nrf_gpio_pin_clear(uint32_t pad)
{
	pads[pad].high = false;
}

uint32_t
nrf_gpio_pin_read(uint32_t pad)
{
	const wires_t *const w = &wires[pads[pad].bus];

	if (pads[pad].driven && !pads[pad].high)
		return (0);
	return (pads[pad].clock ? !w->clock_held : w->data_held == 0);
}
