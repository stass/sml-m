/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The first stage of a rehearsal on an nRF52840 Dongle, for the loader of the Bangle.js
 * 2's maker: at each start it starts the watchdog as that loader does, resets the chip
 * by software once, which leaves the watchdog counting, and enters the firmware behind
 * its own page as the loader does.  It leaves the slow clock in one of three states.
 *
 * The clock's source is written only while the clock is at rest, as the chip demands.  A
 * running watchdog keeps the clock on, so the crystal is started before the watchdog,
 * with no reset behind; and a start that finds the watchdog running already waits for
 * its reset first.
 *
 * SMLM_BANGLEJS2_ON_DONGLE is the first stage of the watch's own firmware, on a Dongle that
 * nobody is near.  It counts the starts, and too many in which no loaded program ran
 * end in the Dongle's own loader, whatever they ended by.
 */

#include <stdbool.h>
#include <stdint.h>

#include <mdk/nrf.h>

#include "banglejs2.h"
#ifdef SMLM_BANGLEJS2_ON_DONGLE
#include "../banglejs2_dongle/on_dongle.h"
#endif
#include "rehearsal.h"

typedef void (*smlm_vector_t)(void);

typedef struct smlm_vectors smlm_vectors_t;

/* As the core and the chip have them. */
enum { SMLM_VECTORS = 14 + 48 };
struct smlm_vectors {
	uint32_t	*stack_top;
	smlm_vector_t	 start;
	smlm_vector_t	 others[SMLM_VECTORS];
};

enum {
	WATCHDOG_TICKS = SMLM_BANGLEJS2_WATCHDOG_MS / 1000 * 32768,
	/* More than the crystal takes, which is a quarter of a second. */
	CRYSTAL_TURNS = 2000000,
	/* Some microseconds, in which the pull-up lifts a released button's pad. */
	PULL_TURNS = 1000,
	BUTTON_INPUT = GPIO_PIN_CNF_DIR_Input << GPIO_PIN_CNF_DIR_Pos |
	    GPIO_PIN_CNF_INPUT_Connect << GPIO_PIN_CNF_INPUT_Pos |
	    GPIO_PIN_CNF_PULL_Pullup << GPIO_PIN_CNF_PULL_Pos,
	RESET_VALUE = GPIO_PIN_CNF_INPUT_Disconnect << GPIO_PIN_CNF_INPUT_Pos,
};

/* The linker script's. */
extern uint32_t smlm_stack_top[];
extern const smlm_vectors_t smlm_firmware;

extern const smlm_vectors_t smlm_vectors;

_Noreturn static void	start(void);
_Noreturn static void	fault(void);
static void		clear_shared(void);
static uint32_t		take_reasons(void);
#ifdef SMLM_BANGLEJS2_ON_DONGLE
static void		count_start(bool recorded, uint32_t reasons);
static void		note_cache(void);
#endif
static bool		is_button_held(void);
static void		start_clock(uint32_t source);
static void		start_watchdog(void);
_Noreturn static void	enter_firmware(void);

__attribute__((section(".vectors"), used))
const smlm_vectors_t smlm_vectors = {
	.stack_top = smlm_stack_top,
	.start = start,
	.others = { [0 ... SMLM_VECTORS - 1] = fault },
};

_Noreturn static void
start(void)
{
	volatile smlm_rehearsal_t *const shared = SMLM_REHEARSAL;
	const bool counts = NRF_WDT->RUNSTATUS == WDT_RUNSTATUS_RUNSTATUS_Running;
	const bool recorded = shared->mark == SMLM_REHEARSAL_MARK;
	const bool own = recorded && shared->own_reset != 0;
	uint32_t reasons;

	SCB->VTOR = (uint32_t)&smlm_vectors;
	__DSB();
	if (!recorded)
		clear_shared();
	reasons = take_reasons();
#ifdef SMLM_BANGLEJS2_ON_DONGLE
	if (!own)
		count_start(recorded, reasons);
	note_cache();
#else
	(void)own;
	(void)reasons;
#endif
	if (shared->clock_left == SMLM_CLOCK_FROM_CRYSTAL) {
		while (counts)
			__WFE();
		start_clock(CLOCK_LFCLKSRC_SRC_Xtal);
	}
	start_watchdog();
	if (!counts && shared->clock_left != SMLM_CLOCK_FROM_CRYSTAL) {
		shared->own_reset = 1;
		__DSB();
		NVIC_SystemReset();
	}
	if (shared->clock_left == SMLM_CLOCK_FROM_OSCILLATOR)
		start_clock(CLOCK_LFCLKSRC_SRC_RC);
	shared->clock_status = NRF_CLOCK->LFCLKSTAT;
	shared->clock_source = NRF_CLOCK->LFCLKSRC;
	shared->clock_asked = NRF_CLOCK->LFCLKRUN;
	enter_firmware();
}

/* After a start by power RAM is any.  The record is words alone. */
static void
clear_shared(void)
{
	volatile uint32_t *const words = (volatile uint32_t *)SMLM_REHEARSAL;
	uint32_t word;

	for (word = 0; word < sizeof(smlm_rehearsal_t) / sizeof(uint32_t); word++)
		words[word] = 0;
	SMLM_REHEARSAL->mark = SMLM_REHEARSAL_MARK;
}

