/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fake_recorder.h"
#include "recorder_model.h"
#include "smlm_zephyr.h"

/* A pad as its last configuration and its latch have it. */
typedef struct pad {
	bool	driven;			/* else it is pulled low or let go */
	bool	open;
	bool	high;
} pad_t;

enum { PADS = 96, SAMPLE_NS = 2000, EDGE_NS = 100, INTRUDER_NS = 40000 };

/* The sample that the boards' test finds at the pulse's edge. */
#ifdef CONFIG_SOC_SERIES_NRF54L
enum { KNOWN = 8 };
#else
enum { KNOWN = 6 };
#endif

recorder_model_t	recorder_model;
NRF_SPIM_Type		fake_sampler;
NRF_PWM_Type		fake_player;
const uint32_t		smlm_zephyr_tick_hz = 32768;

static struct {
	fake_isr_t	*isr;
	bool		allowed, pended, masked, inside;
	pad_t		pads[PADS];

	bool		moving;		/* a transfer is under way */
	uint64_t	started;
	uint64_t	first;		/* the time of its first sample */
	size_t		moved;

	bool		playing;
	uint64_t	rises, falls;	/* the pulse's two ends */
	bool		began, over;	/* the test was told so */
	bool		high;		/* the pulse's level */
} chip;

static void
require(bool condition, const char *what)
{
	if (condition)
		return;
	(void)printf("FAIL: the recorder's blocks: %s\n", what);
	exit(EXIT_FAILURE);
}

void
recorder_model_reset(void)
{
	memset(&recorder_model, 0, sizeof(recorder_model));
	memset(&chip, 0, sizeof(chip));
	memset(&fake_sampler, 0, sizeof(fake_sampler));
	memset(&fake_player, 0, sizeof(fake_player));
	recorder_model.now = 1000000;
	recorder_model.ends = RECORDER_MODEL_NEVER;
	require(fake_recorder_init() == 0 && chip.isr != NULL && chip.allowed,
	    "their interrupt is not connected");
}

/* ----------------------------------------------------------------------- the pads */

static bool
at_pulse(uint32_t pad, uint64_t at)
{
	return (chip.playing && fake_player.pad == pad && at >= chip.rises &&
	    at < chip.falls);
}

/*
 * What drives the pad: the unit in its pulse, and else the latch, but for a pad that the
 * controller hears, which it takes from the latch and leaves to the pad's pull-up.
 */
static bool
drive_of(uint32_t pad, uint64_t at)
{
	if (at_pulse(pad, at))
		return (chip.high);
	return (chip.pads[pad].high || (fake_sampler.enabled && fake_sampler.in == pad));
}

static bool
level_until(uint32_t pad, uint64_t at, uint64_t *until)
{
	uint64_t part = RECORDER_MODEL_NEVER;
	bool pulled = false;

	if (recorder_model.pulls != NULL)
		pulled = recorder_model.pulls(pad, at, &part);
	*until = part;
	if (chip.playing && fake_player.pad == pad) {
		if (at < chip.rises && chip.rises < *until)
			*until = chip.rises;
		else if (at < chip.falls && at >= chip.rises && chip.falls < *until)
			*until = chip.falls;
	}
	if (chip.pads[pad].driven)
		return (drive_of(pad, at));
	return (drive_of(pad, at) && !pulled);
}

bool
recorder_model_level(uint32_t pad, uint64_t at)
{
	uint64_t until;

	return (level_until(pad, at, &until));
}

bool
recorder_model_let_go(uint32_t pad)
{
	return (chip.pads[pad].open && chip.pads[pad].high);
}

bool
recorder_model_driven_low(uint32_t pad)
{
	return (chip.pads[pad].driven && !chip.pads[pad].high);
}

void
nrf_gpio_cfg(uint32_t pad, uint32_t direction, uint32_t input, uint32_t pull,
    uint32_t drive, uint32_t sense)
{
	require(pad < PADS && !fake_sampler.enabled && !fake_player.enabled,
	    "a pad is configured under them");
	require(direction == NRF_GPIO_PIN_DIR_OUTPUT && input == NRF_GPIO_PIN_INPUT_CONNECT &&
	    sense == NRF_GPIO_PIN_NOSENSE, "a pad's configuration");
	chip.pads[pad].driven = drive == NRF_GPIO_PIN_S0S1;
	chip.pads[pad].open = drive == NRF_GPIO_PIN_S0D1 && pull == NRF_GPIO_PIN_PULLUP;
	require(!chip.pads[pad].driven || !chip.pads[pad].high, "a pad is driven high");
}

