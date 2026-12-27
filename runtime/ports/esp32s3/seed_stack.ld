/* SPDX-License-Identifier: BSD-2-Clause */

/* The seeds' firmware: the words that its code loads, far before the code. */
ENTRY(engine_thread)
SECTIONS {
	.text 0x42000000 : {
		*(.literal*)
		. = . + 0x30000;
		*(.text*)
	}
	.data 0x3fc90000 : { *(.data*) }
	.bss : { *(.bss*) }
	.stack_sizes 0 : { *(.stack_sizes) }
}
