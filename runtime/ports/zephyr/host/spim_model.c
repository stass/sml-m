/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "smlm_zephyr.h"
#include "spim_model.h"

/* A pad of the bus as its last configuration and its latch have it. */
typedef struct pad {
	bool	out, pulled_up, high;
} pad_t;

enum { PADS = 96 };

NRF_SPIM_Type fake_spim;

static struct {
	smlm_spi_wire_t	*wire;
	const uint32_t	*selects;
	uint64_t	 now;		/* in nanoseconds */
	uint64_t	 free;		/* the end of the last clock */
	fake_isr_t	*isr;
	bool		 allowed, pended, masked, inside;
	bool		 runs, looped;	/* by the looks at the clock; out is on in */
	bool		 moving;	/* a transfer is on the wire */
	size_t		 moved;		/* bytes of it */
	bool		 helped;	/* the first bit, if the help stayed for it */
	bool		 start_seen;	/* the driver has looked at the event */
	pad_t		 pads[PADS];
	spim_told_t	 told;
} model;

const uint32_t smlm_zephyr_tick_hz = 32768;

static void
require(bool condition, const char *what)
{
	if (condition)
		return;
	(void)printf("FAIL: the controller: %s\n", what);
	exit(EXIT_FAILURE);
}

void
spim_model_reset(smlm_spi_wire_t *wire, const uint32_t selects[])
{
	memset(&model, 0, sizeof(model));
	memset(&fake_spim, 0, sizeof(fake_spim));
	fake_spim.sent_for_none = 0xff;
	fake_spim.sampled_behind = 2;
	model.wire = wire;
	model.selects = selects;
	model.now = 1000000;
	require(fake_spi_init() == 0 && model.isr != NULL && model.allowed,
	    "its interrupt is not connected");
}

spim_told_t
spim_model_told(void)
{
	model.told.busy = model.pended || fake_spim.enabled;
	return (model.told);
}

void
spim_model_pass(uint64_t ns)
{
	model.now += ns;
}

/* ------------------------------------------------------------------- the kernel */

void
fake_connect(uint32_t number, fake_isr_t *isr)
{
	require(number == FAKE_IRQ, "another interrupt");
	model.isr = isr;
}

void
irq_enable(uint32_t number)
{
	model.allowed = number == FAKE_IRQ;
}

uint32_t
irq_lock(void)
{
	const uint32_t before = model.masked;

	model.masked = true;
	return (before);
}

void
irq_unlock(uint32_t before)
{
	model.masked = before != 0;
}

void
NVIC_SetPendingIRQ(IRQn_Type number)
{
	require(number == FAKE_IRQ, "another interrupt");
	model.pended = true;
}

/* The processor is held in the handler alone, and never with interrupts masked. */
void
k_busy_wait(uint32_t us)
{
	require(model.inside && !model.masked, "the engine's thread or a mask waits");
	model.now += us * UINT64_C(1000);
	if (model.moving)
		fake_spim.events[NRF_SPIM_EVENT_STARTED] = true;
}

bool
spim_model_interrupt(void)
{
	if (!model.pended && !(fake_spim.events[NRF_SPIM_EVENT_END] &&
	    (fake_spim.interrupts & NRF_SPIM_INT_END_MASK) != 0))
		return (false);
	require(!model.masked && !model.inside, "a handler under a mask");
	model.pended = false;
	model.inside = true;
	model.told.interrupts++;
	model.isr(NULL);
	model.inside = false;
	return (true);
}

void
spim_model_runs(bool looped)
{
	model.runs = true;
	model.looped = looped;
}

uint64_t
smlm_zephyr_now(void)
{
	if (model.runs && !model.masked && !model.inside && !spim_model_interrupt() &&
	    !spim_model_byte())
		model.now += 1000000000 / smlm_zephyr_tick_hz;
	return (model.now * smlm_zephyr_tick_hz / 1000000000);
}

void
smlm_zephyr_doorbell_ring(void)
{
}

int
nrf_sys_event_request_global_constlat(void)
{
	model.told.latency++;
	return (0);
}

int
nrf_sys_event_release_global_constlat(void)
{
	require(model.told.latency > 0 && !fake_spim.enabled,
	    "constant latency is given back under it");
	model.told.latency--;
	return (0);
}

/* --------------------------------------------------------------------- the pads */

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	uint32_t part = 0;

	while (part < SPI_PARTS && model.selects[part] != pin)
		part++;
	require(part < SPI_PARTS, "a pad that is no part's select");
	smlm_spi_wire_select(model.wire, part, high, model.now);
}

