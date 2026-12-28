/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's temperature, from a board's table through the driver and the glue, over
 * a fake of Zephyr's sensor interface: every reading of the sensor in thousandths of
 * a degree, and that no call outlasts its time, whatever the sensor does.  The fake's
 * thread runs a measurement to its end once the engine thread has held the processor
 * for the sensor's time: before that Zephyr's call waits.
 */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "fake_sensor.h"
#include "pins.h"
#include "smlm_zephyr.h"
#include "temperature.h"

enum {
	/* The sensor's range, in its steps of a quarter of a degree. */
	COLDEST = -40 * 4,
	WARMEST = 105 * 4,
	MEASUREMENT_US = 36,
	/* What a call takes, whatever the sensor does. */
	CALL_US = SMLM_ZEPHYR_TEMPERATURE_WAIT_US,
	LONGEST_US = 10 * CALL_US,
	NEVER_US = 1000000000,
};

const struct device smlm_fake_sensor = { 0 };

static struct {
	bool		started;
	/* What the chip has, and the interface's word on a measurement. */
	int32_t		quarters;
	int		error;
	int64_t		takes;
	/* The measurement that is under way, and the last one's. */
	struct k_work	*work;
	int64_t		ends;
	int32_t		sampled;
	uint32_t	asked;
} sensor = { .takes = MEASUREMENT_US };

static int64_t time_us, called;

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	exit(1);
}

void
k_panic(void)
{
	check(false, "no sensor", __LINE__);
	abort();
}

/* ---- the sensor and its thread ---- */

static void
pass(int64_t us)
{
	time_us += us;
	if (sensor.work == NULL || sensor.ends > time_us)
		return;
	sensor.work->handler(sensor.work);
	sensor.work = NULL;
}

void
k_work_queue_start(struct k_work_q *queue, uint8_t *stack, size_t bytes,
    int priority, const struct k_work_queue_config *config)
{
	CHECK(stack != NULL && bytes != 0 && config->name != NULL);
	/* Above the engine's thread, whose count stands still while this one runs. */
	CHECK(priority < K_LOWEST_APPLICATION_THREAD_PRIO);
	queue->priority = priority;
	sensor.started = true;
}

int
k_work_submit_to_queue(struct k_work_q *queue, struct k_work *work)
{
	CHECK(sensor.started && queue != NULL);
	if (sensor.work != NULL)
		check(false, "asked beside another", __LINE__);
	sensor.work = work;
	sensor.ends = time_us + sensor.takes;
	sensor.asked++;
	return (1);
}

int
k_work_busy_get(const struct k_work *work)
{
	return (sensor.work == work);
}

int
sensor_sample_fetch_chan(const struct device *dev, enum sensor_channel channel)
{
	CHECK(dev == &smlm_fake_sensor && channel == SENSOR_CHAN_DIE_TEMP);
	if (sensor.error == 0)
		sensor.sampled = sensor.quarters;
	return (sensor.error);
}

int
sensor_channel_get(const struct device *dev, enum sensor_channel channel,
    struct sensor_value *value)
{
	CHECK(dev == &smlm_fake_sensor && channel == SENSOR_CHAN_DIE_TEMP);
	*value = (struct sensor_value){ .val1 = sensor.sampled / 4,
	    .val2 = sensor.sampled % 4 * 250000 };
	return (0);
}

void
k_busy_wait(uint32_t us)
{
	pass(us);
	if (time_us - called > LONGEST_US)
		check(false, "a wait for good", __LINE__);
}

/* ---- the cases ---- */

/* The table's one entry of the kind. */
static const smlm_device_t *
thermometer(void)
{
	const smlm_device_t *found = NULL;

	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *device = &smlm_board.devices[i];

		if (device->kind !=
		    &smlm_kinds_table[SMLM_KINDS_KIND_Temperature_sensor])
			continue;
		CHECK(found == NULL);
		found = device;
	}
	CHECK(found != NULL && strcmp(found->name, "TEMPERATURE") == 0);
	CHECK(smlm_board.units[found->unit].pin_count == 0);
	return (found);
}

static int32_t
read_temperature(void)
{
	const smlm_device_t *device = thermometer();

	called = time_us;
	return ((int32_t)(uint32_t)device->calls[
	    SMLM_KINDS_OPERATION_Temperature_sensor_read](device->state, 0, 0, 0));
}

/* Neither a claim nor an end measures. */
static void
test_claim(void)
{
	const smlm_device_t *device = thermometer();

	device->configure(device->state, NULL, NULL, NULL, NULL,
	    SMLM_KINDS_END_Temperature_sensor_release);
	device->reset(device->state, SMLM_KINDS_END_Temperature_sensor_release);
	CHECK(sensor.asked == 0 && time_us == 0);
}

/* Every step of the sensor's range, in one measurement for each call. */
static void
test_range(void)
{
	for (int32_t quarters = COLDEST; quarters <= WARMEST; quarters++) {
		const uint32_t before = sensor.asked;
		const int64_t from = time_us;

		sensor.quarters = quarters;
		CHECK(read_temperature() == quarters * 250);
		CHECK(sensor.asked == before + 1 && time_us == from + CALL_US);
	}
	sensor.quarters = COLDEST;
	CHECK(read_temperature() == -40000);
	sensor.quarters = WARMEST;
	CHECK(read_temperature() == 105000);
}

/*
 * A measurement that outlasts its call answers no temperature at the call's time, and
 * every other none at once, with none asked for, until it has ended.  Its result is
 * no later call's.
 */
static void
test_outlasting(void)
{
	static const int64_t takes[] = { NEVER_US, 10 * CALL_US, CALL_US + 1 };

	for (uint32_t i = 0; i < ARRAY_SIZE(takes); i++) {
		const uint32_t before = sensor.asked;
		int64_t from = time_us;

		sensor.quarters = WARMEST;
		sensor.takes = takes[i];
		CHECK(read_temperature() == SMLM_TEMPERATURE_NONE);
		CHECK(time_us == from + CALL_US);
		from = time_us;
		for (uint32_t k = 0; k < 100; k++)
			CHECK(read_temperature() == SMLM_TEMPERATURE_NONE);
		CHECK(time_us == from && sensor.asked == before + 1);
		pass(takes[i]);
		sensor.quarters = COLDEST;
		sensor.takes = MEASUREMENT_US;
		CHECK(read_temperature() == -40000);
		CHECK(sensor.asked == before + 2);
	}
	/* The last that is in time. */
	sensor.takes = CALL_US;
	CHECK(read_temperature() == -40000);
	sensor.takes = MEASUREMENT_US;
}

/* One that Zephyr's driver gives up is no temperature, and not the one before it. */
static void
test_failed(void)
{
	sensor.quarters = WARMEST;
	CHECK(read_temperature() == 105000);
	sensor.error = -EAGAIN;
	CHECK(read_temperature() == SMLM_TEMPERATURE_NONE);
	sensor.error = 0;
	CHECK(read_temperature() == 105000);
}

/* No pin of this test changes. */
void
smlm_zephyr_doorbell_ring(void)
{
	abort();
}

int
main(void)
{
	CHECK(smlm_fake_init() == 0);
	test_claim();
	test_range();
	test_outlasting();
	test_failed();
	return (0);
}
