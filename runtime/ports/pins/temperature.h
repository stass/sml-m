/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's temperature on every port: the one driver of the kind
 * Temperature.sensor, what a port gives it, and the entry of a board's table.
 */

#ifndef SMLM_TEMPERATURE_H
#define	SMLM_TEMPERATURE_H

#include <stdint.h>

#include "smlm_kind_Temperature_sensor.h"
#include "smlm_kinds.h"
#include "smlmicro.h"

/* No temperature: what a measurement that failed answers. */
#define	SMLM_TEMPERATURE_NONE	INT32_MIN

/*
 * The port's side, called on the engine's thread alone.  place is the storage that the
 * sensor's entry states, in which the port keeps what it needs.  smlm_temperature_claim
 * gets the sensor ready, before the first measurement.  smlm_temperature_measure makes
 * one, in thousandths of a degree Celsius, holding the processor for the time that the
 * chip gives it and never longer.  One that is not done then is SMLM_TEMPERATURE_NONE.
 */
void			smlm_temperature_claim(void *place);
[[nodiscard]] int32_t	smlm_temperature_measure(void *place);

/* The driver.  The chip has one sensor. */
extern smlm_kinds_calls_Temperature_sensor_t smlm_temperature_calls;
smlm_device_configure_t	smlm_temperature_configure;
smlm_device_reset_t	smlm_temperature_reset;
extern const uint8_t
    smlm_temperature_every_end[SMLM_KINDS_ENDS_Temperature_sensor];

/*
 * The entry of a board's sensor on a unit of its own, which has no pin, and with a
 * place of so many bytes.
 */
#define	SMLM_TEMPERATURE_ENTRY(on, place_size)				\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Temperature_sensor], \
	    .calls = smlm_temperature_calls,				\
	    .reset = smlm_temperature_reset,				\
	    .configure = smlm_temperature_configure,			\
	    .name = "TEMPERATURE", .ends = smlm_temperature_every_end,	\
	    .end_count = SMLM_KINDS_ENDS_Temperature_sensor,		\
	    .unit = (on), .places = 1,					\
	    .storage = { .fixed = (place_size) } },

#endif /* !SMLM_TEMPERATURE_H */
