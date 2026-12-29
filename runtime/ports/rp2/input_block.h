/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The registers of the GPIO bank, as the driver of the input pins (input.c) uses
 * them; a test on a host has a model in their place.
 *
 * Each GPIO has four bits of a register of the bank, one for each event that can
 * interrupt: a low level, a high one, a fall and a rise.  A level is an event while
 * it lasts.  A fall or a rise is latched, whether or not it is asked for, until it is
 * cleared.
 */

#ifndef SMLM_RP2_INPUT_BLOCK_H
#define	SMLM_RP2_INPUT_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "hardware/regs/intctrl.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"

#include "chip_registers.h"
#include "core.h"

/* The GPIOs of a register, the bits of one, and their mask. */
enum {
	INPUT_BLOCK_PINS = 8,
	INPUT_BLOCK_BITS = 4,
	INPUT_BLOCK_EVERY = (1 << INPUT_BLOCK_BITS) - 1,
};

/* The events of a pin. */
#define	INPUT_BLOCK_LOW		IO_BANK0_PROC0_INTE0_GPIO0_LEVEL_LOW_BITS
#define	INPUT_BLOCK_HIGH	IO_BANK0_PROC0_INTE0_GPIO0_LEVEL_HIGH_BITS
#define	INPUT_BLOCK_FALL	IO_BANK0_PROC0_INTE0_GPIO0_EDGE_LOW_BITS
#define	INPUT_BLOCK_RISE	IO_BANK0_PROC0_INTE0_GPIO0_EDGE_HIGH_BITS

/* Gives the pad to the processor, which leaves it, as an input with its pull. */
static inline void
input_block_give_pad(uint32_t pin, bool up, bool down)
{
	smlm_chip_leave_pad(pin);
	/* The processor's pin, with none of the register's overrides. */
	io_bank0_hw->io[pin].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0 <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
	pads_bank0_hw->io[pin] = PADS_BANK0_GPIO0_IE_BITS |
	    PADS_BANK0_GPIO0_SCHMITT_BITS |
	    (up ? PADS_BANK0_GPIO0_PUE_BITS : 0) |
	    (down ? PADS_BANK0_GPIO0_PDE_BITS : 0) |
	    PADS_BANK0_GPIO0_DRIVE_VALUE_4MA << PADS_BANK0_GPIO0_DRIVE_LSB;
}

/* Lets the bank's interrupt through to the core. */
static inline void
input_block_listen(void)
{
	smlm_core_line_on(IO_IRQ_BANK0);
}

static inline bool
input_block_level(uint32_t pin)
{
	return ((smlm_chip_pad_levels() >> pin & 1u) != 0);
}

/*
 * Forgets the falls and rises of the pin so far.  The read back waits until that is
 * done, which takes longer than the two clocks by which a pad's level reaches the
 * processor late: so a change is latched behind this call, or whoever looks at the
 * pin next sees it.
 */
static inline void
input_block_clear_edges(uint32_t pin)
{
	io_rw_32 *const latched = &io_bank0_hw->intr[pin / INPUT_BLOCK_PINS];

	*latched = (INPUT_BLOCK_FALL | INPUT_BLOCK_RISE) <<
	    pin % INPUT_BLOCK_PINS * INPUT_BLOCK_BITS;
	(void)*latched;
}

/*
 * Asks for events of the pin, and takes the asking back for the bits of a
 * register.  A write to a register's set or clear alias changes the bits that are 1
 * and no other, so the thread and the handler, which interrupts it, need no lock.
 */
static inline void
input_block_ask(uint32_t pin, uint32_t events)
{
	hw_set_bits(&io_bank0_hw->proc0_irq_ctrl.inte[pin / INPUT_BLOCK_PINS],
	    events << pin % INPUT_BLOCK_PINS * INPUT_BLOCK_BITS);
}

static inline void
input_block_withdraw(uint32_t number, uint32_t bits)
{
	hw_clear_bits(&io_bank0_hw->proc0_irq_ctrl.inte[number], bits);
}

/* The events of a register's pins that are there and asked for. */
static inline uint32_t
input_block_found(uint32_t number)
{
	return (io_bank0_hw->proc0_irq_ctrl.ints[number]);
}

#endif /* !SMLM_RP2_INPUT_BLOCK_H */
