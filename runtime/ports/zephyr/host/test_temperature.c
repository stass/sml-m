/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's temperature, from a board's table through the driver and the glue, over
 * a fake of Zephyr's sensor interface: every reading of the sensor in thousandths of
 * a degree, and that no call outlasts its time, whatever the sensor does; and that an
 * engine's memory is the thread's until the port is quiet and never afterwards.
 *
 * The driver's thread is one of the host's, and one of the two runs at a time: the
 * driver's from the instant that something wakes it, the engine's while that one
 * waits, for a semaphore or in Zephyr's call for the sensor's time to pass.
 */

#include <errno.h>
#include <pthread.h>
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
	/* What the chip has, and the interface's word on a measurement. */
	int32_t		quarters;
	int		error;
	int64_t		takes;
	/* The last measurement's value, and how many there were. */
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

/* ---- the driver's thread ---- */

/* What the kernel keeps while a thread is, in memory that the thread's maker gave. */
static struct {
	pthread_mutex_t	mutex;
	pthread_cond_t	changed;
	pthread_t	thread;
	struct k_thread	*record;
	void		*argument;
	bool		lives;
	bool		runs;		/* and the engine's thread waits */
	/* What it waits for, and when that comes by itself. */
	const struct k_sem *sem;
	int64_t		wakes_at;
} worker = { .mutex = PTHREAD_MUTEX_INITIALIZER,
    .changed = PTHREAD_COND_INITIALIZER };
static uint32_t rings;

static void
hand_over(bool to_worker)
{
	worker.runs = to_worker;
	pthread_cond_broadcast(&worker.changed);
	while (worker.runs == to_worker && worker.lives)
		pthread_cond_wait(&worker.changed, &worker.mutex);
}

/* The engine's thread stands still for as long as the driver's has work. */
static void
let_worker_run(void)
{
	if (worker.lives && ((worker.sem != NULL && worker.sem->count > 0) ||
	    (worker.sem == NULL && worker.wakes_at <= time_us)))
		hand_over(true);
}

static void *
run_thread(void *unused)
{
	pthread_mutex_lock(&worker.mutex);
	while (!worker.runs)
		pthread_cond_wait(&worker.changed, &worker.mutex);
	worker.record->entry(worker.argument, NULL, NULL);
	/* The kernel leaves the record last. */
	worker.record->entry = NULL;
	worker.lives = worker.runs = false;
	pthread_cond_broadcast(&worker.changed);
	pthread_mutex_unlock(&worker.mutex);
	return (unused);
}

k_tid_t
k_thread_create(struct k_thread *thread, k_thread_stack_t *stack, size_t bytes,
    k_thread_entry_t *entry, void *a, void *b, void *c, int priority,
    uint32_t options, k_timeout_t delay)
{
	CHECK(!worker.lives);
	/* Above the engine's thread, whose count stands still while this one runs. */
	CHECK(priority < K_LOWEST_APPLICATION_THREAD_PRIO);
	CHECK((uintptr_t)stack % 32 == 0 &&
	    bytes == CONFIG_SMLMICRO_TEMPERATURE_STACK_BYTES);
	CHECK(b == NULL && c == NULL && options == 0 && delay.ticks == -1);
	memset(stack, 0xAA, bytes);
	*thread = (struct k_thread){ .entry = entry, .priority = priority };
	worker.record = thread;
	worker.argument = a;
	return (thread);
}

int
k_thread_name_set(k_tid_t thread, const char *name)
{
	CHECK(thread == worker.record && strcmp(name, "temperature") == 0);
	return (0);
}

void
k_thread_start(k_tid_t thread)
{
	CHECK(thread == worker.record);
	worker.lives = true;
	CHECK(pthread_create(&worker.thread, NULL, run_thread, NULL) == 0);
	CHECK(pthread_detach(worker.thread) == 0);
	hand_over(true);
}

int
k_sem_init(struct k_sem *sem, unsigned int initial, unsigned int limit)
{
	*sem = (struct k_sem){ .count = initial, .limit = limit };
	return (0);
}

void
k_sem_give(struct k_sem *sem)
{
	if (sem->count < sem->limit)
		sem->count++;
	let_worker_run();
}

int
k_sem_take(struct k_sem *sem, k_timeout_t timeout)
{
	CHECK(timeout.ticks == -1);
	worker.sem = sem;
	while (sem->count == 0)
		hand_over(false);
	worker.sem = NULL;
	sem->count--;
	return (0);
}

