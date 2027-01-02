/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Between the driver of a row of LEDs that measures light (light.h) and a port.
 *
 * The LEDs of a row that is low are charged backwards while their columns are high.  Let go
 * of, the row comes up as light empties them.  A board has one such row.
 */

#ifndef SMLM_LIGHT_PORT_H
#define	SMLM_LIGHT_PORT_H

#include <stdbool.h>
#include <stdint.h>

enum {
	SMLM_LIGHT_STEPS_A_SECOND = 32768,
	/* Steps of a measurement, 16.6 ms: two half-waves of a supply of 60 Hz, as a lamp may
	 * follow. */
	SMLM_LIGHT_MOST = 544
};

/*
 * The port's side.
 *
 * smlm_light_begin takes a pad that is driven low, drives it no longer and has the hardware
 * time it, in the place of what was timed before.  It takes up to a few steps itself.
 *
 * smlm_light_is_over answers whether the pad was high or has had SMLM_LIGHT_MOST steps.  The
 * time is then the steps that it took, and SMLM_LIGHT_MOST of one that took as many or more.
 * No handler or caller that is late makes it longer.  Once it has answered so the pad is low
 * again, and it answers the same until the next begin or forget.
 *
 * smlm_light_forget ends what goes on, and leaves nothing to answer.  The pad is low again
 * if it was timed, and as it was if not.
 */
void			smlm_light_begin(uint32_t pin);
[[nodiscard]] bool	smlm_light_is_over(uint32_t *time);
void			smlm_light_forget(void);

#endif /* !SMLM_LIGHT_PORT_H */
