/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the serial line's test on a board needs of the chip beside the driver
 * (firmware/serial/line_pad.c), under the runtime's compiler and Zephyr's both.
 */

#ifndef SMLM_ZEPHYR_TEST_LINE_PAD_H
#define	SMLM_ZEPHYR_TEST_LINE_PAD_H

#include <stdint.h>

/* The pad, on which both halves are configured, is heard by the one that receives. */
void	smlm_test_line_join(uint32_t pad);

/*
 * Sends on the pad, by hand and with interrupts masked, two whole bytes and one whose
 * stop bit is missing, to a receiver that listens on heard, which may be the same pad.
 * It is an input with its pull-up afterwards.  Answers the level that the pad of the
 * receiver had in the middle of the first start bit, which is to be 0.
 */
uint32_t	smlm_test_line_damage(uint32_t pad, uint32_t heard, uint32_t baud);

/*
 * Sends count bytes on the pad by hand, as a plain output, while no controller has it: a
 * line on which bytes come that are for nobody.  Afterwards it is an input with its pull-up.
 * Answers as above.
 */
uint32_t	smlm_test_line_strays(uint32_t pad, uint32_t heard, uint32_t count,
		    uint32_t baud);

#endif /* !SMLM_ZEPHYR_TEST_LINE_PAD_H */
