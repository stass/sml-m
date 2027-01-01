/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The pads at each reset that the firmware makes, on a Cortex-M33 of QEMU's whose memory
 * stands for the chip's registers.  The ways into a reset are the port's own: startup.c,
 * compiled in here, and the console's answer to the request that the host's tool sends
 * (console.c), linked beside it.
 *
 * Every pad begins as a program or an earlier reset may have left it: a slice's, a
 * strip's line, driven high by the processor, pulled up, or isolated.  At the write that
 * triggers the reset, and at the call into the boot ROM's reboot, each must be at rest,
 * but for a panel's enable line, which must hold the panel dark.  While the pads are
 * brought to rest a wave's load falls due, whose handler gives its pad back to the slice:
 * it must not run any more.
 */

#include <stdint.h>

#include "hardware/clocks.h"
#include "hardware/resets.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/sio.h"
#include "hardware/structs/watchdog.h"
#include "hardware/sync.h"
#include "pico/usb_reset_interface.h"

#include "tusb.h"
#include "device/usbd_pvt.h"

#include "semihost.h"

/* All that is written, from the start of the machine's memory. */
typedef struct state {
	watchdog_hw_t	watchdog;
	resets_hw_t	resets;
	io_bank0_hw_t	io;
	pads_bank0_hw_t	pads;
	sio_hw_t	sio;
	uint64_t	high, driven;	/* by the processor, a bit for each pad */
	uint32_t	resets_made;
	bool		due, loaded;	/* the wave's load: asked for, and carried out */
} state_t;

#define	S	((state_t *)0x30000000u)

static state_t	*look(void);
static state_t	*look_at_pads(void);
static void	set_bits(io_rw_32 *place, uint32_t bits);
[[noreturn]] static void	enter_loader(uint32_t reason);

#undef watchdog_hw
#undef resets_hw
#undef io_bank0_hw
#undef pads_bank0_hw
#undef sio_hw
#define	watchdog_hw	(&look()->watchdog)
#define	resets_hw	(&look()->resets)
#define	io_bank0_hw	(&look_at_pads()->io)
#define	pads_bank0_hw	(&look_at_pads()->pads)
#define	sio_hw		(&look_at_pads()->sio)

/* The atomic views of a register lie elsewhere on the chip. */
#define	hw_set_bits(place, bits)	set_bits(place, bits)
#define	hw_clear_bits(place, bits)	(*(place) &= ~(uint32_t)(bits))

#pragma clang diagnostic ignored "-Wunused-function"
#include "chip_start.h"
#include "core.h"

/*
 * The chip's table of vectors is not this machine's, and its loader is not there.  Each
 * function has a section of its own, so the start behind a reset is not linked.
 */
#undef SMLM_CHIP_BOOT
#define	SMLM_CHIP_BOOT	gnu::noinline
#undef SMLM_CORE_VECTORS
#define	SMLM_CORE_VECTORS	gnu::section(".rodata.chip_vectors")
#define	smlm_chip_enter_loader(reason)	enter_loader(reason)
#include "startup.c"

/* A pad's bank and its settings. */
#define	PAD_BLOCKS_BOTH	(RESETS_RESET_IO_BANK0_BITS | RESETS_RESET_PADS_BANK0_BITS)

enum {
	WAVE = 0,	/* the pad whose wave has a load due */
	LOAD_LINE = 9,	/* a line that no driver here has */
	RP_EXCEPTIONS = 16,
};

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

/* A block leaves its reset as soon as it is asked to. */
static state_t *
look(void)
{
	*(volatile uint32_t *)(uintptr_t)&S->resets.reset_done = ~S->resets.reset;
	return (S);
}

/* Carries out the write before this access, if it was to one of the processor's registers. */
static void
carry_out(void)
{
	S->high |= S->sio.gpio_set | (uint64_t)S->sio.gpio_hi_set << 32;
	S->high &= ~(S->sio.gpio_clr | (uint64_t)S->sio.gpio_hi_clr << 32);
	S->driven |= S->sio.gpio_oe_set | (uint64_t)S->sio.gpio_hi_oe_set << 32;
	S->driven &= ~(S->sio.gpio_oe_clr | (uint64_t)S->sio.gpio_hi_oe_clr << 32);
	S->sio.gpio_set = S->sio.gpio_hi_set = 0;
	S->sio.gpio_clr = S->sio.gpio_hi_clr = 0;
	S->sio.gpio_oe_set = S->sio.gpio_hi_oe_set = 0;
	S->sio.gpio_oe_clr = S->sio.gpio_hi_oe_clr = 0;
}

/* Not driven, with the settings of rest. */
static bool
rests(uint32_t pad)
{
	return (S->io.io[pad].ctrl == IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0 &&
	    S->pads.io[pad] == SMLM_CHIP_PAD_REST && (S->driven >> pad & 1) == 0);
}

/* A wave's load falls due as soon as its pad is at rest. */
static state_t *
look_at_pads(void)
{
	must((look()->resets.reset & PAD_BLOCKS_BOTH) == 0,
	    "a pad was written in a block in reset");
	carry_out();
	if (!S->due && rests(WAVE)) {
		S->due = true;
		smlm_core_line_pend(LOAD_LINE);
	}
	return (S);
}

/* The load's handler. */
static void
load(void)
{
	S->loaded = true;
	S->io.io[WAVE].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PWM_A_0;
}

