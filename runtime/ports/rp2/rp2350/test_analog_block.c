/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's analog inputs and the chip's temperature (analog.c and temperature.c,
 * compiled in here) over registers that are none: on a Cortex-M33 of QEMU's, whose memory
 * stands for them.  A conversion here is done as soon as it is looked at, or fails, or
 * never comes, and a call of the last returns too.
 */

#include <stddef.h>
#include <stdint.h>

#include "hardware/structs/adc.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "pico/platform.h"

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

/* What the driver lets pass, counted. */
static uint32_t waited;
#define	busy_wait_at_least_cycles(cycles)	((void)(waited += (cycles)))

#include "analog.c"
#include "temperature.c"

const uint32_t smlm_analog_full_scale = 3300000;

/*
 * What a conversion comes to, and the count that the converter has then: a pad's, and the
 * sensor's, which is at 27 degrees to a count.
 */
typedef enum { DONE, FAILED, NEVER } outcome_t;
static outcome_t outcome;
static uint32_t started;	/* the inputs converted, a bit for each */
enum { COUNT = 0xabc, SENSOR_COUNT = 876, SENSOR_DEGREES = 27039 };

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

/*
 * A conversion that the access before this one started.  A word that turns the converter
 * on has the sensor's bias, whichever input it is for.
 */
static adc_hw_t *
look_at_converter(void)
{
	uint32_t input;

	must((adc.cs & ADC_CS_EN_BITS) == 0 || (adc.cs & ADC_CS_TS_EN_BITS) != 0,
	    "a word of the converter without the sensor's bias");
	if ((adc.cs & ADC_CS_START_ONCE_BITS) == 0)
		return (&adc);
	input = (adc.cs & ADC_CS_AINSEL_BITS) >> ADC_CS_AINSEL_LSB;
	started |= 1u << input;
	must((adc.cs & ADC_CS_EN_BITS) != 0, "a converter that is off is started");
	adc.cs &= ~ADC_CS_START_ONCE_BITS;
	*(volatile uint32_t *)(uintptr_t)&adc.result =
	    input == SMLM_CHIP_SENSOR_INPUT ? SENSOR_COUNT : COUNT;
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
		must(smlm_analog_count(input, SMLM_ANALOG_PART) == COUNT && started == 1u << input,
		    "a conversion of the input");
		outcome = FAILED;
		must(smlm_analog_count(input, SMLM_ANALOG_PART) == 0, "a conversion that failed");
	}
}

/* The call returns, and so does one that finds the converter still at work. */
static void
test_overdue(void)
{
	claim(0);
	outcome = NEVER;
	smlm_semihost_write("a conversion whose flag never comes\n");
	must(smlm_analog_count(0, SMLM_ANALOG_PART) == 0, "a conversion that is not done has a count");
	started = 0;
	must(smlm_analog_count(1, SMLM_ANALOG_PART) == 0 && started == 0,
	    "a conversion is begun while another is at work");
}

/* The sensor ready as its entry makes it, over the converter as an engine finds it. */
static void
claim_sensor(void)
{
	smlm_temperature_claim(NULL);
	adc.cs |= ADC_CS_READY_BITS;
}

/* A claim waits for a converter that it finds off, and for no other. */
static void
test_wait(void)
{
	smlm_rp2_analog_off();
	waited = 0;
	claim_sensor();
	must(waited == SMLM_CHIP_CLOCK_HZ / 1000,
	    "a converter is claimed as it comes on");
	claim(0);
	claim_sensor();
	must(waited == SMLM_CHIP_CLOCK_HZ / 1000,
	    "a claim waits for a converter that is on");
}

/* The sensor and a pad in turn, whichever was claimed first: each has its own count. */
static void
test_turns(void)
{
	for (uint32_t sensor_first = 0; sensor_first < 2; sensor_first++) {
		smlm_rp2_analog_off();
		outcome = DONE;
		if (sensor_first != 0)
			claim_sensor();
		claim(1);
		if (sensor_first == 0)
			claim_sensor();
		for (uint32_t i = 0; i < 3; i++)
			must(smlm_temperature_measure(NULL) == SENSOR_DEGREES &&
			    smlm_analog_count(1, SMLM_ANALOG_PART) == COUNT,
			    "the sensor and a pad in turn");
		must((adc.cs & ADC_CS_TS_EN_BITS) != 0,
		    "the sensor's bias is gone");
	}
}

/* The call returns without a temperature, and the next, whose conversion is done, has one. */
static void
test_no_temperature(void)
{
	claim_sensor();
	outcome = FAILED;
	must(smlm_temperature_measure(NULL) == SMLM_TEMPERATURE_NONE,
	    "a failed conversion is a temperature");
	outcome = NEVER;
	smlm_semihost_write("a sensor that never answers\n");
	must(smlm_temperature_measure(NULL) == SMLM_TEMPERATURE_NONE,
	    "a conversion that is not done is a temperature");
	outcome = DONE;
	adc.cs |= ADC_CS_READY_BITS;
	must(smlm_temperature_measure(NULL) == SENSOR_DEGREES,
	    "a sensor is silent after a conversion that was late");
}

[[noreturn]] void
smlm_qualify_reset(void)
{
	test_conversions();
	test_wait();
	test_turns();
	test_no_temperature();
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
