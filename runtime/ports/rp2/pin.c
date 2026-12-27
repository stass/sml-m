/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The output pins of the port's chips (pins.h): a pin is its GPIO.
 *
 * The chip's datasheet gives the registers: the processor's, where a write of a set
 * or a clear register changes the pins whose bits are 1 and no other, so no other
 * context that drives a pin has to be kept out; the choice of who controls a pin;
 * and its pad.  Startup takes the last two out of reset.
 */

#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"

#include "chip_registers.h"
#include "pins.h"

static_assert(SMLM_PINS == SMLM_CHIP_PADS, "the build's count of the pads");

void
smlm_pin_release(uint32_t pin)
{
	smlm_chip_leave_pad(pin);
	/* The processor's pin, with none of the register's overrides. */
	io_bank0_hw->io[pin].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0 <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
	pads_bank0_hw->io[pin] = SMLM_CHIP_PAD_REST;
}

void
smlm_pin_drive(uint32_t pin, bool high)
{
	smlm_chip_set_pad(pin, high);
	smlm_chip_drive_pad(pin);
}