void
nrf_gpio_pin_set(uint32_t pad)
{
	require(pad < PADS && !chip.pads[pad].driven, "a pad is driven high");
	chip.pads[pad].high = true;
}

void
nrf_gpio_pin_clear(uint32_t pad)
{
	require(pad < PADS, "a pad that no chip has");
	chip.pads[pad].high = false;
}

/* --------------------------------------------------------------- time and its events */

static uint64_t
sample_at(size_t which)
{
	return (chip.first + which * SAMPLE_NS);
}

static uint8_t
byte_of(size_t which)
{
	uint64_t until = 0;
	bool level = false;
	uint8_t byte = 0;

	for (uint32_t bit = 0; bit < 8; bit++) {
		const uint64_t at = sample_at(which * 8 + bit);

		if (at >= until)
			level = level_until(fake_sampler.in, at, &until);
		byte = (uint8_t)(byte << 1 | (level ? 1 : 0));
	}
	return (byte);
}

static void
take_samples(uint64_t time)
{
	const size_t short_by = recorder_model.cut ? 1 : 0;

	while (chip.moving && chip.moved < fake_sampler.rx_bytes - short_by &&
	    sample_at(chip.moved * 8 + 7) <= time) {
		fake_sampler.rx[chip.moved] = byte_of(chip.moved);
		chip.moved++;
	}
	if (!chip.moving || time < recorder_model.ends)
		return;
	recorder_model.cut = false;
	fake_sampler.rx_amount = chip.moved;
	fake_sampler.ended = true;
	chip.moving = false;
}

static void
tell_moves(uint64_t time)
{
	if (!chip.playing || recorder_model.moves == NULL)
		return;
	if (!chip.began && time >= chip.rises) {
		chip.began = true;
		recorder_model.moves(fake_player.pad, chip.high, chip.rises);
	}
	if (!chip.over && time >= chip.falls) {
		chip.over = true;
		recorder_model.moves(fake_player.pad, !chip.high, chip.falls);
	}
}

static void
go_to(uint64_t time)
{
	take_samples(time);
	tell_moves(time);
	recorder_model.now = time;
}

static bool
due(void)
{
	return (chip.pended || (fake_sampler.ended && fake_sampler.interrupts != 0 &&
	    !recorder_model.held));
}

void
recorder_model_interrupts(void)
{
	while (chip.allowed && !chip.masked && !chip.inside && due()) {
		chip.pended = false;
		chip.inside = true;
		recorder_model.interrupts++;
		chip.isr(NULL);
		chip.inside = false;
	}
}

void
recorder_model_pass_to(uint64_t time)
{
	while (recorder_model.ends > recorder_model.now && recorder_model.ends <= time) {
		go_to(recorder_model.ends);
		recorder_model_interrupts();
	}
	if (time > recorder_model.now)
		go_to(time);
	recorder_model_interrupts();
}

bool
recorder_model_settled(void)
{
	return (!fake_sampler.enabled && !fake_player.enabled && !chip.moving);
}

/* ------------------------------------------------------------------- the kernel */

void
fake_connect(uint32_t number, fake_isr_t *isr)
{
	require(number == FAKE_IRQ, "another interrupt");
	chip.isr = isr;
}

void
irq_enable(uint32_t number)
{
	chip.allowed = number == FAKE_IRQ;
}

uint32_t
irq_lock(void)
{
	const uint32_t before = chip.masked;

	chip.masked = true;
	return (before);
}

void
irq_unlock(uint32_t before)
{
	chip.masked = before != 0;
	recorder_model_interrupts();
}

/* Asked for inside a handler, the next turn is that of a report: all is at rest. */
void
NVIC_SetPendingIRQ(IRQn_Type number)
{
	require(number == FAKE_IRQ, "another interrupt");
	require(recorder_model_settled(), "at work at the report");
	chip.pended = true;
}

