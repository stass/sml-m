/* SPDX-License-Identifier: BSD-2-Clause */

ENTRY(smlm_vectors)

MEMORY
{
	FIRMWARE (rx) : ORIGIN = 0x26000, LENGTH = 232K
	RAM (rw) : ORIGIN = 0x20000000, LENGTH = 256K
}

smlm_stack_top = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
	.vectors : { KEEP(*(.vectors)) } > FIRMWARE
	.text : {
		*(.text .text.*)
		*(.rodata .rodata.*)
	} > FIRMWARE
	.data : { *(.data .data.*) } > RAM
	.bss : { *(.bss .bss.* COMMON) } > RAM
}

ASSERT(smlm_vectors == ORIGIN(FIRMWARE), "the vectors are not at the start")
ASSERT(SIZEOF(.data) == 0 && SIZEOF(.bss) == 0, "the program has static storage")
