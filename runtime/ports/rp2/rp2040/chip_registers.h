/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's names of the registers and interrupt lines that pico-sdk names for each
 * chip in its own way, here for the RP2040; the pads as the processor drives and
 * reads them; and the chip's numbers, held to pico-sdk's.
 */

#ifndef SMLM_CHIP_REGISTERS_H
#define SMLM_CHIP_REGISTERS_H

#include "hardware/platform_defs.h"
#include "hardware/regs/intctrl.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/sio.h"
#include "hardware/structs/timer.h"

#include "chip.h"

/* The timer that counts microseconds, and the line of its first alarm. */
#define SMLM_CHIP_TIMER		timer_hw
#define SMLM_CHIP_TIMER_LINE	TIMER_IRQ_0

/* The line of a PWM counter's wrap. */
#define SMLM_CHIP_PWM_LINE	PWM_IRQ_WRAP

/* The second programmable I/O block, which records timed pulses, and its first line. */
#define SMLM_CHIP_RECORDER_BLOCK	pio1_hw
#define SMLM_CHIP_RECORDER_FUNCTION	IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PIO1_0
#define SMLM_CHIP_RECORDER_REQUEST	DREQ_PIO1_RX0
#define SMLM_CHIP_RECORDER_LINE	PIO1_IRQ_0

static_assert(SMLM_CHIP_PADS == NUM_BANK0_GPIOS &&
    SMLM_CHIP_FIRST_ANALOG == ADC_BASE_PIN &&
    SMLM_CHIP_SENSOR_INPUT == NUM_ADC_CHANNELS - 1 &&
    SMLM_CHIP_PWM_COUNTERS == NUM_PWM_SLICES &&
    SMLM_CHIP_CLOCK_HZ == SYS_CLK_HZ, "the chip's numbers");

/*
 * A pad at rest, as its reset leaves it: 4 mA, slow edges and a pull-down, which
 * holds what is wired there while nothing drives the pin.  Its input is on, so that
 * the pin's level can be read back.
 */
#define SMLM_CHIP_PAD_REST						\
	(PADS_BANK0_GPIO0_IE_BITS | PADS_BANK0_GPIO0_SCHMITT_BITS |	\
	PADS_BANK0_GPIO0_PDE_BITS |					\
	PADS_BANK0_GPIO0_DRIVE_VALUE_4MA << PADS_BANK0_GPIO0_DRIVE_LSB)
static_assert(SMLM_CHIP_PAD_REST == PADS_BANK0_GPIO0_RESET,
    "the pad of a reset");

/* The level that the processor gives a pad, and whether it drives it. */
static inline void
smlm_chip_set_pad(uint32_t pad, bool high)
{
	if (high)
		sio_hw->gpio_set = 1u << pad;
	else
		sio_hw->gpio_clr = 1u << pad;
}

static inline void
smlm_chip_drive_pad(uint32_t pad)
{
	sio_hw->gpio_oe_set = 1u << pad;
}

static inline void
smlm_chip_leave_pad(uint32_t pad)
{
	sio_hw->gpio_oe_clr = 1u << pad;
}

/* The levels of all pads whose input is on, a bit for each. */
typedef uint32_t smlm_chip_levels_t;

static inline smlm_chip_levels_t
smlm_chip_pad_levels(void)
{
	return (sio_hw->gpio_in);
}

#endif
