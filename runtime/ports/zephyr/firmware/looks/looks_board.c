/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What looks at twelve pads cost on the micro:bit V2 (measure_looks.h), over a timer of the
 * kernel and the pins' interrupt, with the kernel's interrupts masked by the unit's lock.
 * In a firmware with the radio it advertises, or has the connection that a host made,
 * from behind the first stretch on, and each stretch says how often it went to send.
 *
 * The pads are those of the edge connector that the board's own parts leave, its two
 * buttons and the connector's I2C pads.  All are inputs with their pull; the test drives
 * none.  The handlers are timed from inside the kernel's and the pin driver's, whose own
 * work is in what the thread loses and not in the handlers' cycles.
 *
 * In a stretch that is probed a timer of the chip interrupts each millisecond at the
 * highest priority that the kernel gives and masks, and tells how late its handler is.
 */

#include <cmsis_core.h>
#include <hal/nrf_gpio.h>
#include <hal/nrf_timer.h>
#include <zephyr/drivers/timer/nrf_rtc_timer.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>

#include "measure_looks.h"
#include "smlm_zephyr.h"
#include "test_pulse_pad.h"
#include "test_says.h"

/* The first is the one whose pull changes. */
const uint32_t smlm_measure_looks_pads[SMLM_LOOKS_PADS] = {
	NRF_GPIO_PIN_MAP(0, 2), NRF_GPIO_PIN_MAP(0, 3), NRF_GPIO_PIN_MAP(0, 4),
	NRF_GPIO_PIN_MAP(0, 12), NRF_GPIO_PIN_MAP(0, 17), NRF_GPIO_PIN_MAP(0, 1),
	NRF_GPIO_PIN_MAP(0, 13), NRF_GPIO_PIN_MAP(1, 2), NRF_GPIO_PIN_MAP(0, 14),
	NRF_GPIO_PIN_MAP(0, 23), NRF_GPIO_PIN_MAP(0, 26), NRF_GPIO_PIN_MAP(1, 0) };

const uint32_t smlm_measure_looks_tick_hz = CONFIG_SYS_CLOCK_TICKS_PER_SEC;
const bool smlm_measure_looks_writes = false;

/* --------------------------------------------------------------- the unit's port */

static void
alarm_expired(struct k_timer *timer)
{
	const uint32_t began = smlm_measure_looks_timer_begins();

	ARG_UNUSED(timer);
	smlm_looks_due(&smlm_measure_looks_unit);
	smlm_measure_looks_timer_ends(began);
}

static K_TIMER_DEFINE(alarm_timer, alarm_expired, NULL);

void
smlm_zephyr_pin_changed(uint32_t pin)
{
	const uint32_t began = smlm_measure_looks_report_begins();

	ARG_UNUSED(pin);
	smlm_looks_reported(&smlm_measure_looks_unit);
	smlm_measure_looks_report_ends(began);
}

/*
 * The count of the kernel's own clock, read from the chip.  While the kernel calls its
 * timers its time stands at the tick that each was set to, so by that time no handler is
 * ever late.
 */
BUILD_ASSERT(CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC == CONFIG_SYS_CLOCK_TICKS_PER_SEC,
    "a tick is a step of the chip's clock");

static uint64_t
looks_clock(smlm_looks_t *looks)
{
	ARG_UNUSED(looks);
	return (z_nrf_rtc_timer_read());
}

static bool
looks_level(smlm_looks_t *looks, uint32_t pad)
{
	ARG_UNUSED(looks);
	return (smlm_measure_looks_level(smlm_zephyr_pin_high(pad)));
}

static void
looks_ask(smlm_looks_t *looks, uint32_t pad, bool high)
{
	ARG_UNUSED(looks);
	smlm_zephyr_pin_ask(pad, high);
}

static void
looks_forget(smlm_looks_t *looks, uint32_t pad)
{
	ARG_UNUSED(looks);
	smlm_zephyr_pin_forget(pad);
}

/*
 * The kernel takes a time that has passed for the tick behind the last that it told of,
 * which can be long ago.
 */
