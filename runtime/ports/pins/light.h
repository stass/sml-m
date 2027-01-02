/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A row of LEDs that measures light while it is dark: a device of the kind Light.row.  It is
 * an output pin, and beside that the port times how soon light empties its LEDs.  The state
 * of an entry is its pin's number, and a board's table has one such entry.
 */

#ifndef SMLM_LIGHT_H
#define	SMLM_LIGHT_H

#include "light_port.h"
#include "pins.h"
#include "smlm_kind_Light_row.h"

extern smlm_kinds_calls_Light_row_t smlm_light_calls;
smlm_device_configure_t	smlm_light_configure;
smlm_device_reset_t	smlm_light_reset;
extern const uint8_t	smlm_light_every_end[SMLM_KINDS_ENDS_Light_row];

/*
 * The unit's number, the unit and the entry of a row ROW(id, printed, pin) of a list.  The unit
 * is not that of the output of the same pin, so that a program has one of the two.
 */
#define	SMLM_LIGHT_UNIT_NUMBER(id, printed, pin)	SMLM_LIGHT_UNIT_##id,
#define	SMLM_LIGHT_UNIT(id, printed, pin)				\
	[SMLM_LIGHT_UNIT_##id] = {					\
	    .pins = (const uint16_t[]){ (pin) }, .pin_count = 1 },
#define	SMLM_LIGHT_ENTRY(id, printed, pin)				\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Light_row],		\
	    .calls = smlm_light_calls, .reset = smlm_light_reset,	\
	    .state = SMLM_NUMBER_STATE(SMLM_PIN_CHECKED(pin)),		\
	    .configure = smlm_light_configure, .name = (printed),	\
	    .ends = smlm_light_every_end,				\
	    .end_count = SMLM_KINDS_ENDS_Light_row,			\
	    .unit = SMLM_LIGHT_UNIT_##id, .places = 1 },

#endif /* !SMLM_LIGHT_H */
