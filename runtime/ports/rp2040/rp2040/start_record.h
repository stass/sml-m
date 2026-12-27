/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a start leaves for the firmware, and here on the RP2040 for the host too:
 * the watchdog's reason register, which every chip of the port keeps, and the
 * witness, which this chip alone has.
 */

#ifndef SMLM_CHIP_START_RECORD_H
#define SMLM_CHIP_START_RECORD_H

#include <stdint.h>

#include "rp2040.h"

/*
 * The witness: a record in the last 4 KB bank but one of SRAM, which no
 * reset clears and the boot ROM's USB loader leaves alone (it uses the bank
 * above it and the USB controller's memory).  The host clears it through
 * picotool before a run and reads it back from BOOTSEL after: it is the
 * observation a test firmware leaves where it has no console.  Startup
 * writes the bootsel fields when the watchdog rule sends the board to
 * BOOTSEL, and at each start that reaches phase 3 the start count, the
 * reason register and the watchdog's count as phase 3 began, out of the
 * longest timeout that phase 1 loaded (the counter falls by two per tick,
 * erratum RP2040-E1); the firmware writes the rest.
 */
typedef struct {
	uint32_t magic;		/* SMLM_RP2040_WITNESS_MAGIC once written */
	uint32_t boots;		/* starts of the firmware since the clear */
	uint32_t reason;	/* the watchdog's reason register at the last start */
	uint32_t progress;	/* the firmware's last progress mark */
	uint32_t progress_us;	/* the timer when it was written */
	uint32_t bootsel_magic;	/* SMLM_RP2040_WITNESS_BOOTSEL when sent there */
	uint32_t bootsel_reason; /* the reason register that the rule read */
	uint32_t value;		/* a firmware's own result, such as a probe's */
	uint32_t early_left;	/* the watchdog's count when phase 3 began */
	uint32_t detail;	/* a second word of the firmware's result */
} smlm_rp2040_witness_t;

#define SMLM_RP2040_WITNESS_MAGIC	0x534d5701u	/* "SMW", 1 */
#define SMLM_RP2040_WITNESS_BOOTSEL	0x534d5742u	/* "SMWB" */

/* The witness, which startup defines and the linker script places. */
extern volatile smlm_rp2040_witness_t smlm_rp2040_witness;

/* The reason register as the last start found it. */
static inline uint32_t
smlm_chip_reset_reason(void)
{
	return (smlm_rp2040_witness.reason);
}

/* Records a start that the watchdog rule sends to the loader. */
[[gnu::always_inline]] static inline void
smlm_chip_record_loader(uint32_t reason)
{
	smlm_rp2040_witness.bootsel_reason = reason;
	smlm_rp2040_witness.bootsel_magic = SMLM_RP2040_WITNESS_BOOTSEL;
}

/*
 * Records a start that goes on, in the witness, which the host cleared before the
 * run, with the watchdog's count that phases 1 and 2 left.
 */
static inline void
smlm_chip_record_start(uint32_t reason, uint32_t early_left)
{
	if (smlm_rp2040_witness.magic != SMLM_RP2040_WITNESS_MAGIC) {
		smlm_rp2040_witness.boots = 0;
		smlm_rp2040_witness.progress = 0;
		smlm_rp2040_witness.progress_us = 0;
		smlm_rp2040_witness.value = 0;
		smlm_rp2040_witness.detail = 0;
		smlm_rp2040_witness.magic = SMLM_RP2040_WITNESS_MAGIC;
	}
	smlm_rp2040_witness.boots++;
	smlm_rp2040_witness.reason = reason;
	smlm_rp2040_witness.early_left = early_left;
}

/* Records a firmware's own result. */
static inline void
smlm_chip_record_value(uint32_t value)
{
	smlm_rp2040_witness.value = value;
}

/* Records a firmware's progress mark, with the timer's reading after it. */
static inline void
smlm_chip_record_progress(uint32_t mark)
{
	smlm_rp2040_witness.progress = mark;
	smlm_rp2040_witness.progress_us = (uint32_t)smlm_rp2040_now_us();
}

#endif
