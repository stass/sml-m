/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio driver's advertising, from its entry in a board's table to a fake of
 * Zephyr's Bluetooth host: what is on the air for every board of the specification,
 * and for one without a name of its own; the updates that a program and its reset
 * make, with one of them under way in the fake; those that the fake refuses, at each
 * step of Zephyr's; and the driver's thread, which goes on with the engine's held.
 *
 * The driver's thread is one of the host's, and it and the test, which is the
 * engine's thread, take turns: the driver's runs until it sleeps or the fake holds
 * it inside of a call.  As the higher of the two it also runs as soon as the
 * engine's wakes it.  Each case, and each board, is a process of its own, as the
 * driver is started once in a boot.
 */

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "bluetooth.h"
#include "fake_bluetooth.h"
#include "smlm_advertisement_vectors.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))
#define	CHECK(condition)	check((condition), #condition, __LINE__)

/* The case that runs, for the message of a failed check. */
static const char *running;

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "FAIL %s: line %d: %s\n", running, line, text);
	_exit(1);
}

/* ---- the two threads ---- */

static struct {
	pthread_mutex_t	mutex;
	pthread_cond_t	changed;
	pthread_t	thread;
	bool		started;
	bool		runs;		/* the driver's, or else the engine's */
	bool		ended;
	bool		sleeps;
	int64_t		wakes_at;	/* a sleep's tick, or -1 for none */
} driver = {
	.mutex = PTHREAD_MUTEX_INITIALIZER,
	.changed = PTHREAD_COND_INITIALIZER,
};

static bool
on_driver_thread(void)
{
	return (driver.started && pthread_equal(pthread_self(), driver.thread));
}

/* The engine's thread runs until it hands the turn back. */
static void
let_engine_run(void)
{
	driver.runs = false;
	pthread_cond_broadcast(&driver.changed);
	while (!driver.runs)
		pthread_cond_wait(&driver.changed, &driver.mutex);
}

/* The driver's thread runs until it sleeps, is held or has ended. */
static void
let_driver_run(void)
{
	if (!driver.started || driver.ended)
		return;
	driver.runs = true;
	pthread_cond_broadcast(&driver.changed);
	while (driver.runs)
		pthread_cond_wait(&driver.changed, &driver.mutex);
}

/* ---- the kernel ---- */

static int64_t ticks;
static uint32_t scheduler_held;

static void *
run_thread(void *argument)
{
	const struct k_thread *thread = argument;

	pthread_mutex_lock(&driver.mutex);
	while (!driver.runs)
		pthread_cond_wait(&driver.changed, &driver.mutex);
	thread->entry(NULL, NULL, NULL);
	driver.ended = true;
	driver.runs = false;
	pthread_cond_broadcast(&driver.changed);
	pthread_mutex_unlock(&driver.mutex);
	return (NULL);
}

/* Above the engine's thread and below each of Zephyr's, and not before now. */
void
k_thread_start(k_tid_t thread)
{
	CHECK(!driver.started && thread->delay_ms == SYS_FOREVER_MS);
	CHECK(thread->priority == K_LOWEST_APPLICATION_THREAD_PRIO - 1);
	CHECK(pthread_create(&driver.thread, NULL, run_thread, thread) == 0);
	driver.started = true;
	let_driver_run();
}

void
k_sched_lock(void)
{
	scheduler_held++;
}

void
k_sched_unlock(void)
{
	CHECK(scheduler_held > 0);
	scheduler_held--;
}

void
k_sem_give(struct k_sem *sem)
{
	if (sem->count < sem->limit)
		sem->count++;
	CHECK(scheduler_held == 0);
	if (!on_driver_thread() && driver.sleeps)
		let_driver_run();
}

