/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Nordic's controller of spi_model.h, behind the functions of fake_spim.h. */

#include <string.h>

#include "fake_spim.h"
#include "smlm_zephyr.h"
#include "spi_model.h"

/* A pad of the bus as its last configuration and its latch have it. */
typedef struct pad {
	bool	out, pulled_up, high;
} pad_t;

enum { PADS = 96 };

NRF_SPIM_Type fake_spim;

static struct {
	bool		 moving;	/* a transfer is on the wire */
	size_t		 moved;		/* bytes of it */
	bool		 helped;	/* the first bit, if the help stayed for it */
	bool		 start_seen;	/* the driver has looked at the event */
	fake_isr_t	*isr;
	pad_t		 pads[PADS];
} model;

static void
serve(void)
{
	model.isr(NULL);
}

void
spi_controller_reset(void)
{
	memset(&model, 0, sizeof(model));
	memset(&fake_spim, 0, sizeof(fake_spim));
	fake_spim.sent_for_none = 0xff;
	fake_spim.sampled_behind = 2;
	spi_model_require(fake_spi_init() == 0, "it is not ready");
}

bool
spi_controller_asks(void)
{
	return (fake_spim.events[NRF_SPIM_EVENT_END] &&
	    (fake_spim.interrupts & NRF_SPIM_INT_END_MASK) != 0);
}

bool
spi_controller_is_on(void)
{
	return (fake_spim.enabled);
}

void
spi_controller_waited(uint32_t us)
{
	(void)us;
	if (model.moving)
		fake_spim.events[NRF_SPIM_EVENT_STARTED] = true;
}

/* The divisors are the powers of two, or the even numbers. */
uint32_t
spi_model_clock(uint32_t rate)
{
	uint32_t divisor = 2;

	while (16000000 > (uint64_t)rate * divisor)
		divisor += NRF_SPIM_HAS_FREQUENCY ? divisor : 2;
	return (16000000 / divisor);
}

/* ------------------------------------------------------------------- the kernel */

void
fake_connect(uint32_t number, fake_isr_t *isr)
{
	spi_model_require(number == FAKE_IRQ, "another interrupt");
	model.isr = isr;
	spi_model.isr = serve;
}

void
irq_enable(uint32_t number)
{
	spi_model.allowed = number == FAKE_IRQ;
}

void
NVIC_SetPendingIRQ(IRQn_Type number)
{
	spi_model_require(number == FAKE_IRQ, "another interrupt");
	spi_model.pended = true;
}

int
nrf_sys_event_request_global_constlat(void)
{
	spi_model.told.latency++;
	return (0);
}

int
nrf_sys_event_release_global_constlat(void)
{
	spi_model_require(spi_model.told.latency > 0 && !fake_spim.enabled,
	    "constant latency is given back under it");
	spi_model.told.latency--;
	return (0);
}

/* --------------------------------------------------------------------- the pads */

void
spi_controller_pad(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
	spi_model_require(false, "a pad that is no part's select");
}

void
nrf_gpio_cfg(uint32_t pad, uint32_t direction, uint32_t input, uint32_t pull,
    uint32_t drive, uint32_t sense)
{
	spi_model_require(pad < PADS && !fake_spim.enabled, "a pad is configured under it");
	spi_model_require(drive == NRF_GPIO_PIN_S0S1 && sense == NRF_GPIO_PIN_NOSENSE,
	    "a pad's drive");
	/* The lines of the bus move here, so no select may float. */
	spi_model_require(smlm_spi_wire_rests(spi_model.wire),
	    "the bus's pads are taken before every select is high");
	model.pads[pad].out = direction == NRF_GPIO_PIN_DIR_OUTPUT;
	model.pads[pad].pulled_up = pull == NRF_GPIO_PIN_PULLUP;
	spi_model_require(model.pads[pad].out || input == NRF_GPIO_PIN_INPUT_CONNECT,
	    "an input that reads nothing");
}

void
nrf_gpio_pin_set(uint32_t pad)
{
	spi_model_require(pad < PADS && !fake_spim.enabled, "a pad is set under it");
	model.pads[pad].high = true;
}

void
nrf_gpio_pin_clear(uint32_t pad)
{
	spi_model_require(pad < PADS && !fake_spim.enabled, "a pad is cleared under it");
	model.pads[pad].high = false;
}

/* --------------------------------------------------------------- the controller */

void
nrf_spim_pins_set(NRF_SPIM_Type *spim, uint32_t clock, uint32_t out, uint32_t in)
{
	spi_model_require(!spim->enabled, "its pads are named while it is on");
	spim->clock = clock;
	spim->out = out;
	spim->in = in;
	spi_model.told.claimed = model.pads[clock].out && model.pads[out].out &&
	    !model.pads[in].out && model.pads[in].pulled_up;
}

