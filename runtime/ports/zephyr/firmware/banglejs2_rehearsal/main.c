/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The firmware of a rehearsal: a loop that feeds the watchdog, says a line on the USB
 * console each second and takes from it a "!" and a letter, a step of the case, which the
 * next start begins.  LD1 is lit while the loop runs.
 *
 * A line: the case, whether it has its seed, the file's number, the steps that were begun, the one that
 * this start takes, how the last one ended, and the slow clock as the first stage left
 * it.
 */

#include <stdbool.h>

#include <zephyr/fatal.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <mdk/nrf.h>

#include "banglejs2.h"
#include "cases.h"
#include "smlm_zephyr_ready.h"

enum {
	/* The numbers of files: a line never says the end of another file's step. */
	OWN_NUMBER = 1 + IS_ENABLED(CONFIG_REHEARSAL_SEED) +
	    2 * IS_ENABLED(CONFIG_REHEARSAL_BUTTON) +
	    4 * IS_ENABLED(CONFIG_REHEARSAL_FLASH) +
	    6 * IS_ENABLED(CONFIG_REHEARSAL_CLOCK),
	TURN_MS = 50,
	LINE_MS = 1000,
	LINE_BYTES = 256,
	OWN_BYTES = 80,
	LAMP = 6,	/* LD1, of port 0, which a low pad lights */
	RESET_PAD = 19,	/* low, it presses the reset button */
	OUTPUT = GPIO_PIN_CNF_DIR_Output << GPIO_PIN_CNF_DIR_Pos |
	    GPIO_PIN_CNF_INPUT_Disconnect << GPIO_PIN_CNF_INPUT_Pos,
};

/* The step of this start, and the letter that arrived for the next. */
static uint32_t		step;
static atomic_t		asked;

static K_SEM_DEFINE(bell, 0, 1);

/* ---- what the console calls ---- */

void
smlm_zephyr_doorbell_ring(void)
{
	k_sem_give(&bell);
}

void
smlm_zephyr_usb_received(const uint8_t *bytes, size_t count)
{
	/*
	 * A computer echoes what it is told until its port is set up; no line of
	 * the firmware's has the mark.
	 */
	static bool marked;
	size_t i;

	for (i = 0; i < count; i++) {
		if (marked && bytes[i] >= 'a' && bytes[i] <= 'z')
			(void)atomic_set(&asked, bytes[i]);
		marked = bytes[i] == '!';
	}
	k_sem_give(&bell);
}

/* A reset by the pin, after which the Dongle's own loader stays for a file. */
void
smlm_zephyr_open_loader(void)
{
	SMLM_REHEARSAL->clock_left = SMLM_CLOCK_BY_WATCHDOG;
	__DSB();
	NRF_P0->OUTCLR = 1u << RESET_PAD;
	NRF_P0->PIN_CNF[RESET_PAD] = OUTPUT;
}

/* ---- the steps ---- */

/* Before anything of Zephyr's: what the last step came to, and which one is next. */
static int
take_step(void)
{
	volatile smlm_rehearsal_t *const shared = SMLM_REHEARSAL;

	if (shared->of != OWN_NUMBER) {
		shared->of = OWN_NUMBER;
		shared->step = 0;
		shared->begun = 0;
		shared->running = (smlm_rehearsal_end_t){ 0 };
		shared->ended = (smlm_rehearsal_end_t){ 0 };
	}
	if (shared->running.step != 0)
		shared->ended = shared->running;
	step = shared->step;
	shared->step = 0;
	shared->running = (smlm_rehearsal_end_t){ .step = step };
	if (step != 0)
		shared->begun++;
	return (0);
}

SYS_INIT(take_step, EARLY, 0);

uint32_t
smlm_rehearsal_step(void)
{
	return (step);
}

_Noreturn void
smlm_rehearsal_hang(void)
{
	uint32_t ms;

	do {
		ms = DWT->CYCCNT / SMLM_REHEARSAL_CYCLES_PER_MS;
		SMLM_REHEARSAL->running.waited_ms = ms;
	} while (ms < SMLM_REHEARSAL_MOST_MS);
	smlm_rehearsal_end();
}

_Noreturn void
smlm_rehearsal_end(void)
{
	__DSB();
	NVIC_SystemReset();
}

/* A fault goes no further, as in every firmware of the watch; its number is kept. */
void
k_sys_fatal_error_handler(unsigned int reason, const struct arch_esf *esf)
{
	ARG_UNUSED(esf);
	SMLM_REHEARSAL->running.fault = reason + 1;
	__disable_irq();
	/* Flash may be open to writes, which a reset ends. */
	if (IS_ENABLED(CONFIG_REHEARSAL_FLASH))
		smlm_rehearsal_end();
	smlm_rehearsal_hang();
}

/* ---- the loop ---- */

/* By the kind that a case asks for: a bus fault is what closed flash answers. */
static const char *
fault_name(uint32_t fault)
{
	if (fault == 0)
		return ("none");
	if (fault > K_ERR_ARM_BUS_GENERIC &&
	    fault <= K_ERR_ARM_BUS_FP_LAZY_STATE_PRESERVATION + 1)
		return ("bus");
	return ("other");
}

static void
say(void)
{
	static char line[LINE_BYTES];
	const volatile smlm_rehearsal_t *const shared = SMLM_REHEARSAL;
	const uint32_t opening = smlm_zephyr_usb_opening();
	char own[OWN_BYTES];
	int bytes;

	if (opening == 0)
		return;
	smlm_case_say(own, sizeof(own));
	bytes = snprintk(line, sizeof(line), "rehearsal case=%s seed=%d file=%x begun=%u "
	    "now=%c ended=%c reasons=%x waited=%u fault=%s held=%u noted=%u "
	    "status=%x source=%x asked=%x%s\r\n", smlm_case_name,
	    IS_ENABLED(CONFIG_REHEARSAL_SEED), SMLM_REHEARSAL_FILE, shared->begun,
	    step != 0 ? (int)step : '-',
	    shared->ended.step != 0 ? (int)shared->ended.step : '-',
	    shared->ended.reasons, shared->ended.waited_ms,
	    fault_name(shared->ended.fault),
	    shared->ended.held, shared->ended.noted, shared->clock_status,
	    shared->clock_source, shared->clock_asked, own);
	(void)smlm_zephyr_usb_offer(opening, (const uint8_t *)line,
	    MIN((size_t)bytes, sizeof(line) - 1));
}

static void
begin_at_next_start(uint32_t letter)
{
	volatile smlm_rehearsal_t *const shared = SMLM_REHEARSAL;

	/* The start that takes the letter is not the end of this one's step. */
	shared->running.step = 0;
	shared->step = letter;
	shared->clock_left = smlm_case_clock(letter);
	smlm_rehearsal_end();
}

int
main(void)
{
	int64_t said = 0;
	bool begun = false;
	uint32_t letter;

	smlm_zephyr_usb_start();
	NRF_P0->OUTCLR = 1u << LAMP;
	NRF_P0->PIN_CNF[LAMP] = OUTPUT;
	for (;;) {
		smlm_banglejs2_feed();
		if (step != 0 && !begun) {
			begun = true;
			DWT->CYCCNT = 0;
			smlm_case_begin(step);
		}
		smlm_case_turn(step);
		if (k_uptime_get() - said >= LINE_MS) {
			said = k_uptime_get();
			say();
		}
		letter = (uint32_t)atomic_set(&asked, 0);
		if (letter != 0)
			begin_at_next_start(letter);
		(void)k_sem_take(&bell, K_MSEC(TURN_MS));
	}
}
