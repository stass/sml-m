/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's analog inputs (analog.c, compiled in here) over registers that are none: on
 * a Cortex-M33 of QEMU's, whose memory stands for them.  A conversion here is done as
 * soon as it is looked at, or fails, or never comes, and a call of the last returns too.
 */

#include <stdint.h>

#include "hardware/structs/adc.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"

#include "board.h"
#include "chip_registers.h"
#include "core.h"
#include "semihost.h"

static adc_hw_t		adc;
static io_bank0_hw_t	io;
static pads_bank0_hw_t	pads;

static adc_hw_t		*look_at_converter(void);

#undef adc_hw
#undef io_bank0_hw
#undef pads_bank0_hw
#define	adc_hw		look_at_converter()
#define	io_bank0_hw	(&io)
#define	pads_bank0_hw	(&pads)

#include "analog.c"

/* What a conversion comes to, and the count that the converter has then. */
typedef enum { DONE, FAILED, NEVER } outcome_t;
static outcome_t outcome;
static uint32_t started;	/* the inputs converted, a bit for each */
enum { COUNT = 0xabc };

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

/* A conversion that the access before this one started. */
static adc_hw_t *
look_at_converter(void)
{
	if ((adc.cs & ADC_CS_START_ONCE_BITS) == 0)
		return (&adc);
	started |= 1u << ((adc.cs & ADC_CS_AINSEL_BITS) >> ADC_CS_AINSEL_LSB);
	must((adc.cs & ADC_CS_EN_BITS) != 0, "a converter that is off is started");
	adc.cs &= ~ADC_CS_START_ONCE_BITS;
	*(volatile uint32_t *)(uintptr_t)&adc.result = COUNT;
	if (outcome != NEVER)
		adc.cs |= ADC_CS_READY_BITS;
	if (outcome == FAILED)
		adc.cs |= ADC_CS_ERR_BITS;
	return (&adc);
}

/* A claim takes the pad's pulls, its input and its output away, and its function. */
static void
claim(uint32_t input)
{
	const uint32_t pad = SMLM_CHIP_FIRST_ANALOG + input;

	pads.io[pad] = SMLM_CHIP_PAD_REST | PADS_BANK0_GPIO0_IE_BITS;
	io.io[pad].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0;
	smlm_analog_claim(input);
	must(pads.io[pad] == PADS_BANK0_GPIO0_OD_BITS &&
	    io.io[pad].ctrl == IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_NULL,
	    "an analog pad has a digital use");
	must((adc.cs & ADC_CS_EN_BITS) != 0, "a claim leaves the converter off");
	adc.cs |= ADC_CS_READY_BITS;
}

static void
test_conversions(void)
{
	for (uint32_t input = 0; input < SMLM_CHIP_SENSOR_INPUT; input++) {
		started = 0;
		outcome = DONE;
		claim(input);
		must(smlm_analog_count(input) == COUNT && started == 1u << input,
		    "a conversion of the input");
		outcome = FAILED;
		must(smlm_analog_count(input) == 0, "a conversion that failed");
	}
}

/* The call returns, and so does one that finds the converter still at work. */
static void
test_overdue(void)
{
	claim(0);
	outcome = NEVER;
	smlm_semihost_write("a conversion whose flag never comes\n");
	must(smlm_analog_count(0) == 0, "a conversion that is not done has a count");
	started = 0;
	must(smlm_analog_count(1) == 0 && started == 0,
	    "a conversion is begun while another is at work");
}

[[noreturn]] void
smlm_qualify_reset(void)
{
	test_conversions();
	test_overdue();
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