int
k_sem_take(struct k_sem *sem, k_timeout_t timeout)
{
	CHECK(on_driver_thread() && scheduler_held == 0);
	driver.wakes_at = timeout.ticks == -1 ? -1 : -2 - timeout.ticks;
	driver.sleeps = true;
	while (sem->count == 0 &&
	    (driver.wakes_at == -1 || ticks < driver.wakes_at))
		let_engine_run();
	driver.sleeps = false;
	if (sem->count == 0)
		return (-EAGAIN);
	sem->count--;
	return (0);
}

int64_t
k_uptime_get(void)
{
	return (ticks * 1000 / CONFIG_SYS_CLOCK_TICKS_PER_SEC);
}

/* The time passes, and the driver's thread runs if it sleeps until then. */
static void
pass(int64_t count)
{
	ticks += count;
	let_driver_run();
}

/* ---- Zephyr's Bluetooth host ---- */

/* The steps of an update, and those that a start has before and behind them. */
enum { ADVERTISEMENT = 1, SCAN_ANSWER, PARAMETERS, ENABLE };

/* More calls than any case makes. */
enum { CALLS_MOST = 100 };

static struct {
	/* What the test wants of it. */
	int		enable_error;
	uint32_t	refuses;	/* a step, or 0 for none */
	uint32_t	holds;		/* before the step so far away, or 0 */
	/* What is on the air, and how it came there. */
	bool		ready;
	bool		advertises;
	bool		held;
	smlm_advertisement_packets_t air;
	struct bt_le_adv_param param;
	uint32_t	calls;
	uint32_t	starts;
	uint32_t	updates;
} zephyr;

/* The address 'C5:91:07:4E:3F:2A' as Zephyr keeps it. */
static const bt_addr_le_t address = {
	.type = 1,
	.a = { .val = { 0x2A, 0x3F, 0x4E, 0x07, 0x91, 0xC5 } },
};

static void
call_that_waits(void)
{
	check(on_driver_thread(), "Zephyr's host called by the engine's thread",
	    __LINE__);
	check(scheduler_held == 0, "a wait with the scheduler held", __LINE__);
	check(++zephyr.calls <= CALLS_MOST, "calls without an end", __LINE__);
}

int
bt_enable(bt_ready_cb_t ready)
{
	call_that_waits();
	CHECK(ready == NULL && !zephyr.ready);
	if (zephyr.enable_error != 0)
		return (zephyr.enable_error);
	zephyr.ready = true;
	return (0);
}

void
bt_id_get(bt_addr_le_t *addresses, size_t *count)
{
	CHECK(zephyr.ready && *count >= 1);
	addresses[0] = address;
	*count = 1;
}

/* One step, before which the fake can hold the caller, and which it can refuse. */
static bool
take_step(uint32_t step)
{
	if (zephyr.holds > 0 && --zephyr.holds == 0) {
		zephyr.held = true;
		let_engine_run();
		zephyr.held = false;
	}
	return (zephyr.refuses != step);
}

static smlm_advertisement_packet_t
joined(const struct bt_data *fields, size_t count)
{
	smlm_advertisement_packet_t packet = { 0 };

	for (size_t i = 0; i < count; i++) {
		const struct bt_data *field = &fields[i];

		check(packet.count + 2 + field->data_len <= sizeof(packet.bytes),
		    "a field that does not fit", __LINE__);
		packet.bytes[packet.count++] = (uint8_t)(field->data_len + 1);
		packet.bytes[packet.count++] = field->type;
		if (field->data_len > 0)
			memcpy(&packet.bytes[packet.count], field->data,
			    field->data_len);
		packet.count += field->data_len;
	}
	return (packet);
}

static int
set_packets(const struct bt_data *ad, size_t ad_len, const struct bt_data *sd,
    size_t sd_len)
{
	if (!take_step(ADVERTISEMENT))
		return (-EIO);
	zephyr.air.advertisement = joined(ad, ad_len);
	if (!take_step(SCAN_ANSWER))
		return (-EIO);
	zephyr.air.scan_answer = joined(sd, sd_len);
	return (0);
}

