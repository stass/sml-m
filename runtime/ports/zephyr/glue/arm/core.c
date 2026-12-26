/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* An Arm Cortex-M core's floating-point modes and its record of a fault. */

#include <zephyr/kernel.h>

#include "zephyr_core.h"

/* Rounding, flushing to zero, the default NaN and the other half precision. */
#define	SMLM_ZEPHYR_FPSCR_MODES	(0x1fu << 22)

/*
 * The status bits of a stacking that failed, in which case the frame's words
 * were never written: a memory or bus fault while stacking, or the overrun of
 * a stack's limit.
 */
#define	SMLM_ZEPHYR_STACKING_FAILED	(1u << 4 | 1u << 12 | 1u << 20)

/* An address register's bytes mean something only while its bit is set. */
#define	SMLM_ZEPHYR_MMFAR_VALID		(1u << 7)
#define	SMLM_ZEPHYR_BFAR_VALID		(1u << 15)

void
smlm_zephyr_float_modes(void)
{
	__builtin_arm_set_fpscr(__builtin_arm_get_fpscr() &
	    ~SMLM_ZEPHYR_FPSCR_MODES);
}

/*
 * The kernel hands its hook no exception number and no security fault status.
 * It takes a snapshot of the fault status for an exception of the core alone,
 * which sets a bit of it; for an error that code raised the words are zero, and
 * there is no status to give.
 */
void
smlm_zephyr_fault_read(smlm_zephyr_fault_t *fault, const struct arch_esf *esf)
{
	uint32_t cfsr = esf == NULL ? 0 : esf->extra_info.cfsr;
	uint32_t hfsr = esf == NULL ? 0 : esf->extra_info.hfsr;

	smlm_zephyr_fault_missing(fault, "fault exception");
	smlm_zephyr_fault_missing(fault, "fault sfsr");
	if ((cfsr | hfsr) != 0) {
		smlm_zephyr_fault_word(fault, "fault cfsr", cfsr);
		smlm_zephyr_fault_word(fault, "fault hfsr", hfsr);
		if ((cfsr & SMLM_ZEPHYR_MMFAR_VALID) != 0)
			smlm_zephyr_fault_word(fault, "fault mmfar",
			    esf->extra_info.mmfar);
		if ((cfsr & SMLM_ZEPHYR_BFAR_VALID) != 0)
			smlm_zephyr_fault_word(fault, "fault bfar",
			    esf->extra_info.bfar);
	} else {
		smlm_zephyr_fault_missing(fault, "fault status");
	}
	if (esf != NULL && (cfsr & SMLM_ZEPHYR_STACKING_FAILED) == 0) {
		smlm_zephyr_fault_word(fault, "fault pc", esf->basic.pc);
		smlm_zephyr_fault_word(fault, "fault lr", esf->basic.lr);
		smlm_zephyr_fault_word(fault, "fault xpsr", esf->basic.xpsr);
	} else {
		smlm_zephyr_fault_missing(fault, "fault frame");
	}
}