static void
looks_alarm(smlm_looks_t *looks, uint64_t at)
{
	const uint64_t soonest = z_nrf_rtc_timer_read() + 1;

	ARG_UNUSED(looks);
	if (at > (uint64_t)INT64_MAX / 2) {
		k_timer_stop(&alarm_timer);
		return;
	}
	k_timer_start(&alarm_timer,
	    K_TIMEOUT_ABS_TICKS((int64_t)(at < soonest ? soonest : at)), K_NO_WAIT);
}

static uint32_t
looks_lock(smlm_looks_t *looks)
{
	const uint32_t before = irq_lock();

	ARG_UNUSED(looks);
	smlm_measure_looks_locked();
	return (before);
}

static void
looks_unlock(smlm_looks_t *looks, uint32_t before)
{
	ARG_UNUSED(looks);
	smlm_measure_looks_unlocks();
	irq_unlock(before);
}

static const smlm_looks_port_t looks_port = { .clock = looks_clock,
	.level = looks_level, .ask = looks_ask, .forget = looks_forget,
	.alarm = looks_alarm, .lock = looks_lock, .unlock = looks_unlock };

/* 125 us are 4.096 ticks, and the distance is the 4 whole ones, 122 us. */
#define	TICKS(us)	((uint32_t)((uint64_t)(us) * CONFIG_SYS_CLOCK_TICKS_PER_SEC / \
	USEC_PER_SEC))
BUILD_ASSERT((uint64_t)TICKS(SMLM_LOOKS_APART_US) * USEC_PER_SEC >=
    (uint64_t)SMLM_LOOKS_LEAST_US * CONFIG_SYS_CLOCK_TICKS_PER_SEC,
    "the looks are too close to one another");

smlm_looks_t smlm_measure_looks_unit = { .port = &looks_port,
	.apart = TICKS(SMLM_LOOKS_APART_US), .rest = TICKS(SMLM_LOOKS_REST_US) };

/* -------------------------------------------------------------- the board's parts */

static void
cycles_start(void)
{
	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
	__DSB();
	__ISB();
}

uint32_t
smlm_measure_looks_cycles(void)
{
	return (DWT->CYCCNT);
}

/* The pull alone, since the driver may be asking for the pad's level. */
void
smlm_measure_looks_pull(bool up)
{
	const nrf_gpio_pin_pull_t pull = up ? NRF_GPIO_PIN_PULLUP : NRF_GPIO_PIN_PULLDOWN;
	const unsigned int key = irq_lock();

	nrf_gpio_reconfigure(smlm_measure_looks_pads[0], NULL, NULL, &pull, NULL, NULL);
	irq_unlock(key);
}

/* The probe, on the timer of 16 MHz that the pulses' test has, which runs already. */
#define	PROBE		NRF_TIMER3
#define	PROBE_IRQ	TIMER3_IRQn
#define	PROBE_AT	NRF_TIMER_CC_CHANNEL2
#define	PROBE_NOW	NRF_TIMER_CC_CHANNEL3
enum { PROBE_STEPS = 997 * 16 };

static uint32_t probe_at, probes, probe_latest;
static uint64_t probes_late;

static void
probe_handler(const void *argument)
{
	uint32_t late;

	ARG_UNUSED(argument);
	nrf_timer_task_trigger(PROBE, nrf_timer_capture_task_get(PROBE_NOW));
	late = nrf_timer_cc_get(PROBE, PROBE_NOW) - probe_at;
	nrf_timer_event_clear(PROBE, nrf_timer_compare_event_get(PROBE_AT));
	probe_at += PROBE_STEPS;
	nrf_timer_cc_set(PROBE, PROBE_AT, probe_at);
	probes++;
	probes_late += late;
	probe_latest = MAX(probe_latest, late);
}

static void
probe(bool on)
{
	if (!on) {
		irq_disable(PROBE_IRQ);
		nrf_timer_int_disable(PROBE, nrf_timer_compare_int_get(PROBE_AT));
		return;
	}
	probes = probe_latest = 0;
	probes_late = 0;
	nrf_timer_task_trigger(PROBE, nrf_timer_capture_task_get(PROBE_NOW));
	probe_at = nrf_timer_cc_get(PROBE, PROBE_NOW) + PROBE_STEPS;
	nrf_timer_cc_set(PROBE, PROBE_AT, probe_at);
	nrf_timer_event_clear(PROBE, nrf_timer_compare_event_get(PROBE_AT));
	nrf_timer_int_enable(PROBE, nrf_timer_compare_int_get(PROBE_AT));
	NVIC_ClearPendingIRQ(PROBE_IRQ);
	irq_enable(PROBE_IRQ);
}

