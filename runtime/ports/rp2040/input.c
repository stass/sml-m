/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The input pins of the port's chips (input.h): a pin is its GPIO.
 *
 * The chip's datasheet gives the bank's interrupts: each GPIO has four
 * bits of a register that enables them for the first processor, of which this uses
 * the two of a level.  A level is not latched, so what was gone before the handler
 * looked is not reported, and one that is there when it is enabled interrupts at
 * once.  A write to a register's set or clear alias changes the bits that are 1 and
 * no other, so the thread and the handler, which interrupts it, need no lock.
 */

#include "hardware/regs/intctrl.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"

#include "chip_registers.h"
#include "core.h"
#include "input.h"
#include "rp2040.h"
#ifdef SMLM_RP2040_SEED_KINDS_IN_HANDLER
#include "smlm_kinds.h"
#endif

/* The GPIOs of a register, the bits of one, and their mask. */
enum {
	GPIOS = 8,
	BITS = 4,
	EVERY = (1 << BITS) - 1,
};

/* The pad's bits for a pull, a word of the kind. */
static uint32_t
pull_bits(uint32_t pull)
{
	if (pull == SMLM_KINDS_WORD_Pin_input_pull_up)
		return (PADS_BANK0_GPIO0_PUE_BITS);
	if (pull == SMLM_KINDS_WORD_Pin_input_pull_down)
		return (PADS_BANK0_GPIO0_PDE_BITS);
	return (0);
}

void
smlm_input_forget(uint32_t pin)
{
	hw_clear_bits(&io_bank0_hw->proc0_irq_ctrl.inte[pin / GPIOS],
	    (uint32_t)EVERY << pin % GPIOS * BITS);
}

void
smlm_input_claim(uint32_t pin, uint32_t pull)
{
	smlm_input_forget(pin);
	smlm_chip_leave_pad(pin);
	/* The processor's pin, with none of the register's overrides. */
	io_bank0_hw->io[pin].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0 <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
	pads_bank0_hw->io[pin] = PADS_BANK0_GPIO0_IE_BITS |
	    PADS_BANK0_GPIO0_SCHMITT_BITS | pull_bits(pull) |
	    PADS_BANK0_GPIO0_DRIVE_VALUE_4MA << PADS_BANK0_GPIO0_DRIVE_LSB;
	smlm_core_line_on(IO_IRQ_BANK0);
}

bool
smlm_input_level(uint32_t pin)
{
	return ((smlm_chip_pad_levels() >> pin & 1u) != 0);
}

void
smlm_input_ask(uint32_t pin, bool high)
{
	smlm_input_forget(pin);
	hw_set_bits(&io_bank0_hw->proc0_irq_ctrl.inte[pin / GPIOS],
	    (high ? IO_BANK0_PROC0_INTE0_GPIO0_LEVEL_HIGH_BITS :
	    IO_BANK0_PROC0_INTE0_GPIO0_LEVEL_LOW_BITS) << pin % GPIOS * BITS);
}

/* The bank's interrupt, which stays until no enabled level is there. */
void
smlm_rp2040_input_irq(void)
{
#ifdef SMLM_RP2040_SEED_KINDS_IN_HANDLER
	/* Seeded fault: a handler that reads what lies in flash. */
	if (smlm_kinds_table[SMLM_KINDS_KIND_Pin_input].end_count == UINT8_MAX)
		return;
#endif
	for (uint32_t i = 0; i < SMLM_RP2040_INPUT_REGISTERS; i++) {
		uint32_t found = io_bank0_hw->proc0_irq_ctrl.ints[i];

		hw_clear_bits(&io_bank0_hw->proc0_irq_ctrl.inte[i], found);
		for (uint32_t pin = i * GPIOS; found != 0; pin++, found >>= BITS)
			if ((found & EVERY) != 0)
				smlm_input_changed(pin);
	}
#ifndef SMLM_RP2040_SEED_INPUT_UNRUNG
	smlm_rp2040_doorbell_ring();
#endif
}
