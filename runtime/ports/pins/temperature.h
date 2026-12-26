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
 * The port's side, called on the engine's thread alone: one measurement, in
 * thousandths of a degree Celsius, holding the processor for the time that the chip
 * gives it and never longer.  One that is not done then is SMLM_TEMPERATURE_NONE.
 */
[[nodiscard]] int32_t	smlm_temperature_measure(void);

/* The driver.  The chip has one sensor, and nothing of it is kept. */
extern smlm_kinds_calls_Temperature_sensor_t smlm_temperature_calls;
smlm_device_configure_t	smlm_temperature_configure;
smlm_device_reset_t	smlm_temperature_reset;
extern const uint8_t
    smlm_temperature_every_end[SMLM_KINDS_ENDS_Temperature_sensor];

/* The entry of a board's sensor on a unit of its own, which has no pin. */
#define	SMLM_TEMPERATURE_ENTRY(on)					\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Temperature_sensor], \
	    .calls = smlm_temperature_calls,				\
	    .reset = smlm_temperature_reset,				\
	    .configure = smlm_temperature_configure,			\
	    .name = "TEMPERATURE", .ends = smlm_temperature_every_end,	\
	    .end_count = SMLM_KINDS_ENDS_Temperature_sensor,		\
	    .unit = (on), .places = 1 },

#endif /* !SMLM_TEMPERATURE_H */
