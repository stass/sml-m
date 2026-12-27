/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The memory of the start's figures (start_figures.c) on QEMU's mps3-an547
 * machine: its internal SRAM, which no board's firmware is linked to.  Writable
 * data has no place, and the stack takes the end.
 */

ENTRY(smlm_figures_reset)

MEMORY {
	SRAM (rwx) : ORIGIN = 0x21000000, LENGTH = 64K
}

SECTIONS {
	.text : {
		*(.text .text.*)
		*(.rodata .rodata.*)
	} >SRAM
	.writable (NOLOAD) : {
		*(.data .data.* .bss .bss.* COMMON)
	} >SRAM
	ASSERT(SIZEOF(.writable) == 0, "the start's figures have writable data")
	smlm_figures_stack_top = ORIGIN(SRAM) + LENGTH(SRAM);
	/DISCARD/ : {
		*(.ARM.exidx*)
	}
}
