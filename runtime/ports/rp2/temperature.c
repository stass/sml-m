/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's side of the chip's temperature (temperature.h): the sensor is a diode on the
 * converter's input behind the last pad's, and the converter's driver keeps its bias on
 * (analog.c).
 *
 * The diode has 0.706 V at 27 degrees and 1.721 mV less for each degree above (the
 * datasheet, the RP2040's 4.9.5 and the RP2350's 12.4.6).
 */

#include "analog.h"
#include "board.h"
#include "chip.h"
#include "temperature.h"

enum {
	MICROVOLTS_A_DEGREE = 1721,
	/* Where that line has 0 V: thousandths of a degree, the nearest. */
	AT_NO_VOLTS = 27000 +
	    (706000 * 1000 + MICROVOLTS_A_DEGREE / 2) / MICROVOLTS_A_DEGREE
};

void
smlm_temperature_claim(void *place)
{
	(void)place;
	smlm_rp2_converter_on();
}

/* The product holds for a reference of up to 4.29 V, above what either chip stands. */
int32_t
smlm_temperature_measure(void *place)
{
	uint32_t count, microvolts;

	(void)place;
	if (!smlm_rp2_converted(SMLM_CHIP_SENSOR_INPUT, &count))
		return (SMLM_TEMPERATURE_NONE);
	microvolts = smlm_analog_scaled(count, smlm_analog_greatest,
	    smlm_analog_full_scale);
	return (AT_NO_VOLTS - (int32_t)((microvolts * 1000 +
	    MICROVOLTS_A_DEGREE / 2) / MICROVOLTS_A_DEGREE));
}