int
bt_le_adv_start(const struct bt_le_adv_param *param, const struct bt_data *ad,
    size_t ad_len, const struct bt_data *sd, size_t sd_len)
{
	int error;

	call_that_waits();
	CHECK(zephyr.ready && !zephyr.advertises);
	zephyr.starts++;
	if (!take_step(PARAMETERS))
		return (-EIO);
	zephyr.param = *param;
	error = set_packets(ad, ad_len, sd, sd_len);
	if (error != 0)
		return (error);
	if (!take_step(ENABLE))
		return (-EIO);
	zephyr.advertises = true;
	return (0);
}

int
bt_le_adv_update_data(const struct bt_data *ad, size_t ad_len,
    const struct bt_data *sd, size_t sd_len)
{
	call_that_waits();
	if (!zephyr.advertises)
		return (-EAGAIN);
	zephyr.updates++;
	return (set_packets(ad, ad_len, sd, sd_len));
}

/* ---- the board ---- */

static const smlm_device_t entry = SMLM_BLUETOOTH_ADVERTISEMENT_ENTRY(0);

/* Configures the advertisement as the engine does: the strings in one row. */
static void
bind(const smlm_advertisement_lines_t *lines)
{
	const int64_t parameters[SMLM_KINDS_PARAMETERS_Bluetooth_advertisement] = {
		[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_bytes] =
		    lines->data_bytes,
		[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_key] =
		    lines->key_bytes,
		[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_listed] =
		    lines->listed_bytes,
		[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_name] =
		    lines->name_bytes,
	};
	uint8_t strings[SMLM_BLUETOOTH_IDENTIFIER_BYTES +
	    SMLM_BLUETOOTH_LIST_BYTES + SMLM_BLUETOOTH_NAME_BYTES];
	const struct {
		const uint8_t	*bytes;
		uint32_t	 count;
	} row[] = {
		{ lines->key, lines->key_bytes },
		{ lines->listed, lines->listed_bytes },
		{ lines->name, lines->name_bytes },
	};
	uint32_t at = 0;

	for (uint32_t i = 0; i < COUNT(row); i++) {
		if (row[i].count > 0)
			memcpy(&strings[at], row[i].bytes, row[i].count);
		at += row[i].count;
	}
	entry.configure(entry.state, parameters, strings, entry.ends[0]);
	/* The engine's row is gone after the call. */
	memset(strings, 0xEE, sizeof(strings));
}

static const smlm_advertisement_vector_t *
vector(const char *name)
{
	for (uint32_t i = 0; i < COUNT(smlm_advertisement_vector); i++)
		if (strcmp(smlm_advertisement_vector[i].name, name) == 0)
			return (&smlm_advertisement_vector[i]);
	abort();
}

/* The devices of a board, all of them configured, and the radio started. */
static void
start(const smlm_advertisement_vector_t *board)
{
	bind(&board->lines);
	for (uint32_t i = 0; i < board->lines.service_count; i++)
		smlm_bluetooth_serves(board->lines.services[i]);
	smlm_bluetooth_start();
}

static void
advertise(const uint8_t *bytes, uint32_t count)
{
	const smlm_scope_t *scope = &entry.scopes[
	    SMLM_KINDS_OPERATION_Bluetooth_advertisement_advertise];
	smlm_lent_t lent;

	CHECK(scope->open(entry.state, 0, 0, 0, &lent) == 0);
	CHECK(lent.length >= count);
	CHECK(scope->open(entry.state, 0, 0, 0, &lent) ==
	    SMLM_KINDS_ERROR_Bluetooth_advertisement_advertise_Busy);
	if (count > 0)
		memcpy(lent.room, bytes, count);
	scope->close(entry.state, count);
}

static void
reset(void)
{
	entry.reset(entry.state);
}

static bool
on_air(const smlm_advertisement_packets_t *packets)
{
	const smlm_advertisement_packet_t *a = &zephyr.air.advertisement;
	const smlm_advertisement_packet_t *b = &zephyr.air.scan_answer;

	return (zephyr.advertises && a->count == packets->advertisement.count &&
	    b->count == packets->scan_answer.count &&
	    memcmp(a->bytes, packets->advertisement.bytes, a->count) == 0 &&
	    memcmp(b->bytes, packets->scan_answer.bytes, b->count) == 0);
}

