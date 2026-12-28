/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The board's own test of the serial line (test_line_board.c) on a host, over the model
 * of the controller: what it says a good line does is said of a good line here, before
 * anybody runs it on a board.  Time goes on as the test looks at the clock, and what the
 * transmitter sends arrives at the receiver.  One run of the test, and its verdict is the
 * program's.  What only the pads do is not here: a byte made by hand simply arrives.
 *
 *   zephyr_line_board [counted]
 *
 * With counted the controller counts a damaged byte.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fake_kernel.h"
#include "smlm_zephyr.h"
#include "test_line_pad.h"
#include "test_beacon.h"
#include "uarte_model.h"

/* A look at the clock takes a tick of it. */
enum { TICK_HZ = 32768 };

static uint64_t ticks;
static uint64_t owed;		/* of the wire's time, in ticks times the speed */

/* The wire goes on by the bytes that a tick has room for. */
uint64_t
smlm_zephyr_now(void)
{
	uint8_t byte;

	owed += uarte_model_baud();
	while (uarte_model_on() && owed >= 10 * TICK_HZ) {
		owed -= 10 * TICK_HZ;
		if (uarte_model_leave(&byte))
			uarte_model_arrive(byte);
		else
			uarte_model_pass(1);
	}
	return (ticks++);
}

void
smlm_zephyr_put(char byte)
{
	static char said[256];
	static size_t count;

	putchar(byte);
	said[count++] = byte;
	if (byte != '\n' && count < sizeof(said) - 1)
		return;
	said[count] = '\0';
	count = 0;
	if (strstr(said, "serial line: PASSED") != NULL)
		exit(EXIT_SUCCESS);
	if (strstr(said, "serial line: FAILED") != NULL)
		exit(EXIT_FAILURE);
}

void
smlm_zephyr_doorbell_ring(void)
{
}

void
smlm_test_line_join(uint32_t pad)
{
	if (uarte_model_pad(true) != pad || uarte_model_pad(false) != pad)
		abort();
}

uint32_t
smlm_test_line_damage(uint32_t pad, uint32_t heard, uint32_t baud)
{
	if (uarte_model_pad(true) != heard || uarte_model_pad(false) == pad ||
	    uarte_model_baud() != baud)
		abort();
	uarte_model_arrive('a');
	uarte_model_arrive('b');
	uarte_model_damage();
	uarte_model_pass(2);
	return (0);
}

void
smlm_test_beacon(void)
{
}

int
main(int argc, char *argv[])
{
	(void)argv;
	uarte_model_reset(argc > 1);
	if (smlm_fake_init() != 0)
		return (EXIT_FAILURE);
	smlm_zephyr_main();
}
