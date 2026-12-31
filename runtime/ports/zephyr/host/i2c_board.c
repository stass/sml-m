/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The board's own test of its sensors' bus (test_i2c_board.c) over the model of the
 * controller, with an accelerometer that answers by the bus's clock.
 *
 *   zephyr_i2c_board [unstopped]
 *
 * With unstopped no stop that is asked for is ever made, so the driver takes the controller
 * off the bus, and the sensor holds the data line in the middle of a byte.
 */

#include <stdlib.h>

#include "board.h"
#include "board_idle.h"
#include "fake_twim.h"
#include "i2c_model.h"
#include "smlm_zephyr.h"
#include "test_beacon.h"

enum {
	BYTE_US = 90,		/* nine bits at 100 kHz */
	STOP_US = 100,
	CLOCKS_HELD = 5,	/* until a sensor that was cut off lets go */
	REGISTERS = 64,
	NAME = 0x0f,
	FROM = 0x7f		/* what of its first byte is a register */
};

static uint8_t registers[REGISTERS] = { [NAME] = 0x33 };
static bool unstopped;

static struct {
	bool		at_work;	/* a transfer that has not ended for the sensor */
	uint32_t	begins;		/* those that it has seen */
	uint64_t	began;
	uint64_t	stopped;	/* since when a stop is asked for, or 0 */
} sensor;

static uint32_t
us_since(uint64_t tick)
{
	return ((uint32_t)((i2c_model_now() - tick) * 1000000 / smlm_zephyr_tick_hz));
}

static void
ends(const smlm_i2c_wire_t *seen, uint32_t arrived)
{
	const uint8_t *const reply = &registers[seen->bytes[0] & FROM];

	sensor.at_work = false;
	if (arrived == seen->wanted)
		i2c_model_whole(0, reply);
	else
		i2c_model_stop(0, reply, arrived);
}

static void
play(void)
{
	smlm_i2c_wire_t seen;
	uint32_t through, before, arrived;

	if (!i2c_model_at_work(0, &seen)) {
		if (sensor.at_work)
			wires[0].data_held = CLOCKS_HELD;
		sensor.at_work = false;
		return;
	}
	if (seen.address != SMLM_ZEPHYR_ACCELEROMETER)
		abort();
	if (sensor.begins != wires[0].begins) {
		sensor.at_work = true;
		sensor.begins = wires[0].begins;
		sensor.began = i2c_model_now();
		sensor.stopped = 0;
	}
	/* The address goes in front of the bytes of each way. */
	through = us_since(sensor.began) / BYTE_US;
	before = 1 + seen.count + 1;
	arrived = through > before ? through - before : 0;
	if (arrived >= seen.wanted) {
		ends(&seen, seen.wanted);
		return;
	}
	if (!fake_twims[0].stopping)
		return;
	if (sensor.stopped == 0)
		sensor.stopped = i2c_model_now();
	if (!unstopped && us_since(sensor.stopped) >= STOP_US)
		ends(&seen, arrived);
}

void
smlm_test_beacon(void)
{
}

int
main(int argc, char *argv[])
{
	(void)argv;
	unstopped = argc > 1;
	if (smlm_fake_init() != 0)
		return (EXIT_FAILURE);
	i2c_model_reset();
	i2c_model_rung = board_idle_rung;
	i2c_model_plays = play;
	smlm_zephyr_main();
}
