/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chips of the screens that the runners' part on an I2C bus plays (runner_sensor.h):
 * each is the SSD1306 of ports/page/ssd1306.h.
 *
 * Two first bytes that the chip does not have are the test's: RUNNER_GLASS, with a
 * page and a column behind it, is answered with what a person sees from there on, eight
 * dots in a byte, the upper one lowest; and RUNNER_POWER_CUT takes the power away and
 * gives it back.
 */

#ifndef SMLM_RUNNER_SCREEN_H
#define SMLM_RUNNER_SCREEN_H

#include <stdint.h>

enum { RUNNER_GLASS = 0xf1, RUNNER_POWER_CUT = 0xf2 };

/* There are so many screens, and each function is told which one it is about. */
enum { RUNNER_SCREENS = 2 };

void	runner_screen_power_on(uint32_t which);

/*
 * One whole exchange: the bytes sent, and the wanted bytes of the reply, which may go
 * where those were.
 */
void	runner_screen_exchange(uint32_t which, const uint8_t *sent,
	    uint32_t count, uint8_t *reply, uint32_t wanted);

#endif /* !SMLM_RUNNER_SCREEN_H */
