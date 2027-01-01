/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's names of the registers and interrupt lines that pico-sdk names
 * for each chip in its own way, here for the RP2350
 * (../rp2040/chip_registers.h has the same names); the pads as the processor
 * drives and reads them; and the chip's numbers, held to pico-sdk's.
 */

#ifndef SMLM_CHIP_REGISTERS_H
#define SMLM_CHIP_REGISTERS_H

/* First, since the others go by its configuration and do not include it. */
#include "pico.h"
#include "hardware/platform_defs.h"
#include "hardware/regs/intctrl.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/sio.h"
#include "hardware/structs/timer.h"

#include "chip.h"

/* The timer that counts microseconds, and the line of its first alarm. */
#define SMLM_CHIP_TIMER		timer0_hw
#define SMLM_CHIP_TIMER_LINE	TIMER0_IRQ_0

/* The line of a PWM counter's wrap. */
#define SMLM_CHIP_PWM_LINE	PWM_IRQ_WRAP_0

/* The third programmable I/O block, which records timed pulses, and its first line. */
#define SMLM_CHIP_RECORDER_BLOCK	pio2_hw
#define SMLM_CHIP_RECORDER_FUNCTION	IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PIO2_0
#define SMLM_CHIP_RECORDER_REQUEST	DREQ_PIO2_RX0
#define SMLM_CHIP_RECORDER_LINE	PIO2_IRQ_0

static_assert(SMLM_CHIP_PADS == NUM_BANK0_GPIOS &&
    SMLM_CHIP_FIRST_ANALOG == ADC_BASE_PIN &&
    SMLM_CHIP_SENSOR_INPUT == NUM_ADC_CHANNELS - 1 &&
    SMLM_CHIP_PWM_COUNTERS == NUM_PWM_SLICES &&
    SMLM_CHIP_CLOCK_HZ == SYS_CLK_HZ, "the chip's numbers");

/*
 * A pad at rest: 4 mA, slow edges, connected to its bank, a pull-down that
 * holds what is wired there, and its input off, since on this chip's revision
 * A2 an input that is on pulls against the pull-down and wins.
 */
#define SMLM_CHIP_PAD_REST						\
	(PADS_BANK0_GPIO0_SCHMITT_BITS | PADS_BANK0_GPIO0_PDE_BITS |	\
	PADS_BANK0_GPIO0_DRIVE_VALUE_4MA << PADS_BANK0_GPIO0_DRIVE_LSB)
static_assert((SMLM_CHIP_PAD_REST | PADS_BANK0_GPIO0_ISO_BITS) ==
    PADS_BANK0_GPIO0_RESET, "the pad of a reset, connected");

/*
 * The processor's registers have 32 pads in one word and the rest in a second,
 * which the smaller package does not need.
 */
enum { SMLM_CHIP_PADS_IN_WORD = 32 };
#define SMLM_CHIP_WRITE_PAD(name, pad)					\
do {									\
	if (SMLM_CHIP_PADS <= SMLM_CHIP_PADS_IN_WORD ||			\
	    (pad) < SMLM_CHIP_PADS_IN_WORD)				\
		sio_hw->gpio_##name = 1u << (pad) % SMLM_CHIP_PADS_IN_WORD; \
	else								\
		sio_hw->gpio_hi_##name =				\
		    1u << (pad) % SMLM_CHIP_PADS_IN_WORD;		\
} while (0)

/* The level that the processor gives a pad, and whether it drives it. */
static inline void
smlm_chip_set_pad(uint32_t pad, bool high)
{
	if (high)
		SMLM_CHIP_WRITE_PAD(set, pad);
	else
		SMLM_CHIP_WRITE_PAD(clr, pad);
}

static inline void
smlm_chip_drive_pad(uint32_t pad)
{
	SMLM_CHIP_WRITE_PAD(oe_set, pad);
}

static inline void
smlm_chip_leave_pad(uint32_t pad)
{
	SMLM_CHIP_WRITE_PAD(oe_clr, pad);
}

/*
 * Gives a pad to a block, by the pad's number for that, with the pad's settings those
 * of rest.
 */
[[gnu::always_inline]] static inline void
smlm_chip_connect_pad(uint32_t pad, uint32_t function)
{
	io_bank0_hw->io[pad].ctrl = function << IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
	pads_bank0_hw->io[pad] = SMLM_CHIP_PAD_REST;
}

/* The levels of all pads whose input is on, a bit for each. */
#ifndef SMLM_RP2350B
typedef uint32_t smlm_chip_levels_t;
#else
typedef uint64_t smlm_chip_levels_t;
#endif

static inline smlm_chip_levels_t
smlm_chip_pad_levels(void)
{
#ifndef SMLM_RP2350B
	return (sio_hw->gpio_in);
#else
	return ((uint64_t)(sio_hw->gpio_hi_in & SIO_GPIO_HI_IN_GPIO_BITS) <<
	    SMLM_CHIP_PADS_IN_WORD | sio_hw->gpio_in);
#endif
}

#endif