void
nrf_gpio_cfg(uint32_t pad, uint32_t direction, uint32_t input, uint32_t pull,
    uint32_t drive, uint32_t sense)
{
	require(pad < PADS && !fake_spim.enabled, "a pad is configured under it");
	require(drive == NRF_GPIO_PIN_S0S1 && sense == NRF_GPIO_PIN_NOSENSE,
	    "a pad's drive");
	/* The lines of the bus move here, so no select may float. */
	require(smlm_spi_wire_rests(model.wire),
	    "the bus's pads are taken before every select is high");
	model.pads[pad].out = direction == NRF_GPIO_PIN_DIR_OUTPUT;
	model.pads[pad].pulled_up = pull == NRF_GPIO_PIN_PULLUP;
	require(model.pads[pad].out || input == NRF_GPIO_PIN_INPUT_CONNECT,
	    "an input that reads nothing");
}

void
nrf_gpio_pin_set(uint32_t pad)
{
	require(pad < PADS && !fake_spim.enabled, "a pad is set under it");
	model.pads[pad].high = true;
}

void
nrf_gpio_pin_clear(uint32_t pad)
{
	require(pad < PADS && !fake_spim.enabled, "a pad is cleared under it");
	model.pads[pad].high = false;
}

/* --------------------------------------------------------------- the controller */

void
nrf_spim_pins_set(NRF_SPIM_Type *spim, uint32_t clock, uint32_t out, uint32_t in)
{
	require(!spim->enabled, "its pads are named while it is on");
	spim->clock = clock;
	spim->out = out;
	spim->in = in;
	model.told.claimed = model.pads[clock].out && model.pads[out].out &&
	    !model.pads[in].out && model.pads[in].pulled_up;
}

/* On, it drives its pads: the clock at the mode's level, where the pin must be. */
void
nrf_spim_enable(NRF_SPIM_Type *spim)
{
	require(model.told.claimed, "it is on without its pads");
	require(model.pads[spim->clock].high == (spim->mode >= 2),
	    "the clock's line moves as it is turned on");
	require(spim->order == NRF_SPIM_BIT_ORDER_MSB_FIRST, "the order of the bits");
#ifdef CONFIG_SOC_SERIES_NRF54L
	require(model.told.latency > 0, "its pads are out of reach");
#endif
	spim->enabled = true;
	smlm_spi_wire_clock(model.wire, 16000000 / spim->divisor, spim->mode);
}

void
nrf_spim_disable(NRF_SPIM_Type *spim)
{
	require(!model.moving, "it is turned off under a transfer");
	spim->enabled = false;
}

void
nrf_spim_csn_configure(NRF_SPIM_Type *spim, uint32_t pin, uint32_t polarity,
    uint32_t duration)
{
	require(!spim->enabled && pin == NRF_SPIM_PIN_NOT_CONNECTED && polarity == 0,
	    "a select of its own");
	spim->first_wait = duration;
}

void
nrf_spim_frequency_set(NRF_SPIM_Type *spim, nrf_spim_frequency_t frequency)
{
	const uint32_t bits = (uint32_t)frequency;

	require(!spim->enabled && bits != 0 && (bits & (bits - 1)) == 0 &&
	    bits >= NRF_SPIM_FREQ_125K, "a clock that it does not make");
	spim->divisor = (uint32_t)((UINT64_C(1) << 32) / bits);
}

void
nrf_spim_prescaler_set(NRF_SPIM_Type *spim, uint32_t divisor)
{
	require(!spim->enabled && divisor >= 2 && divisor <= 126 && divisor % 2 == 0,
	    "a clock that it does not make");
	spim->divisor = divisor;
}

void
nrf_spim_iftiming_set(NRF_SPIM_Type *spim, uint32_t delay)
{
	require(!spim->enabled && delay <= 7, "its sampling is set while it is on");
	spim->sampled_behind = delay;
}

void
nrf_spim_configure(NRF_SPIM_Type *spim, nrf_spim_mode_t mode, uint32_t order)
{
	require(!spim->enabled, "its mode is set while it is on");
	spim->mode = mode;
	spim->order = order;
}

void
nrf_spim_orc_set(NRF_SPIM_Type *spim, uint8_t byte)
{
	spim->sent_for_none = byte;
}

void
nrf_spim_tx_buffer_set(NRF_SPIM_Type *spim, const uint8_t *bytes, size_t count)
{
	require(!model.moving, "a pointer under a transfer");
	spim->tx = bytes;
	spim->tx_bytes = count;
	if (count > 0)
		model.told.sent_from = bytes;
}

void
nrf_spim_rx_buffer_set(NRF_SPIM_Type *spim, uint8_t *bytes, size_t count)
{
	require(!model.moving, "a pointer under a transfer");
	spim->rx = bytes;
	spim->rx_bytes = count;
	if (count > 0)
		model.told.received_into = bytes;
}

uint32_t
nrf_spim_tx_amount_get(const NRF_SPIM_Type *spim)
{
	return ((uint32_t)spim->tx_amount);
}

