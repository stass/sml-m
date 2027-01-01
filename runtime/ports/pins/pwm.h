/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * PWM outputs on every port: the one driver of the kind Pwm.output, the three
 * functions that a port gives it, and the entry of a board's table.  An output's
 * counter serves no other output meanwhile: the unit of its entry has the counter
 * among its pins.
 */

#ifndef SMLM_PWM_H
#define	SMLM_PWM_H

#include <stdbool.h>
#include <stdint.h>

#include "pins.h"
#include "smlm_kind_Pwm_output.h"

/*
 * What begins an output's place on a port that keeps something for each output that
 * is bound: the port's struct, all else in it zero at first, whose size the entry
 * states as the place's storage.
 */
typedef struct smlm_pwm_place {
	uint8_t	pad;
} smlm_pwm_place_t;
static_assert(SMLM_PINS <= UINT8_MAX + 1, "a pad's number in a place");

/*
 * The port's side, called on the engine's thread alone.  An output is handed as its
 * place, or on a port that keeps nothing there as SMLM_NUMBER_STATE of its pad.
 *
 * smlm_pwm_release leaves the pad as smlm_pin_release does and its counter
 * ready, whatever either held.  It leaves so every other pad that the counter
 * still reaches, which an engine that is gone held.  It comes before the other
 * two.  smlm_pwm_level
 * ends the wave and drives the pad at the level.
 *
 * smlm_pwm_wave gives the pad the wave of the nearest period and high time that
 * the counter makes, both in nanoseconds, high being at most period; a high time
 * of 0 is the pad held low and one of the period the pad held high.  It takes
 * effect at the end of the running wave's period, and no pulse has another width
 * than the old wave's or the new one's.  False, with nothing changed, for a period
 * that the counter does not make, and for a high time between the two ends that
 * it would round to either.
 */
void		smlm_pwm_release(void *output);
void		smlm_pwm_level(void *output, bool high);
[[nodiscard]] bool	smlm_pwm_wave(void *output, uint32_t period,
			    uint32_t high);

/* The driver, whose entries' own state is the number of the pad. */
extern smlm_kinds_calls_Pwm_output_t smlm_pwm_calls;
smlm_device_configure_t		smlm_pwm_configure;
smlm_device_reset_t		smlm_pwm_reset;

/* Every end policy of the kind: a counter runs on with no work of the driver. */
extern const uint8_t	smlm_pwm_every_end[SMLM_KINDS_ENDS_Pwm_output];

/*
 * A row of a list of output pins as a PWM output: the unit's number, and the entry.
 * How many bytes its place has, 0 where the port keeps nothing there, is the port's to
 * say, which makes its own entries of this one.
 */
#define	SMLM_PWM_NUMBER(id, printed, pad)	SMLM_PWM_UNIT_##id,

#define	SMLM_PWM_ENTRY_WITH(place_size, id, printed, pad)		\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Pwm_output],	\
	    .calls = smlm_pwm_calls, .reset = smlm_pwm_reset,		\
	    .state = SMLM_NUMBER_STATE(SMLM_PIN_CHECKED(pad)),		\
	    .configure = smlm_pwm_configure, .name = (printed),		\
	    .ends = smlm_pwm_every_end,					\
	    .end_count = SMLM_KINDS_ENDS_Pwm_output,			\
	    .unit = SMLM_PWM_UNIT_##id, .places = 1,			\
	    .storage = { .fixed = (place_size) } },

#endif /* !SMLM_PWM_H */