/* The chip adds each reset's reason to those that nobody cleared. */
static uint32_t
take_reasons(void)
{
	volatile smlm_rehearsal_t *const shared = SMLM_REHEARSAL;
	const uint32_t reasons = NRF_POWER->RESETREAS;

	NRF_POWER->RESETREAS = reasons;
	if (shared->own_reset != 0) {
		shared->own_reset = 0;
		return (reasons);
	}
	if ((reasons & POWER_RESETREAS_DOG_Msk) != 0)
		shared->watchdog_resets++;
	if (shared->running.reasons == 0)
		shared->running.held = is_button_held();
	shared->running.reasons |= reasons;
	return (reasons);
}

#ifdef SMLM_BANGLEJS2_ON_DONGLE
/*
 * Counts a start; the firmware counts from nothing again once a loaded program has run.  A
 * start by power has no record, and the first stage's own reset behind it finds one.  One
 * that comes without a record under the running watchdog, or by its reset, says that what
 * runs here does not leave the record alone, so nothing would ever be counted.
 */
static void
count_start(bool recorded, uint32_t reasons)
{
	volatile smlm_rehearsal_t *const shared = SMLM_REHEARSAL;
	const bool lost = !recorded &&
	    (NRF_WDT->RUNSTATUS == WDT_RUNSTATUS_RUNSTATUS_Running ||
	    (reasons & POWER_RESETREAS_DOG_Msk) != 0);

	shared->starts++;
	if (shared->starts <= SMLM_ON_DONGLE_STARTS && !lost)
		return;
	shared->starts = 0;
	/* Should the pad not reset the board, the watchdog does. */
	start_watchdog();
	for (;;)
		smlm_rehearsal_open_loader();
}

/*
 * Whether the Dongle's loader left the instruction cache on, which no code of the watch's
 * switches.  The check of the linked file admits this one reading, by the function's name.
 */
__attribute__((noinline)) static void
note_cache(void)
{
	SMLM_REHEARSAL->cache = NRF_NVMC->ICACHECNF;
}
#endif

/* Leaves the pad as a reset does, for the firmware's first code to set. */
static bool
is_button_held(void)
{
	NRF_GPIO_Type *const port = SMLM_BANGLEJS2_BUTTON_PORT;
	uint32_t turn;
	bool high;

	port->PIN_CNF[SMLM_BANGLEJS2_BUTTON] = BUTTON_INPUT;
	for (turn = 0; turn < PULL_TURNS; turn++)
		__NOP();
	high = (port->IN >> SMLM_BANGLEJS2_BUTTON & 1u) != 0;
	port->PIN_CNF[SMLM_BANGLEJS2_BUTTON] = RESET_VALUE;
	return (!high);
}

/* A crystal that does not start is not waited for: the record shows it. */
static void
start_clock(uint32_t source)
{
	const uint32_t wanted = CLOCK_LFCLKSTAT_STATE_Msk |
	    source << CLOCK_LFCLKSTAT_SRC_Pos;
	uint32_t turn;

	/* The oscillator is the source that a reset leaves. */
	if (source != CLOCK_LFCLKSRC_SRC_RC)
		NRF_CLOCK->LFCLKSRC = source;
	NRF_CLOCK->EVENTS_LFCLKSTARTED = 0;
	NRF_CLOCK->TASKS_LFCLKSTART = 1;
	for (turn = 0; turn < CRYSTAL_TURNS; turn++) {
		if (NRF_CLOCK->EVENTS_LFCLKSTARTED != 0 &&
		    NRF_CLOCK->LFCLKSTAT == wanted)
			break;
	}
	NRF_CLOCK->EVENTS_LFCLKSTARTED = 0;
}

/* What the maker's loader writes, at every start; a running watchdog keeps the first. */
static void
start_watchdog(void)
{
	NRF_WDT->CONFIG = WDT_CONFIG_HALT_Pause << WDT_CONFIG_HALT_Pos |
	    WDT_CONFIG_SLEEP_Run << WDT_CONFIG_SLEEP_Pos;
	NRF_WDT->CRV = WATCHDOG_TICKS;
	NRF_WDT->RREN |= WDT_RREN_RR0_Msk;
	NRF_WDT->TASKS_START = 1;
	NRF_WDT->RR[0] = WDT_RR_RR_Reload;
	/* The counter by which the firmware times a hang begins with it. */
	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CYCCNT = 0;
	DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

/* As the loader does: on the firmware's own stack, with every interrupt disabled. */
_Noreturn static void
enter_firmware(void)
{
	NVIC->ICER[0] = UINT32_MAX;
	NVIC->ICER[1] = UINT32_MAX;
	NVIC->ICPR[0] = UINT32_MAX;
	NVIC->ICPR[1] = UINT32_MAX;
	__asm__ volatile ("msr msp, %0\n\tbx %1" : :
	    "r" (smlm_firmware.stack_top), "r" (smlm_firmware.start));
	__builtin_unreachable();
}

_Noreturn static void
fault(void)
{
	NVIC_SystemReset();
}