/* The packets of a board with data that no vector has. */
static smlm_advertisement_packets_t
packets_with(const smlm_advertisement_vector_t *board, const uint8_t *bytes,
    uint32_t count)
{
	smlm_advertisement_data_t data = { .count = count, .present = true };
	smlm_advertisement_packets_t packets;

	if (count > 0)
		memcpy(data.bytes, bytes, count);
	smlm_advertisement_lay(&board->lines, &data, &packets);
	return (packets);
}

static const uint8_t older[] = { 0xA1, 0xA2 };
static const uint8_t newer[] = { 0xB1 };

static void
advertise_newer(void)
{
	advertise(newer, sizeof(newer));
}

/* ---- the cases ---- */

/* The ticks of a pause, the last of them being the first at which it is over. */
static const int64_t pause_ticks = (int64_t)SMLM_BLUETOOTH_UPDATE_PAUSE_MS *
    CONFIG_SYS_CLOCK_TICKS_PER_SEC / 1000;

/* One board of the specification, with no data, the most and its program's. */
static void
test_board(uint32_t which)
{
	static const uint8_t zeros[SMLM_BLUETOOTH_DATA_BYTES];
	const smlm_advertisement_vector_t *board =
	    &smlm_advertisement_vector[which];
	const bool connectable = board->lines.service_count > 0;

	start(board);
	CHECK(smlm_bluetooth_started() && !smlm_bluetooth_outstanding());
	CHECK(on_air(&board->empty));
	CHECK(zephyr.starts == 1 && zephyr.updates == 0);
	CHECK(((zephyr.param.options & BT_LE_ADV_OPT_CONN) != 0) == connectable);
	CHECK(connectable ||
	    (zephyr.param.options & BT_LE_ADV_OPT_SCANNABLE) != 0);
	check((zephyr.param.options & BT_LE_ADV_OPT_USE_IDENTITY) != 0,
	    "an address of its own at each start", __LINE__);
	CHECK(zephyr.param.interval_min == SMLM_BLUETOOTH_INTERVAL_LEAST &&
	    zephyr.param.interval_max == SMLM_BLUETOOTH_INTERVAL_MOST);
	if (board->lines.key_bytes > 0) {
		advertise(zeros, board->lines.data_bytes);
		CHECK(on_air(&board->full));
		reset();
		CHECK(on_air(&board->empty));
	}
	if (board->data.present) {
		advertise(board->data.bytes, board->data.count);
		CHECK(on_air(&board->now));
	}
	CHECK(zephyr.starts == 1 && driver.sleeps && driver.wakes_at == -1);
}

/* A board that states no advertisement, and one that states it without a name. */
static void
test_default_name(uint32_t states)
{
	static const uint8_t name[] = "SMLMicro-3F2A";
	const smlm_advertisement_packet_t *answer = &zephyr.air.scan_answer;
	smlm_advertisement_lines_t lines = vector("porch")->lines;

	lines.name_bytes = 0;
	if (states != 0)
		bind(&lines);
	else
		smlm_bluetooth_serves(vector("battery")->lines.services[0]);
	smlm_bluetooth_start();
	CHECK(zephyr.advertises);
	CHECK(answer->count == 2 + sizeof(name) - 1);
	CHECK(memcmp(&answer->bytes[2], name, sizeof(name) - 1) == 0);
}

static void
test_nothing_bound(uint32_t unused)
{
	(void)unused;
	smlm_bluetooth_start();
	CHECK(!driver.started && !smlm_bluetooth_started());
	CHECK(!smlm_bluetooth_outstanding());
}