uint32_t
nrf_spim_rx_amount_get(const NRF_SPIM_Type *spim)
{
	return ((uint32_t)spim->rx_amount);
}

void
nrf_spim_event_clear(NRF_SPIM_Type *spim, nrf_spim_event_t event)
{
	spim->events[event] = false;
}

bool
nrf_spim_event_check(const NRF_SPIM_Type *spim, nrf_spim_event_t event)
{
	if (event == NRF_SPIM_EVENT_STARTED && spim->events[event])
		model.start_seen = true;
	return (spim->events[event]);
}

void
nrf_spim_int_enable(NRF_SPIM_Type *spim, uint32_t mask)
{
	spim->interrupts |= mask;
}

void
nrf_spim_int_disable(NRF_SPIM_Type *spim, uint32_t mask)
{
	spim->interrupts &= ~mask;
}

/* The register without a name, by which the first bit is helped. */
static uint32_t
help_of(const NRF_SPIM_Type *spim)
{
	uint32_t value;

	memcpy(&value, (const char *)spim + FAKE_HELP, sizeof(value));
	return (value);
}

void
nrf_spim_task_trigger(NRF_SPIM_Type *spim, nrf_spim_task_t task)
{
	require(task == NRF_SPIM_TASK_START && spim->enabled && !model.moving &&
	    !spim->events[NRF_SPIM_EVENT_END], "a start under a transfer");
	model.moving = true;
	model.moved = 0;
	model.start_seen = false;
	model.helped = help_of(spim) == 0x82 && spim->first_wait > spim->divisor / 2;
	require(!model.helped || !spim->events[NRF_SPIM_EVENT_STARTED],
	    "the help ends by an event from before its start");
}

/*
 * The nRF54L15 sends the first bit of a mode that takes it at the first edge wrong, above
 * the divisor 2, unless it is helped from before the start until the transfer has started.
 */
static bool
wrong_first(const NRF_SPIM_Type *spim)
{
#ifdef CONFIG_SOC_SERIES_NRF54L
	return (model.moved == 0 && spim->mode % 2 == 0 && spim->divisor > 2 &&
	    !(model.helped && model.start_seen));
#else
	(void)spim;
	return (false);
#endif
}

/*
 * What is read of a byte: the nRF54L15's data in, when it is sampled later than half of a
 * clock behind the edge, has gone on to the next bit.
 */
static uint8_t
sampled(const NRF_SPIM_Type *spim, uint8_t came)
{
#ifdef CONFIG_SOC_SERIES_NRF54L
	if (2 * spim->sampled_behind > spim->divisor)
		return ((uint8_t)(came << 1 | 1));
#else
	(void)spim;
#endif
	return (came);
}

static void
end(void)
{
	fake_spim.tx_amount = model.moved < fake_spim.tx_bytes ? model.moved :
	    fake_spim.tx_bytes;
	fake_spim.rx_amount = model.moved < fake_spim.rx_bytes ? model.moved :
	    fake_spim.rx_bytes;
	fake_spim.events[NRF_SPIM_EVENT_END] = true;
	model.moving = false;
}

/* The last byte's arrival, in the middle of its last clock, is the transfer's end. */
bool
spim_model_byte(void)
{
	const uint64_t clock = fake_spim.divisor * UINT64_C(1000) / 16;
	const uint64_t begins = model.now > model.free ? model.now : model.free;
	const size_t bytes = fake_spim.tx_bytes > fake_spim.rx_bytes ?
	    fake_spim.tx_bytes : fake_spim.rx_bytes;
	uint8_t sent, came;

	if (!model.moving)
		return (false);
	require(help_of(&fake_spim) == 0, "what helps the first bit is left on");
	sent = model.moved < fake_spim.tx_bytes ? fake_spim.tx[model.moved] :
	    (uint8_t)fake_spim.sent_for_none;
	if (wrong_first(&fake_spim))
		sent &= 0x7f;
	model.free = begins + 8 * clock;
	came = smlm_spi_wire_byte(model.wire, sent, begins, model.free);
	if (model.looped)
		came = sent;
	if (model.moved < fake_spim.rx_bytes)
		fake_spim.rx[model.moved] = sampled(&fake_spim, came);
	model.moved++;
	fake_spim.events[NRF_SPIM_EVENT_STARTED] = true;
	model.now = model.free - clock / 2;
	if (model.moved == bytes)
		end();
	return (true);
}

bool
spim_model_cut(void)
{
	if (model.moving) {
		end();
		return (true);
	}
	if (!fake_spim.events[NRF_SPIM_EVENT_END])
		return (false);
	if (fake_spim.tx_amount > 0)
		fake_spim.tx_amount--;
	if (fake_spim.rx_amount > 0)
		fake_spim.rx_amount--;
	return (true);
}
