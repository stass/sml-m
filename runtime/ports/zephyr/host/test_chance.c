/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The start of chance (glue/chance.c) with an entropy device that the test plays: one
 * that has its bytes, one that gathers them, one that never has any, one that stops in
 * the midst, one that fails and one that is not there.  Each must be done in time, and
 * by no call that may wait, but on the ESP32, whose driver has that call alone.
 */

#include <stdio.h>
#include <stdlib.h>

#include "fake_entropy.h"
#include "smlm_zephyr.h"

enum { LIMIT_TICKS = CONFIG_SYS_CLOCK_TICKS_PER_SEC / 100 + 1, FAILURE = -5 };

const struct device smlm_fake_entropy;

/* The bytes of the device, how many a call finds, and how many there will be. */
static const uint8_t	*bytes;
static uint32_t		 a_call, in_all;
static bool		 is_there = true, fails;

static int64_t	now, began;
static uint32_t	given;

#ifdef CONFIG_ENTROPY_ESP32_RNG
static const bool may_wait = true;
#else
static const bool may_wait = false;
#endif

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	printf("line %d: %s\n", line, text);
	exit(1);
}

int64_t
k_uptime_ticks(void)
{
	now++;
	CHECK(now <= began + LIMIT_TICKS + 3);
	return (now);
}

bool
device_is_ready(const struct device *dev)
{
	return (dev == &smlm_fake_entropy && is_there);
}

int
entropy_get_entropy(const struct device *dev, uint8_t *buffer, uint16_t length)
{
	/* A call that may wait; only the ESP32's driver has no other. */
	CHECK(may_wait);
	CHECK(device_is_ready(dev));
	if (fails)
		return (FAILURE);
	for (uint16_t i = 0; i < length; i++)
		buffer[i] = bytes[i];
	return (0);
}

int
entropy_get_entropy_isr(const struct device *dev, uint8_t *buffer,
    uint16_t length, uint32_t flags)
{
	uint16_t count = 0;

	CHECK(device_is_ready(dev) && flags == 0);
	if (fails)
		return (FAILURE);
	while (count < length && count < a_call && given < in_all)
		buffer[count++] = bytes[given++];
	return (count);
}

/* The generator of a chip that is asked itself: it must be on for a read, and off after. */
static bool on;

void
smlm_zephyr_generator_start(void)
{
	on = true;
}

int
smlm_zephyr_generator_read(uint8_t *to, uint16_t room)
{
	CHECK(on);
	return (entropy_get_entropy_isr(&smlm_fake_entropy, to, room, 0));
}

void
smlm_zephyr_generator_stop(void)
{
	on = false;
}

static uint32_t
start_of(const char *answer, uint32_t found, uint32_t gathered)
{
	uint32_t start;

	bytes = (const uint8_t *)answer;
	a_call = found;
	in_all = gathered;
	given = 0;
	began = now;
	start = smlm_zephyr_chance();
	CHECK(!on);
	return (start);
}

int
main(void)
{
	CHECK(start_of("\1\2\3\4", 4, 4) == 0x04030201);
	CHECK(start_of("\1\2\3\4", 4, 4) == 0x04030201);
	CHECK(start_of("\1\2\3\204", 4, 4) == 0x84030201);
#ifndef CONFIG_ENTROPY_ESP32_RNG
	CHECK(start_of("\1\2\3\4", 1, 4) == 0x04030201);
	CHECK(start_of("\1\2\3\4", 4, 0) == SMLM_ZEPHYR_CHANCE_STATED);
	CHECK(start_of("\1\2\3\4", 4, 3) == SMLM_ZEPHYR_CHANCE_STATED);
#endif
	fails = true;
	CHECK(start_of("\1\2\3\4", 4, 4) == SMLM_ZEPHYR_CHANCE_STATED);
	fails = false;
#ifndef CONFIG_SOC_SERIES_NRF54L
	is_there = false;
	CHECK(start_of("\1\2\3\4", 4, 4) == SMLM_ZEPHYR_CHANCE_STATED);
#endif
	return (0);
}