/* The program's side is storage beside a radio that does not start. */
static void
test_radio_does_not_start(uint32_t unused)
{
	(void)unused;
	zephyr.enable_error = -EIO;
	start(vector("porch"));
	CHECK(driver.ended && !smlm_bluetooth_started());
	advertise(older, sizeof(older));
	reset();
	advertise_newer();
	CHECK(zephyr.starts == 0 && smlm_bluetooth_outstanding());
}

/* Lines that no check admitted: a packet that does not fit reaches nobody. */
static void
test_does_not_fit(uint32_t unused)
{
	static const uint8_t zeros[SMLM_BLUETOOTH_LIST_BYTES];
	const smlm_advertisement_lines_t lines = {
		.name = zeros,
		.listed = zeros,
		.key = zeros,
		.name_bytes = SMLM_BLUETOOTH_NAME_BYTES,
		.listed_bytes = SMLM_BLUETOOTH_LIST_BYTES,
		.key_bytes = SMLM_BLUETOOTH_IDENTIFIER_BYTES,
		.data_bytes = SMLM_BLUETOOTH_DATA_BYTES,
	};

	(void)unused;
	bind(&lines);
	smlm_bluetooth_start();
	advertise(zeros, SMLM_BLUETOOTH_DATA_BYTES);
	pass(pause_ticks);
	CHECK(zephyr.starts == 0 && zephyr.updates == 0);
	CHECK(smlm_bluetooth_outstanding() && driver.sleeps);
}

/* Data of no bytes is sent as a field; the same data again is no update. */
static void
test_advertise(uint32_t unused)
{
	const smlm_advertisement_vector_t *board = vector("porch");
	const smlm_advertisement_packets_t none = packets_with(board, NULL, 0);

	(void)unused;
	start(board);
	advertise(NULL, 0);
	CHECK(on_air(&none) && !on_air(&board->empty));
	CHECK(zephyr.updates == 1);
	advertise(NULL, 0);
	CHECK(zephyr.updates == 1);
}

/* While Zephyr has an update under way, a burst comes to one more. */
static void
test_burst(uint32_t unused)
{
	const smlm_advertisement_vector_t *board = vector("porch");
	const smlm_advertisement_packets_t last = packets_with(board, newer,
	    sizeof(newer));

	(void)unused;
	start(board);
	zephyr.holds = 1;
	advertise(older, sizeof(older));
	CHECK(zephyr.held);
	for (uint8_t i = 0; i < 20; i++)
		advertise(&i, sizeof(i));
	advertise_newer();
	let_driver_run();
	CHECK(on_air(&last) && zephyr.updates == 2);
	/* Data that is on the air already comes and goes. */
	zephyr.holds = 1;
	reset();
	CHECK(zephyr.held);
	advertise_newer();
	reset();
	let_driver_run();
	CHECK(on_air(&board->empty) && zephyr.updates == 3);
}

/*
 * A reset, or newer data, with Zephyr before each step of an update, or of the
 * start: what it wants is on the air in the end.
 */
static void
test_change_under_way(uint32_t which)
{
	const smlm_advertisement_vector_t *board = vector("porch");
	const smlm_advertisement_packets_t with_newer = packets_with(board, newer,
	    sizeof(newer));
	const bool resets = which % 2 == 0;
	const uint32_t step = which / 2 % ENABLE + 1;
	const bool starts = which / 2 / ENABLE != 0;

	if (!starts && step > SCAN_ANSWER)
		return;
	if (starts)
		zephyr.holds = step;
	start(board);
	if (!starts)
		zephyr.holds = step;
	advertise(older, sizeof(older));
	CHECK(zephyr.held && smlm_bluetooth_outstanding());
	if (resets)
		reset();
	else
		advertise_newer();
	CHECK(zephyr.held && smlm_bluetooth_outstanding());
	let_driver_run();
	CHECK(on_air(resets ? &board->empty : &with_newer));
	CHECK(!smlm_bluetooth_outstanding());
	CHECK(zephyr.starts == 1);
	CHECK(zephyr.updates == (starts ? !resets : 2));
}

