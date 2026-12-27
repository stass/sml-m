/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's names of the registers and interrupt lines that pico-sdk names for each
 * chip in its own way, here for the RP2040; and the chip's numbers, held to
 * pico-sdk's.
 */

#ifndef SMLM_CHIP_REGISTERS_H
#define SMLM_CHIP_REGISTERS_H

#include "hardware/platform_defs.h"
#include "hardware/regs/intctrl.h"
#include "hardware/structs/timer.h"

#include "chip.h"

/* The timer that counts microseconds, and the line of its first alarm. */
#define SMLM_CHIP_TIMER		timer_hw
#define SMLM_CHIP_TIMER_LINE	TIMER_IRQ_0

/* The line of a PWM counter's wrap. */
#define SMLM_CHIP_PWM_LINE	PWM_IRQ_WRAP

static_assert(SMLM_CHIP_PADS == NUM_BANK0_GPIOS &&
    SMLM_CHIP_FIRST_ANALOG == ADC_BASE_PIN &&
    SMLM_CHIP_PWM_COUNTERS == NUM_PWM_SLICES, "the chip's numbers");

#endif
