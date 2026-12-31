/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The model of i2c_model.h over Nordic's controllers. */

#include <string.h>

#include "fake_twim.h"
#include "i2c_model.h"

typedef struct pad {
	bool		configured;
	bool		driven;
	bool		high;		/* of the output's level */
	uint32_t	bus;
	bool		clock;		/* and not the data line */
} pad_t;

NRF_TWIM_Type fake_twims[FAKE_BUSES];

static pad_t pads[FAKE_PADS];
static struct {
	fake_isr_t	*isr;
	const void	*which;
} handlers[FAKE_BUSES];

void
i2c_controllers_reset(void)
{
	memset(fake_twims, 0, sizeof(fake_twims));
	memset(pads, 0, sizeof(pads));
	for (uint32_t i = 0; i < FAKE_BUSES; i++)
		fake_lines[i].on = false;
}

bool
i2c_controllers_ask(uint32_t line)
{
	bool asked = false;

	for (uint32_t event = 0; event < FAKE_EVENTS; event++)
		asked |= fake_twims[line].events[event] &&
		    (fake_twims[line].interrupts >> event & 1) != 0;
	return (asked);
}

bool
i2c_model_at_work(uint32_t bus, smlm_i2c_wire_t *seen)
{
	const NRF_TWIM_Type *const t = &fake_twims[bus];

	if (!t->started)
		return (false);
	*seen = (smlm_i2c_wire_t){ .address = t->address,
	    .count = (uint32_t)(t->reads ? 0 : t->tx_bytes),
	    .wanted = (uint32_t)t->rx_bytes };
	memcpy(seen->bytes, t->tx, seen->count);
	return (true);
}

bool
i2c_model_is_on(uint32_t bus)
{
	return (fake_twims[bus].enabled);
}

/* The fast one is the value by which the clock is low for as long as a part may ask. */
uint32_t
i2c_model_clock(uint32_t bus)
{
	enum { KHZ_390 = 0x06200000 };
	const uint32_t frequency = fake_twims[bus].frequency;

	return (frequency == NRF_TWIM_FREQ_100K ? 100000 :
	    frequency == KHZ_390 ? 390000 : 0);
}