/* An update refused at a step of Zephyr's is tried again whole, after the pause. */
static void
test_refused(uint32_t which)
{
	const smlm_advertisement_vector_t *board = vector("porch");
	const smlm_advertisement_packets_t with_newer = packets_with(board, newer,
	    sizeof(newer));
	const uint32_t step = which + 1;

	ticks = 12345 * pause_ticks;
	start(board);
	zephyr.refuses = step;
	advertise(older, sizeof(older));
	CHECK(zephyr.updates == 1 && smlm_bluetooth_outstanding());
	CHECK(driver.sleeps && driver.wakes_at == ticks + pause_ticks);

	/* What the program does meanwhile does not end the pause. */
	reset();
	advertise_newer();
	zephyr.refuses = 0;
	pass(pause_ticks - 1);
	CHECK(zephyr.updates == 1 && smlm_bluetooth_outstanding());

	/* Neither packet is taken for the one that was handed over before. */
	memset(&zephyr.air, 0, sizeof(zephyr.air));
	pass(1);
	CHECK(zephyr.updates == 2 && zephyr.starts == 1);
	CHECK(on_air(&with_newer) && !smlm_bluetooth_outstanding());
	CHECK(driver.sleeps && driver.wakes_at == -1);
}

/*
 * The engine's thread is held from the start on.  The driver's goes on alone: a
 * start refused at a step of Zephyr's is made again, and no part of it waits for
 * the program.
 */
static void
test_progress(uint32_t which)
{
	const smlm_advertisement_vector_t *board = vector("lamp");

	zephyr.refuses = which + 1;
	start(board);
	for (uint32_t tries = 1; tries <= 3; tries++) {
		CHECK(smlm_bluetooth_started() && !zephyr.advertises);
		CHECK(zephyr.starts == tries && zephyr.updates == 0);
		CHECK(smlm_bluetooth_outstanding() && driver.sleeps);
		if (tries == 3)
			zephyr.refuses = 0;
		pass(pause_ticks);
	}
	CHECK(zephyr.starts == 4 && on_air(&board->empty));
	CHECK(!smlm_bluetooth_outstanding());
}

/* A case, and how many variants of it there are. */
static const struct {
	const char	*name;
	void		(*run)(uint32_t variant);
	uint32_t	 variants;
} cases[] = {
	{ "test_board", test_board, COUNT(smlm_advertisement_vector) },
	{ "test_default_name", test_default_name, 2 },
	{ "test_nothing_bound", test_nothing_bound, 1 },
	{ "test_radio_does_not_start", test_radio_does_not_start, 1 },
	{ "test_does_not_fit", test_does_not_fit, 1 },
	{ "test_advertise", test_advertise, 1 },
	{ "test_burst", test_burst, 1 },
	{ "test_change_under_way", test_change_under_way, 2 * 2 * ENABLE },
	{ "test_refused", test_refused, SCAN_ANSWER },
	{ "test_progress", test_progress, ENABLE },
};

/* Of a case whose threads wait for each other for good. */
enum { DEADLINE_SECONDS = 20 };

static bool
passes(void (*run)(uint32_t variant), uint32_t variant)
{
	pid_t child = fork();
	int status;

	if (child == 0) {
		(void)alarm(DEADLINE_SECONDS);
		pthread_mutex_lock(&driver.mutex);
		run(variant);
		_exit(0);
	}
	return (child > 0 && waitpid(child, &status, 0) == child &&
	    WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

/* The case that is named, or all. */
int
main(int argc, char *argv[])
{
	bool passed = true, ran = false;

	for (uint32_t i = 0; i < COUNT(cases); i++) {
		running = cases[i].name;
		if (argc > 1 && strcmp(argv[1], running) != 0)
			continue;
		ran = true;
		for (uint32_t variant = 0; variant < cases[i].variants;
		    variant++) {
			if (passes(cases[i].run, variant))
				continue;
			fprintf(stderr, "%s, variant %u\n", running, variant);
			passed = false;
		}
	}
	return (passed && ran ? 0 : 1);
}
