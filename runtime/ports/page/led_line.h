/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The data line of the program's strip of color LEDs: the generator of the board's table
 * for the driver of color LEDs (ports/pins/color_led.h), with the strip on it.  A frame is
 * out for as long as a wire takes for it and its latch time.  No interrupt tells its end:
 * the board looks for it before each run.  There is one line, so the table of a drawn
 * board may have one generator.
 */

#ifndef SMLM_PAGE_LED_LINE_H
#define	SMLM_PAGE_LED_LINE_H

#include <stdint.h>

/* When the frame that is out ends, in microseconds, or SMLM_NEVER with none out. */
uint64_t	smlm_page_led_line_due(void);

/* Tells the driver of the end of the frame that is out, if it has come by now. */
void		smlm_page_led_line_serve(uint64_t now);

/*
 * The devices of the program were reset: brings the line to its end, whatever the time,
 * and takes the strip off it.  The next frame finds a new one there, dark, as long and
 * with its bytes in the order that the driver has from the project file.
 */
void		smlm_page_led_line_end(void);

/* The colors that the strip shows at the time now (strip.h). */
const uint8_t	*smlm_page_led_line_colors(uint64_t now);

#endif /* !SMLM_PAGE_LED_LINE_H */
