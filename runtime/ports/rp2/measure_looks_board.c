/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What looks at twelve pads cost on the port's chips (measure_looks.h), over the alarm that
 * the drivers share and the pins' interrupt, both of the lowest priority.  With
 * SMLM_RP2_LOOKS_PANEL the board is an Interstate 75 W, whose panel is refreshed and gets
 * a new picture thirty times a second in every stretch but the first.
 *
 * The pads are free ones, inputs with their pull, and the test drives none.  The handlers
 * are timed from around the port's own, so with the shared alarm's work and without the
 * core's entry and exit.  The cycles are SysTick's, which counts the processor's clock.
 *
 * In a stretch that is probed the third alarm comes each millisecond, at a priority above
 * the looks', and tells how late its handler is.  In a busy one the console writes a line
 * each two milliseconds.
 */

#include <stddef.h>
#include <stdint.h>

#include "hardware/structs/systick.h"
#include "hardware/sync.h"

#include "core.h"
#include "input.h"
#include "measure_looks.h"
#include "rp2.h"
#include "smlm_kinds.h"
#include "timer.h"
#ifdef SMLM_RP2_LOOKS_PANEL
#include "color_led.h"
#include "panel.h"
#endif

const uint64_t smlm_rp2_run_deadline_us = SMLM_RP2_RUN_DEADLINE_US;

/* The first is the one whose pull changes. */
#ifndef SMLM_RP2_LOOKS_PANEL
const uint32_t smlm_measure_looks_pads[SMLM_LOOKS_PADS] = {
	2, 3, 6, 7, 8, 9, 10, 11, 12, 13, 18, 20 };
#else
const uint32_t smlm_measure_looks_pads[SMLM_LOOKS_PADS] = {
	26, 14, 15, 16, 17, 18, 19, 20, 21, 22, 27, 28 };
#endif

const uint32_t smlm_measure_looks_tick_hz = SMLM_RP2_TICK_HZ;
const bool smlm_measure_looks_writes = true;

/* --------------------------------------------------------------- the unit's port */

/* The handlers of the port, around which the link puts those that measure. */
void	__real_smlm_rp2_shared_irq(void);
void	__wrap_smlm_rp2_shared_irq(void);
void	__real_smlm_rp2_input_irq(void);
void	__wrap_smlm_rp2_input_irq(void);

void
__wrap_smlm_rp2_shared_irq(void)
{
	const uint32_t began = smlm_measure_looks_timer_begins();

	__real_smlm_rp2_shared_irq();
	smlm_measure_looks_timer_ends(began);
}

void
__wrap_smlm_rp2_input_irq(void)
{
	const uint32_t began = smlm_measure_looks_report_begins();

	__real_smlm_rp2_input_irq();
	smlm_measure_looks_report_ends(began);
}

static void
looks_called(smlm_rp2_user_t *user, smlm_rp2_why_t why)
{
	(void)user;
	(void)why;
	smlm_looks_due(&smlm_measure_looks_unit);
	smlm_rp2_doorbell_ring();
}

static smlm_rp2_user_t alarm_user = { .call = looks_called };

void
smlm_input_changed(uint32_t pin)
{
	(void)pin;
	smlm_looks_reported(&smlm_measure_looks_unit);
}

static uint64_t
looks_clock(smlm_looks_t *looks)
{
	(void)looks;
	return (smlm_rp2_now_us());
}

static bool
looks_level(smlm_looks_t *looks, uint32_t pad)
{
	(void)looks;
	return (smlm_measure_looks_level(smlm_input_level(pad)));
}

static void
looks_ask(smlm_looks_t *looks, uint32_t pad, bool high)
{
	(void)looks;
	smlm_input_ask(pad, high);
}

static void
looks_forget(smlm_looks_t *looks, uint32_t pad)
{
	(void)looks;
	smlm_input_forget(pad);
}

static void
looks_alarm(smlm_looks_t *looks, uint64_t at)
{
	(void)looks;
	smlm_rp2_shared_alarm(&alarm_user, at);
}

static uint32_t
looks_lock(smlm_looks_t *looks)
{
	const uint32_t before = save_and_disable_interrupts();

	(void)looks;
	smlm_measure_looks_locked();
	return (before);
}

static void
looks_unlock(smlm_looks_t *looks, uint32_t before)
{
	(void)looks;
	smlm_measure_looks_unlocks();
	restore_interrupts(before);
}

