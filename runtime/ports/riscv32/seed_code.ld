/* SPDX-License-Identifier: BSD-2-Clause */

/* The seeds' firmware: the code that runs once far from the rest, as flash is. */
MEMORY
{
	FLASH (rx) : ORIGIN = 0x10000000, LENGTH = 64K
	RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}
SECTIONS {
	.once : { *(.once.*) } > FLASH
	.text : { *(.vectors) *(.boot.*) *(.text .text.*) } > RAM
	.data : { *(.data) } > RAM
	.stack (NOLOAD) : ALIGN(16) {
		stack_limit = .;
		. += 8K;
		stack_top = .;
		. += 1K;
		trap_stack_top = .;
	} > RAM
	.stack_sizes 0 : { *(.stack_sizes) }
}