/* A handler that nothing holds back comes in the middle of a wait. */
void
k_busy_wait(uint32_t us)
{
	require(chip.inside && chip.moving, "a wait beside a start");
	go_to(recorder_model.now + us * UINT64_C(1000) + (chip.masked ? 0 : INTRUDER_NS));
	recorder_model.moment = recorder_model.now + EDGE_NS;
}

#ifndef SMLM_TEST_OWN_CLOCK
uint64_t
smlm_zephyr_now(void)
{
	return (recorder_model.now * smlm_zephyr_tick_hz / 1000000000);
}
#endif

void (*recorder_model_rung)(void);

void
smlm_zephyr_doorbell_ring(void)
{
	require(chip.inside && (recorder_model_settled() || chip.pended),
	    "at work behind the end");
	if (recorder_model_rung != NULL)
		recorder_model_rung();
}

int
nrf_sys_event_request_global_constlat(void)
{
	recorder_model.latency++;
	return (0);
}

int
nrf_sys_event_release_global_constlat(void)
{
	recorder_model.latency--;
	return (0);
}

/* --------------------------------------------------------------- the controller */

void
nrf_spim_pins_set(NRF_SPIM_Type *spim, uint32_t clock, uint32_t out, uint32_t in)
{
	require(!spim->enabled && !fake_player.enabled, "a turn is begun under another");
	require(out == NRF_SPIM_PIN_NOT_CONNECTED, "a data out, which is low at rest");
#ifndef CONFIG_SOC_SERIES_NRF54L
	require(clock < PADS && chip.pads[clock].driven, "no turn ends without a clock's pad");
#endif
	spim->clock = clock;
	spim->in = in;
}

void
nrf_spim_enable(NRF_SPIM_Type *spim)
{
	require(chip.pads[spim->in].open, "the pad that is heard is not let go");
	require(spim->divisor == 32, "a clock of another pace");
	spim->enabled = true;
}

void
nrf_spim_disable(NRF_SPIM_Type *spim)
{
	require(!chip.moving, "it is turned off under a transfer");
	spim->enabled = false;
}

void
nrf_spim_frequency_set(NRF_SPIM_Type *spim, nrf_spim_frequency_t frequency)
{
	require(!spim->enabled, "its clock is set while it is on");
	spim->divisor = (uint32_t)((UINT64_C(1) << 32) / (uint32_t)frequency);
}

void
nrf_spim_prescaler_set(NRF_SPIM_Type *spim, uint32_t divisor)
{
	require(!spim->enabled, "its clock is set while it is on");
	spim->divisor = divisor;
}

void
nrf_spim_configure(NRF_SPIM_Type *spim, nrf_spim_mode_t mode, uint32_t order)
{
	require(mode == NRF_SPIM_MODE_1, "a mode whose first bit the chips can lose");
	require(!spim->enabled && order == NRF_SPIM_BIT_ORDER_MSB_FIRST, "the order of bits");
}

void
nrf_spim_tx_buffer_set(NRF_SPIM_Type *spim, const uint8_t *bytes, size_t count)
{
	(void)spim;
	(void)bytes;
	require(count == 0, "bytes that go out");
}

void
nrf_spim_rx_buffer_set(NRF_SPIM_Type *spim, uint8_t *bytes, size_t count)
{
	require(!chip.moving && count < 1 << 16, "a pointer under a transfer, or a count");
	spim->rx = bytes;
	spim->rx_bytes = count;
	recorder_model.from = bytes;
	recorder_model.bytes = (uint32_t)count;
}

uint32_t
nrf_spim_rx_amount_get(const NRF_SPIM_Type *spim)
{
	return ((uint32_t)spim->rx_amount);
}

