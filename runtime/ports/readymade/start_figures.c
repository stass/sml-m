/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a ready-made firmware's own start finds that it has for a program: its
 * smlm_ready_config() run on QEMU's mps3-an547 machine, whose memory lies where the
 * chips of the Cortex-M boards have their flash and their SRAM.  The linked firmware is
 * loaded as it is, this file is linked to its symbols and entered in its place, and
 * nothing else of it runs.  It writes "left BYTES", or "left nothing", over
 * semihosting.  memory_figures.rb links and runs it and gives the symbols below.
 */

#include "semihost.h"
#include "smlm_kinds.h"
#include "start.h"

/* Symbols of the link, of which the address is what they state. */
extern const smlm_board_t	smlm_figures_board;
extern char			smlm_figures_arena_bytes[];
/*
 * The bytes of the firmware's code and data that its startup copies from flash,
 * where they lie there and where they run; none on a chip that runs all its code
 * from flash.
 */
extern const char		smlm_figures_copy_from[];
extern char			smlm_figures_copy_to[];
extern char			smlm_figures_copy_bytes[];

[[noreturn]] void		smlm_figures_reset(void);
[[noreturn, gnu::used]] static void run(void);

/* The machine enters here with no stack; no C runs before it has one. */
[[gnu::naked]] void
smlm_figures_reset(void)
{
	__asm__ volatile (
	    "ldr r0, =smlm_figures_stack_top\n\t"
	    "mov sp, r0\n\t"
	    "ldr r0, =%c0\n\t"
	    "bx r0" :: "i"(run));
}

/* Writes "left " and the number. */
static void
write_left(uint32_t number)
{
	char line[] = "left ..........\n";
	char *at = line + sizeof(line) - 2;

	do {
		*--at = (char)('0' + number % 10);
		number /= 10;
	} while (number != 0);
	smlm_semihost_write("left ");
	smlm_semihost_write(at);
}

static void
run(void)
{
	const uintptr_t bytes = (uintptr_t)smlm_figures_copy_bytes;
	smlm_config_t config;

	for (uintptr_t i = 0; i < bytes; i++)
		((volatile char *)smlm_figures_copy_to)[i] =
		    smlm_figures_copy_from[i];
	if (smlm_ready_config((uintptr_t)smlm_figures_arena_bytes,
	    smlm_kinds_table, SMLM_KINDS_COUNT, &smlm_figures_board, &config))
		write_left(config.normal_bytes);
	else
		smlm_semihost_write("left nothing\n");
	smlm_semihost_finish(0);
}
