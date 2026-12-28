/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * The static storage of the tests of the panel's block (test_hub75_block.c) and of
 * the strips' generators (test_strip_block.c) on QEMU's mps2-an505 machine: the
 * machine's second SSRAM, at its Secure alias, since the two frames of a panel are
 * larger than the SRAM.  The machine's loader fills it, so all of it is in the file.
 * Linked before the sections of the qualification's firmware, which admit none.
 */

MEMORY
{
	SSRAM (rw) : ORIGIN = 0x38000000, LENGTH = 2M
}

SECTIONS
{
	.storage : {
		*(.data .data.* .bss .bss.* COMMON)
		BYTE(0)
	} > SSRAM
}
