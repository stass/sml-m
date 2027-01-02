/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Between the driver of pads that feel a finger (touch.h) and a port: what the port gives it,
 * and what the port calls.  A port's file that knows no kind of device includes this alone.
 */

#ifndef SMLM_TOUCH_PORT_H
#define	SMLM_TOUCH_PORT_H

#include <stdbool.h>
#include <stdint.h>

enum {
	SMLM_TOUCH_TURNS = 4,		/* in a round, which is as many pads as a board has */
	SMLM_TOUCH_STEPS_A_SECOND = 32768,
	SMLM_TOUCH_TURN = 74,		/* steps, 2.3 ms */
	SMLM_TOUCH_LOOKS = 3		/* that have to agree */
};

/*
 * The port's side.  None of these waits or calls the driver.
 *
 * smlm_touch_pins has the pin of each turn, by pins.h, and 0 in a turn that no entry has.
 *
 * smlm_touch_rest leaves a pad that nothing drives, reads or times.
 *
 * smlm_touch_pull drives a pad low.
 *
 * smlm_touch_let_go drives it no longer, and has the hardware time it from now on.  Only one
 * pad is timed at once.
 *
 * smlm_touch_is_up answers whether the pad that was let go last is high, before it rests.  The
 * time is then the steps that it took, each of a second's SMLM_TOUCH_STEPS_A_SECOND, and 0 of
 * one that was high at once; of one that is not up it is the steps since it was let go, or 0
 * where the hardware was wanted for something else and did not time it.  No handler that is
 * late makes it longer.
 *
 * smlm_touch_is_ready answers, behind that pad's rest, whether the hardware can time the next
 * one: it may be busy with that pad's edge for some steps.  Behind a turn in which no pad was
 * let go it is ready.
 *
 * smlm_touch_take_turns has smlm_touch_next called once in each SMLM_TOUCH_TURN steps, or
 * stops that.  It may be asked for what is so already.
 *
 * smlm_touch_lock keeps that call out until smlm_touch_unlock, which takes what the lock gave.
 * The others are called under it, or from that call.
 */
extern const uint8_t	smlm_touch_pins[SMLM_TOUCH_TURNS];
void			smlm_touch_rest(uint32_t pin);
void			smlm_touch_pull(uint32_t pin);
void			smlm_touch_let_go(uint32_t pin);
[[nodiscard]] bool	smlm_touch_is_up(uint32_t *time);
[[nodiscard]] bool	smlm_touch_is_ready(void);
void			smlm_touch_take_turns(bool takes);
[[nodiscard]] uint32_t	smlm_touch_lock(void);
void			smlm_touch_unlock(uint32_t before);

/*
 * The handler's side: a turn is over and the next one begins.  It answers whether a pad
 * signaled, which the port's doorbell is to be rung for.
 */
[[nodiscard]] bool	smlm_touch_next(void);

#endif /* !SMLM_TOUCH_PORT_H */