/* ----------------------------------------------------------------- the stretches */

static bool radio;
static uint32_t sent;

void
smlm_measure_looks_beside_begins(void)
{
	radio = smlm_test_radio_on();
}

void
smlm_measure_looks_beside(const smlm_measure_looks_stretch_t *stretch, uint64_t now)
{
	ARG_UNUSED(stretch);
	ARG_UNUSED(now);
}

void
smlm_measure_looks_stretch_begins(const smlm_measure_looks_stretch_t *stretch)
{
	if (stretch->probed)
		probe(true);
	sent = smlm_test_radio_sent();
}

void
smlm_measure_looks_stretch_ends(const smlm_measure_looks_stretch_t *stretch)
{
	sent = smlm_test_radio_sent() - sent;
	if (stretch->probed)
		probe(false);
}

void
smlm_measure_looks_stretch_says(const smlm_measure_looks_stretch_t *stretch)
{
	if (stretch->probed) {
		smlm_test_say_value("probes", probes);
		smlm_test_say_value("probes late, ns, mean",
		    (uint32_t)(probes_late * 1000 / 16 / probes));
		smlm_test_say_value("probes late, ns, most", probe_latest * 125 / 2);
	}
	if (!radio)
		return;
	smlm_test_say_value("sendings of the radio in a thousand seconds",
	    (uint32_t)((uint64_t)sent * 1000 / stretch->seconds));
	smlm_test_say_value("us from event to event of a connection",
	    smlm_test_radio_now().interval);
	smlm_test_say_value("connections that have ended", smlm_test_radio_now().ends);
}

void
smlm_measure_looks_say(const char *text)
{
	smlm_test_say(text);
	smlm_test_say("\r\n");
}

void
smlm_measure_looks_say_value(const char *name, uint32_t value)
{
	smlm_test_say_value(name, value);
}

/* The firmware ends here and the chip halts, so nothing is said behind this line. */
void
smlm_zephyr_fault_record(const smlm_zephyr_fault_t *fault)
{
	(void)smlm_test_fail("a fatal error, by Zephyr's number", fault->reason);
	for (uint32_t i = 0; i < fault->count; i++)
		smlm_test_say_value(fault->words[i].name, fault->words[i].value);
}

/*
 * The chip's clock counts 512 seconds and begins anew.  To read it takes longer in the
 * first 32 of them, by which the passes of the thread would differ, so that a run, which
 * takes less than the rest, begins behind them.
 */
static void
wait_for_even_clock(void)
{
	enum { LAP = 512, UNEVEN = 32, SPARE = 4 };
	uint32_t second;

	do {
		k_sleep(K_MSEC(500));
		second = (uint32_t)(z_nrf_rtc_timer_read() / CONFIG_SYS_CLOCK_TICKS_PER_SEC %
		    LAP);
	} while (second < UNEVEN || second >= UNEVEN + SPARE);
}

/* A run in each lap of the clock, for whoever reads the console. */
void
smlm_zephyr_main(void)
{
	smlm_test_pulse_ready();
	cycles_start();
	for (uint32_t i = 0; i < SMLM_LOOKS_PADS; i++)
		smlm_zephyr_pin_claim(smlm_measure_looks_pads[i], true, false);
	IRQ_CONNECT(PROBE_IRQ, 0, probe_handler, NULL, 0);
	for (uint32_t run = 1;; run++) {
		uint64_t kernels;

		wait_for_even_clock();
		smlm_test_say("\r\nlooks, micro:bit V2, run ");
		smlm_test_say_number(run);
		smlm_test_say("\r\n");
		kernels = smlm_zephyr_now();
		smlm_test_say_value("steps of the chip's clock since the kernel's",
		    (uint32_t)(z_nrf_rtc_timer_read() - kernels));
		smlm_test_say_value("cycles a microsecond", SystemCoreClock / 1000000);
		smlm_test_say(smlm_measure_looks_run() ? "looks: DONE\r\n" :
		    "looks: FAILED\r\n");
	}
}