static const smlm_looks_port_t looks_port = { .clock = looks_clock,
	.level = looks_level, .ask = looks_ask, .forget = looks_forget,
	.alarm = looks_alarm, .lock = looks_lock, .unlock = looks_unlock };

smlm_looks_t smlm_measure_looks_unit = { .port = &looks_port,
	.apart = SMLM_LOOKS_APART_US, .rest = SMLM_LOOKS_REST_US };

/* -------------------------------------------------------------- the board's parts */

static void
cycles_start(void)
{
	systick_hw->rvr = 0xffffff;
	systick_hw->cvr = 0;
	systick_hw->csr = 1u << 2 | 1u;	/* the processor's clock, and on */
}

/* The register counts down. */
uint32_t
smlm_measure_looks_cycles(void)
{
	return (0xffffff - systick_hw->cvr);
}

void
smlm_measure_looks_pull(bool up)
{
	hw_write_masked(&pads_bank0_hw->io[smlm_measure_looks_pads[0]],
	    up ? PADS_BANK0_GPIO0_PUE_BITS : PADS_BANK0_GPIO0_PDE_BITS,
	    PADS_BANK0_GPIO0_PUE_BITS | PADS_BANK0_GPIO0_PDE_BITS);
}

/* The probe: the third alarm, set again from each time that it was set to. */
enum { PROBE_US = 997 };
#define	PROBE	(1u << SMLM_RP2_ALARM_DEVICE)

static uint32_t probe_at, probes, probes_late, probe_latest;

void
smlm_rp2_device_irq(void)
{
	const uint32_t late = SMLM_CHIP_TIMER->timerawl - probe_at;

	SMLM_CHIP_TIMER->intr = PROBE;
	probe_at += PROBE_US;
	SMLM_CHIP_TIMER->alarm[SMLM_RP2_ALARM_DEVICE] = probe_at;
	probes++;
	probes_late += late;
	if (late > probe_latest)
		probe_latest = late;
}

static void
probe(bool on)
{
	const uint32_t line = SMLM_RP2_ALARM_LINE(SMLM_RP2_ALARM_DEVICE);

	if (!on) {
		smlm_core_line_off(line);
		hw_clear_bits(&SMLM_CHIP_TIMER->inte, PROBE);
		SMLM_CHIP_TIMER->armed = PROBE;
		SMLM_CHIP_TIMER->intr = PROBE;
		smlm_core_line_unpend(line);
		return;
	}
	probes = probes_late = probe_latest = 0;
	probe_at = SMLM_CHIP_TIMER->timerawl + PROBE_US;
	SMLM_CHIP_TIMER->intr = PROBE;
	SMLM_CHIP_TIMER->alarm[SMLM_RP2_ALARM_DEVICE] = probe_at;
	hw_set_bits(&SMLM_CHIP_TIMER->inte, PROBE);
	smlm_core_line_on(line);
}

enum { LINE_US = 2000 };
static uint64_t line_at;
static uint32_t written;

static void
write_lines(uint64_t now, bool busy)
{
	if (now - line_at < LINE_US)
		return;
	line_at = now;
	if (!busy)
		return;
	written++;
	smlm_rp2_run_out("a line of the busy console, of sixty characters in all......");
}

#ifdef SMLM_RP2_LOOKS_PANEL
SMLM_RP2350_OWN_PANEL(panel);
static const smlm_device_t panel_entry[] = {
	SMLM_HUB75_ENTRY(0, "HUB75", SMLM_PANEL_DARK, panel)
};
static smlm_hub75_place_t panel_place;

enum { FRAME_US = 33333, PANEL_LOOK_US = 100000, DIM = 0x100000 };
static uint64_t frame_at, panel_looked;
static uint32_t frames, frames_refused;
static bool panel_on, panel_stood;

/* An operation of the strip.  The stack bound knows what this one function calls. */
[[gnu::noinline]] static bool
call_strip(uint32_t operation, uint32_t first, uint32_t second)
{
	return (smlm_color_led_calls[operation](&panel_place, first, second, 0) == 0);
}

/* The next picture, one dim pixel, unless the last one is still on its way. */
static void
show_frame(void)
{
	static uint32_t pixel;

	if (!call_strip(SMLM_KINDS_OPERATION_ColorLed_strip_set, pixel, 0)) {
		frames_refused++;
		return;
	}
	pixel = (pixel + 1) % SMLM_HUB75_PIXELS;
	(void)call_strip(SMLM_KINDS_OPERATION_ColorLed_strip_set, pixel, DIM);
	(void)call_strip(SMLM_KINDS_OPERATION_ColorLed_strip_show, 0, 0);
	frames++;
}

