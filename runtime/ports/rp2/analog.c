/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's analog inputs (analog.h): input n of the converter is on the pad n above
 * the first.
 *
 * A conversion takes 96 cycles of the converter's clock (the datasheet, the RP2040's
 * 4.9.2 and the RP2350's 12.4.3).  The processor counts its own cycles for that and
 * some more, and then looks once, so a converter that never gets ready holds nothing up.
 */

#include "hardware/platform_defs.h"
#include "hardware/structs/adc.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "pico/platform.h"

#include "analog.h"
#include "board.h"

/* What a start needs to reach the converter's clock, beside the conversion. */
enum { CONVERSION = 96, START = 8 };
#define	WAIT_CYCLES							\
	(((CONVERSION + START) * (SYS_CLK_HZ / 1000000u) +		\
	USB_CLK_HZ / 1000000u - 1) / (USB_CLK_HZ / 1000000u))
static_assert(SYS_CLK_HZ != 125000000 || WAIT_CYCLES == 271,
    "2.2 microseconds at 125 and 48 MHz");
static_assert(SYS_CLK_HZ != 150000000 || WAIT_CYCLES == 325,
    "2.2 microseconds at 150 and 48 MHz");

const uint32_t smlm_analog_greatest = ADC_RESULT_BITS;

/* The pad has no pull, no input buffer and no output, and nobody's function. */
void
smlm_analog_claim(uint32_t input)
{
	const uint32_t pad = SMLM_CHIP_FIRST_ANALOG + input;

#ifndef SMLM_RP2_SEED_ANALOG_INPUT_ON
	pads_bank0_hw->io[pad] = PADS_BANK0_GPIO0_OD_BITS;
#else
	pads_bank0_hw->io[pad] = PADS_BANK0_GPIO0_OD_BITS | PADS_BANK0_GPIO0_IE_BITS;
#endif
	io_bank0_hw->io[pad].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_NULL <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
	adc_hw->cs = ADC_CS_EN_BITS;
}

/*
 * A converter that is not ready before the start has another call's conversion
 * at work, whose result is not this input's.
 */
uint32_t
smlm_analog_count(uint32_t input)
{
#ifndef SMLM_RP2_SEED_OVERDUE_TAKEN
	if ((adc_hw->cs & ADC_CS_READY_BITS) == 0)
		return (0);
#endif
	adc_hw->cs = input << ADC_CS_AINSEL_LSB | ADC_CS_START_ONCE_BITS |
	    ADC_CS_EN_BITS;
#ifdef SMLM_RP2_SEED_WAIT_UNBOUNDED
	while ((adc_hw->cs & ADC_CS_READY_BITS) == 0)
		continue;
#else
	busy_wait_at_least_cycles(WAIT_CYCLES);
#endif
	if ((adc_hw->cs & (ADC_CS_READY_BITS | ADC_CS_ERR_BITS)) !=
	    ADC_CS_READY_BITS)
		return (0);
	return (adc_hw->result & ADC_RESULT_BITS);
}

void
smlm_rp2_analog_pull_up(uint32_t input)
{
	pads_bank0_hw->io[SMLM_CHIP_FIRST_ANALOG + input] =
	    PADS_BANK0_GPIO0_OD_BITS | PADS_BANK0_GPIO0_PUE_BITS;
}

void
smlm_rp2_analog_off(void)
{
	adc_hw->cs = 0;
}