/* On, it drives its pads: the clock at the mode's level, where the pin must be. */
void
nrf_spim_enable(NRF_SPIM_Type *spim)
{
	spi_model_require(spi_model.told.claimed, "it is on without its pads");
	spi_model_require(model.pads[spim->clock].high == (spim->mode >= 2),
	    "the clock's line moves as it is turned on");
	spi_model_require(spim->order == NRF_SPIM_BIT_ORDER_MSB_FIRST, "the order of the bits");
#ifdef CONFIG_SOC_SERIES_NRF54L
	spi_model_require(spi_model.told.latency > 0, "its pads are out of reach");
#endif
	spim->enabled = true;
	smlm_spi_wire_clock(spi_model.wire, 16000000 / spim->divisor, spim->mode);
}

void
nrf_spim_disable(NRF_SPIM_Type *spim)
{
	spi_model_require(!model.moving, "it is turned off under a transfer");
	spim->enabled = false;
}

void
nrf_spim_csn_configure(NRF_SPIM_Type *spim, uint32_t pin, uint32_t polarity,
    uint32_t duration)
{
	spi_model_require(!spim->enabled && pin == NRF_SPIM_PIN_NOT_CONNECTED && polarity == 0,
	    "a select of its own");
	spim->first_wait = duration;
}

void
nrf_spim_frequency_set(NRF_SPIM_Type *spim, nrf_spim_frequency_t frequency)
{
	const uint32_t bits = (uint32_t)frequency;

	spi_model_require(!spim->enabled && bits != 0 && (bits & (bits - 1)) == 0 &&
	    bits >= NRF_SPIM_FREQ_125K, "a clock that it does not make");
	spim->divisor = (uint32_t)((UINT64_C(1) << 32) / bits);
}

void
nrf_spim_prescaler_set(NRF_SPIM_Type *spim, uint32_t divisor)
{
	spi_model_require(!spim->enabled && divisor >= 2 && divisor <= 126 && divisor % 2 == 0,
	    "a clock that it does not make");
	spim->divisor = divisor;
}

void
nrf_spim_iftiming_set(NRF_SPIM_Type *spim, uint32_t delay)
{
	spi_model_require(!spim->enabled && delay <= 7, "its sampling is set while it is on");
	spim->sampled_behind = delay;
}

void
nrf_spim_configure(NRF_SPIM_Type *spim, nrf_spim_mode_t mode, uint32_t order)
{
	spi_model_require(!spim->enabled, "its mode is set while it is on");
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
	spi_model_require(!model.moving, "a pointer under a transfer");
	spim->tx = bytes;
	spim->tx_bytes = count;
	if (count > 0)
		spi_model.told.sent_from = bytes;
}

void
nrf_spim_rx_buffer_set(NRF_SPIM_Type *spim, uint8_t *bytes, size_t count)
{
	spi_model_require(!model.moving, "a pointer under a transfer");
	spim->rx = bytes;
	spim->rx_bytes = count;
	if (count > 0)
		spi_model.told.received_into = bytes;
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
	spi_model_require(task == NRF_SPIM_TASK_START && spim->enabled && !model.moving &&
	    !spim->events[NRF_SPIM_EVENT_END], "a start under a transfer");
	model.moving = true;
	model.moved = 0;
	model.start_seen = false;
	model.helped = help_of(spim) == 0x82 && spim->first_wait > spim->divisor / 2;
	spi_model_require(!model.helped || !spim->events[NRF_SPIM_EVENT_STARTED],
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
spi_model_byte(void)
{
	const uint64_t clock = fake_spim.divisor * UINT64_C(1000) / 16;
	const uint64_t begins = spi_model.now > spi_model.free ? spi_model.now : spi_model.free;
	const size_t bytes = fake_spim.tx_bytes > fake_spim.rx_bytes ?
	    fake_spim.tx_bytes : fake_spim.rx_bytes;
	uint8_t sent, came;

	if (!model.moving)
		return (false);
	spi_model_require(help_of(&fake_spim) == 0, "what helps the first bit is left on");
	sent = model.moved < fake_spim.tx_bytes ? fake_spim.tx[model.moved] :
	    (uint8_t)fake_spim.sent_for_none;
	if (wrong_first(&fake_spim))
		sent &= 0x7f;
	spi_model.free = begins + 8 * clock;
	came = smlm_spi_wire_byte(spi_model.wire, sent, begins, spi_model.free);
	if (spi_model.looped)
		came = sent;
	if (model.moved < fake_spim.rx_bytes)
		fake_spim.rx[model.moved] = sampled(&fake_spim, came);
	model.moved++;
	fake_spim.events[NRF_SPIM_EVENT_STARTED] = true;
	spi_model.now = spi_model.free - clock / 2;
	if (model.moved == bytes)
		end();
	return (true);
}

bool
spi_model_cut(void)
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