static void
panel_begins(void)
{
	static const int64_t parameters[SMLM_KINDS_PARAMETERS_ColorLed_strip] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] =
		    SMLM_KINDS_WORD_ColorLed_strip_order_rbg,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = SMLM_HUB75_PIXELS };

	smlm_color_led_configure(panel_entry[0].state, NULL, &panel_place, parameters,
	    NULL, SMLM_KINDS_END_ColorLed_strip_off);
	show_frame();
}

/*
 * The times are asked for before the panel is on too, so that a pass costs the same.  A
 * list that stands has left a row lit, so the panel is then turned dark.
 */
static void
panel_beside(uint64_t now)
{
	if (now - frame_at >= FRAME_US) {
		frame_at = now;
		if (panel_on && !panel_stood)
			show_frame();
	}
	if (now - panel_looked < PANEL_LOOK_US)
		return;
	panel_looked = now;
	if (panel_on && !panel_stood && !smlm_hub75_look(&panel_panel)) {
		smlm_hub75_dark();
		panel_stood = true;
	}
}
#endif

/* ----------------------------------------------------------------- the stretches */

void
smlm_measure_looks_beside_begins(void)
{
#ifdef SMLM_RP2_LOOKS_PANEL
	panel_begins();
	panel_on = true;
#endif
}

void
smlm_measure_looks_beside(const smlm_measure_looks_stretch_t *stretch, uint64_t now)
{
	smlm_rp2_feed();
	write_lines(now, stretch->busy);
#ifdef SMLM_RP2_LOOKS_PANEL
	panel_beside(now);
#endif
}

void
smlm_measure_looks_stretch_begins(const smlm_measure_looks_stretch_t *stretch)
{
	written = 0;
#ifdef SMLM_RP2_LOOKS_PANEL
	frames = frames_refused = 0;
#endif
	if (stretch->probed)
		probe(true);
}

void
smlm_measure_looks_stretch_ends(const smlm_measure_looks_stretch_t *stretch)
{
	if (stretch->probed)
		probe(false);
}

void
smlm_measure_looks_stretch_says(const smlm_measure_looks_stretch_t *stretch)
{
	if (stretch->busy)
		smlm_measure_looks_say_value("lines written", written);
	if (stretch->probed) {
		smlm_measure_looks_say_value("probes", probes);
		smlm_measure_looks_say_value("probes late, ns, mean",
		    (uint32_t)((uint64_t)probes_late * 1000 / probes));
		smlm_measure_looks_say_value("probes late, us, most", probe_latest);
	}
#ifdef SMLM_RP2_LOOKS_PANEL
	smlm_measure_looks_say_value("pictures shown", frames);
	smlm_measure_looks_say_value("pictures not taken yet", frames_refused);
	smlm_measure_looks_say_value("the panel stood still", panel_stood);
#endif
}

void
smlm_measure_looks_say(const char *text)
{
	smlm_rp2_run_out(text);
}

void
smlm_measure_looks_say_value(const char *name, uint32_t value)
{
	char text[64];
	size_t at = 0;
	uint32_t place = 1000000000;

	while (*name != '\0' && at < 48)
		text[at++] = *name++;
	text[at++] = ':';
	text[at++] = ' ';
	while (place > 1 && value / place == 0)
		place /= 10;
	for (; place > 0; place /= 10)
		text[at++] = (char)('0' + value / place % 10);
	text[at] = '\0';
	smlm_rp2_run_out(text);
}

void
smlm_rp2_main(void)
{
	bool stood = false;
	bool looked;

	smlm_rp2_console_init();
	cycles_start();
	for (uint32_t i = 0; i < SMLM_LOOKS_PADS; i++)
		smlm_input_claim(smlm_measure_looks_pads[i],
		    SMLM_KINDS_WORD_Pin_input_pull_up);
	smlm_rp2_shared_join(&alarm_user);
	smlm_rp2_run_begin(SMLM_RP2_BUILD);
	smlm_measure_looks_say_value("cycles a microsecond", SYS_CLK_HZ / 1000000);
	looked = smlm_measure_looks_run();
#ifdef SMLM_RP2_LOOKS_PANEL
	stood = panel_stood;
	smlm_color_led_reset(&panel_place, SMLM_KINDS_END_ColorLed_strip_off);
	smlm_hub75_dark();
#endif
	smlm_rp2_run_end(looked && !stood ? SMLM_RUN_RESULT_PASSED :
	    SMLM_RUN_RESULT_FAILED, 0);
}