/* What waits for the port's quiet looks at it then. */
void
smlm_zephyr_doorbell_ring(void)
{
	CHECK(smlm_zephyr_temperature_quiet());
	rings++;
}

/* ---- the sensor ---- */

static void
pass(int64_t us)
{
	time_us += us;
	let_worker_run();
}

int
sensor_sample_fetch_chan(const struct device *dev, enum sensor_channel channel)
{
	CHECK(dev == &smlm_fake_sensor && channel == SENSOR_CHAN_DIE_TEMP);
	sensor.asked++;
	worker.wakes_at = time_us + sensor.takes;
	while (time_us < worker.wakes_at)
		hand_over(false);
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

/* Memory that an engine reserves for the sensor, aligned to 8 and to no more. */
enum { MARK = 0xA5 };
typedef struct arena {
	alignas(32) uint8_t	before[8];
	uint8_t			place[SMLM_ZEPHYR_TEMPERATURE_PLACE];
	uint8_t			behind[8];
} arena_t;
static arena_t arenas[2];
static arena_t *arena = &arenas[0];

static bool
marked(const uint8_t *bytes, size_t count)
{
	for (size_t i = 0; i < count; i++)
		if (bytes[i] != MARK)
			return (false);
	return (true);
}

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
	    SMLM_KINDS_OPERATION_Temperature_sensor_read](arena->place, 0, 0, 0));
}

/* The next engine's life begins, in the other memory. */
static void
begin(void)
{
	const smlm_device_t *device = thermometer();

	arena = &arenas[arena == &arenas[0]];
	memset(arena, MARK, sizeof(*arena));
	CHECK(device->storage.fixed == sizeof(arena->place));
	memset(arena->place, 0, device->storage.fixed);
	device->configure(device->state, NULL, arena->place, NULL, NULL,
	    SMLM_KINDS_END_Temperature_sensor_release);
}

/* The holder and the engine end, and the port is made quiet. */
static void
give_up(void)
{
	const smlm_device_t *device = thermometer();

	device->reset(arena->place, SMLM_KINDS_END_Temperature_sensor_release);
	smlm_zephyr_temperature_quiesce();
}

/* The port is quiet, and the memory is someone else's from here. */
static void
hand_on(void)
{
	CHECK(smlm_zephyr_temperature_quiet());
	CHECK(marked(arena->before, sizeof(arena->before)) &&
	    marked(arena->behind, sizeof(arena->behind)));
	memset(arena, MARK, sizeof(*arena));
}

/* A port that never had an engine is quiet.  Neither a claim nor an end measures. */
static void
test_claim(void)
{
	CHECK(smlm_zephyr_temperature_quiet());
	smlm_zephyr_temperature_quiesce();
	CHECK(smlm_zephyr_temperature_quiet());
	begin();
	CHECK(!smlm_zephyr_temperature_quiet());
	thermometer()->reset(arena->place,
	    SMLM_KINDS_END_Temperature_sensor_release);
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

/*
 * Engines that follow one another, each in other memory than the one before: one is
 * given up while nothing is measured, and one while a measurement outlasts its call,
 * whose thread has the memory until the sensor has ended.  Behind that no byte of it
 * is touched, whatever the next engine does.
 */
static void
test_given_up(void)
{
	sensor.quarters = COLDEST;
	for (uint32_t i = 0; i < 4; i++) {
		const bool outlasts = i % 2 != 0;
		const uint32_t rang = rings;

		if (outlasts) {
			sensor.takes = 10 * CALL_US;
			CHECK(read_temperature() == SMLM_TEMPERATURE_NONE);
		}
		give_up();
		if (outlasts) {
			CHECK(!smlm_zephyr_temperature_quiet());
			smlm_zephyr_temperature_quiesce();
			pass(CALL_US);
			CHECK(!smlm_zephyr_temperature_quiet() && rings == rang);
			pass(10 * CALL_US);
			sensor.takes = MEASUREMENT_US;
		}
		CHECK(rings == rang + 1);
		hand_on();
		begin();
		CHECK(read_temperature() == -40000);
		pass(10 * CALL_US);
		CHECK(read_temperature() == -40000);
		CHECK(marked((const uint8_t *)&arenas[arena == &arenas[0]],
		    sizeof(arena_t)));
	}
	give_up();
	hand_on();
}

int
main(void)
{
	pthread_mutex_lock(&worker.mutex);
	CHECK(smlm_fake_init() == 0);
	test_claim();
	test_range();
	test_outlasting();
	test_failed();
	test_given_up();
	pthread_mutex_unlock(&worker.mutex);
	return (0);
}
