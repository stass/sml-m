/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the serial driver writes to the registers of its pads (uart_block.h), on
 * a Cortex-M33 of QEMU's whose memory stands for them: a pad has its pull-up and
 * no pull-down from before it is a UART's until after, so its line does not
 * fall.  The order of the driver's steps is the host's test (test_uart.c).
 */

#include <stdbool.h>
#include <stdint.h>

#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"

#include "semihost.h"

static io_bank0_hw_t	io;
static pads_bank0_hw_t	pads;

#undef io_bank0_hw
#undef pads_bank0_hw
#define	io_bank0_hw	(&io)
#define	pads_bank0_hw	(&pads)

#include "serial_pads.h"
#include "uart_block.h"

extern uint32_t	smlm_qualify_stack_top[];
void		smlm_qualify_reset(void);

static void
must(bool holds, const char *what)
{
	if (holds)
		return;
	smlm_semihost_write(what);
	smlm_semihost_write("\n");
	smlm_semihost_finish(1);
}

static bool
held_high(uint32_t pad)
{
	const uint32_t seen = PADS_BANK0_GPIO0_PUE_BITS |
	    PADS_BANK0_GPIO0_PDE_BITS | PADS_BANK0_GPIO0_ISO_BITS |
	    PADS_BANK0_GPIO0_IE_BITS;

	return ((pads.io[pad] & seen) ==
	    (PADS_BANK0_GPIO0_PUE_BITS | PADS_BANK0_GPIO0_IE_BITS));
}

static uint32_t
function_of(uint32_t pad)
{
	return ((io.io[pad].ctrl & IO_BANK0_GPIO0_CTRL_FUNCSEL_BITS) >>
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB);
}

void
smlm_qualify_reset(void)
{
	/* A pad of each of the two functions that a UART has here. */
	static const struct {
		uint32_t	pad, function;
	} halves[] = { { 0, 2 }, { 1, 2 }, { 2, 11 }, { 3, 11 } };

	for (uint32_t i = 0; i < sizeof(halves) / sizeof(halves[0]); i++) {
		const uint32_t pad = halves[i].pad;

		pads.io[pad] = PADS_BANK0_GPIO0_RESET;
		io.io[pad].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_NULL;
		uart_block_pull_up(pad);
		must(held_high(pad), "a pad without its pull-up");
		must(!uart_block_given(pad), "a pad given too early");
		uart_block_give(pad);
		must(uart_block_given(pad) &&
		    function_of(pad) == halves[i].function,
		    "a pad that is not the UART's");
		uart_block_let_go(pad);
		must(!uart_block_given(pad), "a pad that is kept");
		must(held_high(pad), "a pad that falls behind the UART");
	}
	smlm_semihost_finish(0);
}

[[noreturn]] static void
faulted(void)
{
	smlm_semihost_finish(2);
}

[[gnu::section(".vectors"), gnu::used]]
static const smlm_core_vector_t vectors[] = {
	(smlm_core_vector_t)(uintptr_t)smlm_qualify_stack_top,
	smlm_qualify_reset, faulted, faulted, faulted, faulted, faulted, faulted
};