static void
see_pads(void)
{
	carry_out();
	must(!S->loaded, "a handler ran behind the rest state");
	for (uint32_t pad = 0; pad < SMLM_CHIP_PADS; pad++) {
#ifdef SMLM_RP2350_PANEL
		if (pad == SMLM_PANEL_DARK) {
			must(S->io.io[pad].ctrl ==
			    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0 &&
			    S->pads.io[pad] == SMLM_CHIP_PAD_REST &&
			    (S->driven & S->high) >> pad & 1,
			    "the panel is not held dark at a reset");
			continue;
		}
#endif
		must(rests(pad), "a pad is not at rest at a reset");
	}
	must(S->due, "no load fell due");
}

/* Every pad as a program or an earlier reset may have left it. */
static void
use_pads(void)
{
	static const struct {
		uint32_t	function, settings;
		bool		driven;
	} uses[] = {
		{ IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PWM_A_0, SMLM_CHIP_PAD_REST, false },
		{ IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PIO0_0, SMLM_CHIP_PAD_REST, false },
		{ IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0, SMLM_CHIP_PAD_REST, true },
		{ IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0,
		    PADS_BANK0_GPIO0_PUE_BITS | PADS_BANK0_GPIO0_IE_BITS, false },
		{ IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_NULL, PADS_BANK0_GPIO0_RESET, false },
	};

	/* The load that the reset before held off. */
	smlm_core_unmask();
	__isb();
	smlm_core_mask();
	S->driven = S->high = 0;
	for (uint32_t pad = 0; pad < SMLM_CHIP_PADS; pad++) {
		const uint32_t use = pad % (sizeof(uses) / sizeof(uses[0]));

		S->io.io[pad].ctrl = uses[use].function;
		S->pads.io[pad] = uses[use].settings;
		S->driven |= (uint64_t)uses[use].driven << pad;
		S->high |= (uint64_t)uses[use].driven << pad;
	}
	S->due = S->loaded = false;
	smlm_core_unmask();
}

/* What the host's tool sends for smlm run and smlm stop. */
static void
ask_for_the_loader(void)
{
	static const tusb_control_request_t request = {
		.bmRequestType_bit = {
			.recipient = TUSB_REQ_RCPT_INTERFACE,
			.type = TUSB_REQ_TYPE_CLASS,
		},
		.bRequest = RESET_REQUEST_BOOTSEL,
		.wIndex = 2,	/* the reset interface, behind the console's two */
	};
	uint8_t count;

	(void)usbd_app_driver_get_cb(&count)->control_xfer_cb(0, CONTROL_STAGE_SETUP,
	    &request);
}

/* Each way into a reset, one after the other; the fault's is the last, which masks more. */
static void
reset_again(void)
{
	use_pads();
	switch (S->resets_made) {
	case 0:
		ask_for_the_loader();
		break;
	case 1:
		/* The start behind a hang finds the blocks as the chip's reset left them. */
		S->resets.reset = RESETS_RESET_BITS;
		reset_into_loader(WATCHDOG_REASON_TIMER_BITS);
	case 2:
		/* A fault so early in a start that the blocks are still in reset. */
		S->resets.reset = RESETS_RESET_BITS;
		smlm_rp2_force_reset();
	case 3:
		__asm__ volatile ("udf #0");
		break;
	default:
		smlm_semihost_finish(0);
	}
	must(false, "no reset came");
}

[[noreturn]] static void
see_reset(void)
{
	see_pads();
	S->resets_made++;
	reset_again();
	for (;;)
		;
}

static void
set_bits(io_rw_32 *place, uint32_t bits)
{
	if (place == &S->watchdog.ctrl && (bits & WATCHDOG_CTRL_TRIGGER_BITS) != 0)
		see_reset();
	*place |= bits;
}

[[noreturn]] static void
enter_loader([[maybe_unused]] uint32_t reason)
{
	see_reset();
}

/* The console's class, which no request here reaches. */

uint16_t
cdcd_open([[maybe_unused]] uint8_t port,
    [[maybe_unused]] const tusb_desc_interface_t *descriptor,
    [[maybe_unused]] uint16_t most)
{
	return (0);
}

bool
cdcd_control_xfer_cb([[maybe_unused]] uint8_t port, [[maybe_unused]] uint8_t stage,
    [[maybe_unused]] const tusb_control_request_t *request)
{
	return (false);
}

bool
cdcd_xfer_cb([[maybe_unused]] uint8_t port, [[maybe_unused]] uint8_t endpoint,
    [[maybe_unused]] xfer_result_t result, [[maybe_unused]] uint32_t bytes)
{
	return (false);
}

[[noreturn]] void
smlm_qualify_reset(void)
{
	volatile uint32_t *const words = (volatile uint32_t *)S;

	for (uint32_t i = 0; i < sizeof(state_t) / sizeof(words[0]); i++)
		words[i] = 0;
	smlm_core_line_on(LOAD_LINE);
	reset_again();
	for (;;)
		;
}

[[noreturn]] static void
faulted(void)
{
	smlm_semihost_finish(2);
}

[[gnu::section(".vectors"), gnu::used]]
static const smlm_core_vector_t vectors[RP_EXCEPTIONS + LOAD_LINE + 1] = {
	(smlm_core_vector_t)(uintptr_t)smlm_qualify_stack_top,
	smlm_qualify_reset, faulted, SMLM_CHIP_FAULT_ENTRY,
	faulted, faulted, faulted, faulted,
	[RP_EXCEPTIONS + LOAD_LINE] = load,
};