void
i2c_model_whole(uint32_t bus, const uint8_t *reply)
{
	NRF_TWIM_Type *const t = &fake_twims[bus];

	i2c_model_expect(t->started && t->enabled, "a transfer that has begun");
	i2c_model_expect(t->rx_bytes == 0 ? t->shorts == NRF_TWIM_SHORT_LASTTX_STOP_MASK :
	    (t->shorts & NRF_TWIM_SHORT_LASTRX_STOP_MASK) != 0,
	    "a stop behind the last byte");
	i2c_model_expect(t->reads || t->rx_bytes == 0 ||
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
	i2c_model_serve();
}

/* The transfer is over, with the first arrived of the reply. */
static void
stop(NRF_TWIM_Type *t, const uint8_t *reply, uint32_t arrived)
{
	memcpy(t->rx, reply, arrived);
	t->tx_amount = t->reads ? t->tx_amount : t->tx_bytes;
	t->rx_amount = arrived;
	t->started = false;
	t->events[NRF_TWIM_EVENT_STOPPED] = true;
	i2c_model_serve();
}

/* Nordic's controller stops by nothing but the task, which has to follow. */
static void
fail(NRF_TWIM_Type *t, uint32_t error)
{
	/* A write's one refused byte is its last, behind which the stop comes. */
	const bool asked = error == NRF_TWIM_ERROR_DATA_NACK &&
	    t->shorts == NRF_TWIM_SHORT_LASTTX_STOP_MASK && !t->stopping;

	i2c_model_expect(t->started && t->enabled, "a transfer that has begun");
	t->events[NRF_TWIM_EVENT_LASTTX] |= asked;
	t->stopping |= asked;
	t->error |= error;
	t->events[NRF_TWIM_EVENT_ERROR] = true;
	i2c_model_serve();
	i2c_model_expect(t->stopping, "a stop is asked for behind an error");
	i2c_model_expect(!asked || t->stops == 0, "a stop is asked for once");
}

void
i2c_model_break(uint32_t bus, smlm_i2c_end_t how, const uint8_t *reply,
    uint32_t arrived)
{
	NRF_TWIM_Type *const t = &fake_twims[bus];

	fail(t, how == I2C_NO_PART ? NRF_TWIM_ERROR_ADDRESS_NACK :
	    how == I2C_REFUSES ? NRF_TWIM_ERROR_DATA_NACK : NRF_TWIM_ERROR_OVERRUN);
	stop(t, reply, arrived);
}

void
i2c_model_stop(uint32_t bus, const uint8_t *reply, uint32_t arrived)
{
	i2c_model_expect(fake_twims[bus].started, "a transfer that has begun");
	stop(&fake_twims[bus], reply, arrived);
}

void
i2c_model_refuse(uint32_t bus)
{
	fail(&fake_twims[bus], NRF_TWIM_ERROR_ADDRESS_NACK);
}

void
i2c_model_stray(uint32_t bus)
{
	NVIC_SetPendingIRQ(FAKE_FIRST_IRQ + bus);
}

/* ---- the interrupts ---- */

static void
handle(uint32_t line)
{
	handlers[line].isr(handlers[line].which);
}

void
fake_connect(uint32_t number, fake_isr_t *isr, const void *which)
{
	const uint32_t line = number - FAKE_FIRST_IRQ;

	handlers[line].isr = isr;
	handlers[line].which = which;
	fake_lines[line].serve = handle;
}

void
irq_enable(uint32_t number)
{
	fake_lines[number - FAKE_FIRST_IRQ].on = true;
}

void
NVIC_SetPendingIRQ(IRQn_Type number)
{
	fake_lines[number - FAKE_FIRST_IRQ].pending = true;
	i2c_model_serve();
}

void
NVIC_ClearPendingIRQ(IRQn_Type number)
{
	fake_lines[number - FAKE_FIRST_IRQ].pending = false;
}

/* ---- the controller ---- */

void
nrf_twim_task_trigger(NRF_TWIM_Type *t, nrf_twim_task_t task)
{
	i2c_model_expect(t->enabled, "a task of one that is on");
	if (task == NRF_TWIM_TASK_STOP) {
		t->stopping = true;
		t->stops++;
		return;
	}
	i2c_model_expect(!t->started, "one transfer at a time");
	i2c_model_expect(t->interrupts == (NRF_TWIM_INT_STOPPED_MASK |
	    NRF_TWIM_INT_ERROR_MASK), "its interrupts are on");
	i2c_model_expect(t->frequency != 0, "its rate");
	i2c_model_expect(pads[t->clock].configured && !pads[t->clock].driven &&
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
	i2c_model_expect(!t->enabled, "its pads are chosen while it is off");
	t->clock = clock;
	t->data = data;
	pads[clock].bus = pads[data].bus = (uint32_t)(t - fake_twims);
	pads[clock].clock = true;
}

void
nrf_twim_frequency_set(NRF_TWIM_Type *t, nrf_twim_frequency_t frequency)
{
	i2c_model_expect(!t->enabled, "its rate is chosen while it is off");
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

static void
clock_moves(uint32_t pad, bool was_low)
{
	const bool is_low = pads[pad].driven && !pads[pad].high;

	if (pads[pad].clock && was_low != is_low)
		i2c_model_clock_moved(pads[pad].bus, was_low);
}

void
nrf_gpio_cfg(uint32_t pad, uint32_t direction, uint32_t input, uint32_t pull,
    uint32_t drive, uint32_t sense)
{
	const bool low = pads[pad].driven && !pads[pad].high;

	i2c_model_expect(input == NRF_GPIO_PIN_INPUT_CONNECT && pull == NRF_GPIO_PIN_NOPULL &&
	    drive == NRF_GPIO_PIN_S0D1 && sense == NRF_GPIO_PIN_NOSENSE,
	    "a pad that is read, and pulls low alone");
	pads[pad].configured = true;
	pads[pad].driven = direction == NRF_GPIO_PIN_DIR_OUTPUT;
	clock_moves(pad, low);
}

void
nrf_gpio_pin_dir_set(uint32_t pad, uint32_t direction)
{
	i2c_model_expect(pads[pad].configured, "a pad is configured before it is driven");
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
