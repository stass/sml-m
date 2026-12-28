/* SPDX-License-Identifier: BSD-2-Clause */

/*
 * The identity line, before all other data that the chip's ROM copies to RAM.  The boot
 * image's segments are in the order of their addresses, and that data is the first.
 */
SECTIONS
{
	.smlm_identity :
	{
		KEEP(*(.smlm_identity))
		. = ALIGN(16);
	} > dram0_0_seg AT > FLASH
}
INSERT BEFORE .dram0.data;
