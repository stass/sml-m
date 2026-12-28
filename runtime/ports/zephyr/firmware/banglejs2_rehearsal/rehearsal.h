/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the starts of a rehearsal tell each other: the first stage, which stands for the
 * loader of the Bangle.js 2's maker, and the firmware behind it.  It lies in RAM that
 * neither clears, which a reset leaves as it is and in which the Dongle's own loader
 * has nothing: that one's variables are at the bottom of RAM and its stack at the top.
 */

#ifndef SMLM_BANGLEJS2_REHEARSAL_H
#define	SMLM_BANGLEJS2_REHEARSAL_H

#include <stdint.h>

/* What the first stage leaves of the slow clock. */
typedef enum {
	/* Nothing has started it: the running watchdog alone keeps it on. */
	SMLM_CLOCK_BY_WATCHDOG = 0,
	SMLM_CLOCK_FROM_OSCILLATOR = 1,
	SMLM_CLOCK_FROM_CRYSTAL = 2,
} smlm_clock_left_t;

/* How a step ended, as the start after it found it. */
typedef struct {
	/* The step's letter, or 0. */
	uint32_t	step;
	/* The chip's reasons for the resets since, but those by the first stage. */
	uint32_t	reasons;
	/* How long it went without a feed, in milliseconds, as far as it could say. */
	uint32_t	waited_ms;
	/* One more than Zephyr's number of the fault that ended it, or 0. */
	uint32_t	fault;
	/* Whether the button was held at the first of those resets. */
	uint32_t	held;
	/* What the case counted in the step. */
	uint32_t	noted;
} smlm_rehearsal_end_t;

typedef struct {
	/* Whether the rest has been set: after a start by power it is any. */
	uint32_t		mark;
	/* The firmware that wrote it, a number of the file's own. */
	uint32_t		of;
	/* The step that the next start takes, by its letter, or 0. */
	uint32_t		step;
	/* What the first stage is to leave, a smlm_clock_left_t. */
	uint32_t		clock_left;
	/* The steps that were begun, and what is known of the one that runs. */
	uint32_t		begun;
	smlm_rehearsal_end_t	running;
	smlm_rehearsal_end_t	ended;
	/* The first stage's: whether it made the last reset, and what it saw. */
	uint32_t		own_reset;
	/* The slow clock's registers as the firmware is entered. */
	uint32_t		clock_status;
	uint32_t		clock_source;
	uint32_t		clock_asked;
	/*
	 * The first stage's, for a firmware that nobody is near: the starts since a loaded
	 * program ran in one, and those by the watchdog's reset.
	 */
	uint32_t		starts;
	uint32_t		watchdog_resets;
	/* The register that has the instruction cache on. */
	uint32_t		cache;
} smlm_rehearsal_t;

#define	SMLM_REHEARSAL_MARK	0x7C15B30Fu
/* Where a file has its number, which its maker derives from the rest of it. */
#define	SMLM_REHEARSAL_FILE	(*(const volatile uint32_t *)0x1FFC)
/*
 * Above the RAM that the devicetree gives the firmware, and in the watch's own firmware
 * above the slot of its programs.
 */
#ifdef SMLM_BANGLEJS2_ON_DONGLE
#define	SMLM_REHEARSAL		((volatile smlm_rehearsal_t *)0x2003C000)
#else
#define	SMLM_REHEARSAL		((volatile smlm_rehearsal_t *)0x20030000)
#endif

/* The processor's cycles in a millisecond, by which a hang is timed. */
enum { SMLM_REHEARSAL_CYCLES_PER_MS = 64000 };

/*
 * A reset by the pin, after which the Dongle's own loader stays for a file.  The board
 * joins this pad to the pin.
 */
enum { SMLM_REHEARSAL_RESET_PAD = 19 };

static inline void
smlm_rehearsal_open_loader(void)
{
	NRF_P0->OUTCLR = 1u << SMLM_REHEARSAL_RESET_PAD;
	NRF_P0->PIN_CNF[SMLM_REHEARSAL_RESET_PAD] =
	    GPIO_PIN_CNF_DIR_Output << GPIO_PIN_CNF_DIR_Pos |
	    GPIO_PIN_CNF_INPUT_Disconnect << GPIO_PIN_CNF_INPUT_Pos;
}

#endif /* !SMLM_BANGLEJS2_REHEARSAL_H */
