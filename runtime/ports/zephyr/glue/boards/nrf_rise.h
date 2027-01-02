/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The one timer of pads that come up, on a board with an nRF52: of pads that feel a finger
 * (nrf_touch.c), and of a row of LEDs that measures light (light_port.h), which goes first.
 * Every call but the light's own is under a lock of the interrupts.
 */

#ifndef SMLM_NRF_RISE_H
#define	SMLM_NRF_RISE_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Whether the timer can be started: light is not being measured, and no stop that came
 * before can undo the start.
 */
[[nodiscard]] bool	smlm_rise_is_free(void);

/*
 * Starts the counter, which takes effect some steps later, and stops it.  A pad that is high
 * within those steps of a start may leave it running.
 */
void			smlm_rise_count(void);
void			smlm_rise_stop(void);

/* Lets go of a pad that is driven low, and times it; the pad is driven again at the end. */
void			smlm_rise_begin(uint32_t pin);
void			smlm_rise_end(void);

/* Whether this is the pad that is timed: light that is measured takes the place of any. */
[[nodiscard]] bool	smlm_rise_is_of(uint32_t pin);

/* Whether that pad was high, and the steps that it took, or that have passed. */
[[nodiscard]] bool	smlm_rise_is_up(uint32_t *steps);

/* Whether the counter stands or runs for sure, behind the end of the pad timed last. */
[[nodiscard]] bool	smlm_rise_is_settled(void);

#endif /* !SMLM_NRF_RISE_H */
