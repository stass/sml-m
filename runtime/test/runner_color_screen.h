/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The runners' color screen, which an image asks for by a part on SPI whose select is
 * RUNNER_SCREEN_SELECT; the output RUNNER_SCREEN_LINE is its data or command line.  Its
 * chip is st7789_model.h's, to which a line that changes while an exchange is on the wire
 * is also a use that its sheet leaves open.
 *
 * Three commands that the chip does not have are the test's:
 * RUNNER_COLOR_GLASS, with a column and the two bytes of a row of the memory behind it, is
 * answered with 1 where the screen is lit and 0 where it is dark, and then with the dots
 * from that place to the right as they are seen, two bytes each, black where it is dark;
 * RUNNER_COLOR_POWER_CUT takes the power away and gives it back; and RUNNER_COLOR_FATES
 * says what becomes of the exchanges behind it (runner_sensor.h), of which this bus has
 * FATE_WHOLE, FATE_LATE and FATE_BUS_FAILED.  Of an exchange that fails the chip takes
 * all but the last byte.
 */

#ifndef SMLM_RUNNER_COLOR_SCREEN_H
#define SMLM_RUNNER_COLOR_SCREEN_H

#include "runner_devices.h"
#include "smlmicro.h"

#define	RUNNER_SCREEN_SELECT	"SCREEN_CS"
#define	RUNNER_SCREEN_LINE	"SCREEN_DC"

enum {
	RUNNER_COLOR_FATES = 0xf0,
	RUNNER_COLOR_GLASS,
	RUNNER_COLOR_POWER_CUT
};

extern const smlm_scope_t runner_color_screen_scopes[];

/* The state of the image's one such screen, held by the device that held is. */
void	*runner_color_screen_of(const runner_device_state_t *held);

/* The device's reset. */
void	 runner_color_screen_reset(void *state, uint32_t end);

/* The level of the data or command line from now on. */
void	 runner_color_screen_line(bool high);

#endif /* !SMLM_RUNNER_COLOR_SCREEN_H */
