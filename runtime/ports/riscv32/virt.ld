/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The firmware's memory, all of it in the machine's RAM: code, constants and the
 * load image of initialized data at the start, where the machine enters it; then
 * a closed range (startup.c); then the stack, lowest of what is written, so that
 * what overruns it meets the closed range; and data and the arenas above.
 */

MEMORY
{
	CODE (rx) : ORIGIN = 0x80000000, LENGTH = 8M
	GUARD (r) : ORIGIN = 0x80800000, LENGTH = 1M
	DATA (rw) : ORIGIN = 0x80900000, LENGTH = 8M
}

SMLM_VIRT_STACK_BYTES = 16K;
SMLM_VIRT_TRAP_STACK_BYTES = 1K;
SMLM_VIRT_FAST_BYTES = 512K;

smlm_virt_guard_start = ORIGIN(GUARD);
smlm_virt_guard_end = ORIGIN(GUARD) + LENGTH(GUARD);
ASSERT((LENGTH(GUARD) & (LENGTH(GUARD) - 1)) == 0 && LENGTH(GUARD) >= 32 &&
    ORIGIN(GUARD) % LENGTH(GUARD) == 0,
    "the closed range is no region of the protection unit")

ENTRY(smlm_virt_reset)

SECTIONS
{
	.text : {
		KEEP(*(.text.smlm_virt_reset))
		KEEP(*(.text.smlm_virt_vector))
		*(.text .text.*)
	} > CODE
	.rodata : {
		*(.rodata .rodata.* .srodata .srodata.*)
	} > CODE

	/* The runtime keeps no mutable static state. */
	.smlm_runtime_writable (NOLOAD) : {
		*libsmlmicro*.a:*(.data .data.* .sdata .sdata.* .bss .bss.* .sbss .sbss.* COMMON .tdata .tdata.* .tbss .tbss.* .noinit .noinit.*)
	} > CODE
	ASSERT(SIZEOF(.smlm_runtime_writable) == 0,
	    "the runtime archive holds writable static data")

	.stack (NOLOAD) : ALIGN(16) {
		smlm_virt_stack_limit = .;
		. += SMLM_VIRT_STACK_BYTES;
		smlm_virt_stack_top = .;
		. += SMLM_VIRT_TRAP_STACK_BYTES;
		smlm_virt_trap_stack_top = .;
	} > DATA
	ASSERT(smlm_virt_stack_limit == ORIGIN(GUARD) + LENGTH(GUARD),
	    "the stack does not end at the closed range")
	.data : ALIGN(4) {
		smlm_virt_data_start = .;
		*(.data .data.* .sdata .sdata.*)
		. = ALIGN(4);
		smlm_virt_data_end = .;
	} > DATA AT > CODE
	smlm_virt_data_load = LOADADDR(.data);
	.bss (NOLOAD) : ALIGN(4) {
		smlm_virt_bss_start = .;
		*(.bss .bss.* .sbss .sbss.* COMMON)
		. = ALIGN(4);
		smlm_virt_bss_end = .;
	} > DATA
	.fast (NOLOAD) : ALIGN(8) {
		smlm_virt_fast_start = .;
		. += SMLM_VIRT_FAST_BYTES;
		smlm_virt_fast_end = .;
	} > DATA
	.normal (NOLOAD) : ALIGN(8) {
		smlm_virt_normal_start = .;
		. = ORIGIN(DATA) + LENGTH(DATA);
		smlm_virt_normal_end = .;
	} > DATA
}
