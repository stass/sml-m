/* SPDX-License-Identifier: BSD-2-Clause */

ENTRY(smlm_vectors)

/*
 * The page behind the Dongle's boot record, but for the file's number at its end, and
 * RAM below what two starts share.
 */
MEMORY
{
	FIRST_STAGE (rx) : ORIGIN = 0x1000, LENGTH = 4K - 4
	RAM (rw) : ORIGIN = 0x20000000, LENGTH = 192K
}

/* Where the firmware lies elsewhere, the link is given both. */
smlm_stack_top = DEFINED(smlm_other_stack) ? smlm_other_stack : ORIGIN(RAM) + LENGTH(RAM);
smlm_firmware = DEFINED(smlm_other_firmware) ? smlm_other_firmware : 0x2000;

SECTIONS
{
	.vectors : { KEEP(*(.vectors)) } > FIRST_STAGE
	.text : {
		*(.text .text.*)
		*(.rodata .rodata.*)
	} > FIRST_STAGE
	.data : { *(.data .data.*) } > RAM
	.bss : { *(.bss .bss.* COMMON) } > RAM
}

ASSERT(smlm_vectors == ORIGIN(FIRST_STAGE), "the vectors are not at the start")
ASSERT(SIZEOF(.data) == 0 && SIZEOF(.bss) == 0, "the first stage has static storage")