void
nrf_spim_task_trigger(NRF_SPIM_Type *spim, nrf_spim_task_t task)
{
	const int64_t lead = 16 * 1000 + EDGE_NS;

	(void)task;
	require(spim->enabled && !chip.moving && !spim->ended, "a start under a transfer");
#ifdef CONFIG_SOC_SERIES_NRF54L
	require(recorder_model.latency > 0, "a start that wakes the clock first");
#endif
	chip.moving = true;
	chip.moved = 0;
	chip.started = recorder_model.now;
	chip.first = (uint64_t)((int64_t)recorder_model.now + lead + recorder_model.phase -
	    KNOWN * SAMPLE_NS);
	recorder_model.ends = sample_at(spim->rx_bytes * 8 - 1) + SAMPLE_NS / 2;
	chip.playing = false;
}

void
nrf_spim_event_clear(NRF_SPIM_Type *spim, nrf_spim_event_t event)
{
	(void)event;
	spim->ended = false;
}

bool
nrf_spim_event_check(const NRF_SPIM_Type *spim, nrf_spim_event_t event)
{
	(void)event;
	return (spim->ended);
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

/* --------------------------------------------------------------------- the unit */

void
nrf_pwm_enable(NRF_PWM_Type *pwm)
{
	pwm->enabled = true;
}

void
nrf_pwm_disable(NRF_PWM_Type *pwm)
{
	require(!chip.playing || recorder_model.now >= chip.falls,
	    "the unit is turned off under a pulse");
	chip.playing = false;
	pwm->enabled = false;
}

void
nrf_pwm_pins_set(NRF_PWM_Type *pwm, const uint32_t pads[NRF_PWM_CHANNEL_COUNT])
{
	require(!pwm->enabled && pads[0] < PADS, "the unit's pads");
	for (uint32_t i = 1; i < NRF_PWM_CHANNEL_COUNT; i++)
		require(pads[i] == NRF_PWM_PIN_NOT_CONNECTED, "a second pad of the unit's");
	pwm->pad = pads[0];
}

void
nrf_pwm_configure(NRF_PWM_Type *pwm, nrf_pwm_clk_t clock, uint32_t mode, uint16_t top)
{
	(void)top;
	require(!pwm->enabled && clock == NRF_PWM_CLK_500kHz && mode == NRF_PWM_MODE_UP,
	    "the unit's counter");
}

void
nrf_pwm_decoder_set(NRF_PWM_Type *pwm, uint32_t load, uint32_t step)
{
	require(!pwm->enabled && load == NRF_PWM_LOAD_WAVE_FORM && step == NRF_PWM_STEP_AUTO,
	    "what the unit reads");
}

void
nrf_pwm_loop_set(NRF_PWM_Type *pwm, uint16_t times)
{
	(void)pwm;
	require(times == 0, "a pulse played again");
}

void
nrf_pwm_sequence_set(NRF_PWM_Type *pwm, uint8_t which, const nrf_pwm_sequence_t *sequence)
{
	require(which == 0 && sequence->length == 4 && sequence->repeats == 0 &&
	    sequence->end_delay == 0, "more than one period");
	pwm->period = sequence->values.p_wave_form;
}

void
nrf_pwm_shorts_set(NRF_PWM_Type *pwm, uint32_t mask)
{
	pwm->stops = mask == NRF_PWM_SHORT_SEQEND0_STOP_MASK;
}

void
nrf_pwm_channel_idle_set(NRF_PWM_Type *pwm, uint8_t channel, bool high)
{
	(void)channel;
	pwm->idle_high = high;
}

/* A unit that is still has its pad at the latch's level, or at that of its register. */
void
nrf_pwm_task_trigger(NRF_PWM_Type *pwm, uint32_t task)
{
	const uint32_t steps = pwm->period->channel_0 & 0x7fff;

	require(task == NRF_PWM_TASK_SEQSTART0 && pwm->enabled && pwm->stops && chip.moving,
	    "a pulse beside no turn");
	require(pwm->period->counter_top >= 3 && pwm->period->counter_top > steps &&
	    pwm->period->counter_top <= 0x7fff, "a period that the unit does not make");
#ifdef CONFIG_SOC_SERIES_NRF54L
	require(pwm->idle_high == chip.pads[pwm->pad].high, "the pad's level at rest");
#endif
	chip.playing = true;
	chip.began = chip.over = false;
	chip.high = (pwm->period->channel_0 & 0x8000) != 0;
	chip.rises = recorder_model.moment;
	chip.falls = chip.rises + steps * SAMPLE_NS;
}
