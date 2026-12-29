/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio driver on a host: its thread, a fake of Zephyr's kernel and Bluetooth
 * host, and a phone, all as a test's script has them.
 *
 * The driver's thread is one of the host's, and it and the test, which is the
 * engine's thread, take turns: the driver's runs until it sleeps or the fake holds
 * it inside of a call.  As the higher of the two it also runs as soon as the
 * engine's wakes it.  Zephyr's own threads are above both: what a phone does runs
 * within the call of the test that has it done, whichever of the two that
 * interrupts, and the driver's thread looks for work behind it.  Each case is a
 * process of its own.
 */

#ifndef SMLM_RADIO_SCRIPT_H
#define	SMLM_RADIO_SCRIPT_H

#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>

#include "bluetooth.h"
#include "fake_bluetooth.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))
#define	CHECK(condition)	check((condition), #condition, __LINE__)

/* Ends the case with a message where the condition does not hold. */
void	check(bool condition, const char *text, int line);

/* ---- the driver's thread ---- */

typedef struct {
	pthread_mutex_t	mutex;
	pthread_cond_t	changed;
	pthread_t	thread;
	bool		started;
	bool		runs;		/* the driver's, or else the engine's */
	bool		ended;
	bool		sleeps;
	int64_t		wakes_at;	/* a sleep's tick, or -1 for none */
	const struct k_sem *work;	/* what a sleep waits for */
} driver_t;
extern driver_t	driver;

/* The driver's thread runs until it sleeps, is held or has ended. */
void	let_driver_run(void);

/* The time passes, and the driver's thread runs if it sleeps until then. */
extern int64_t	ticks;
void	pass(int64_t count);

/*
 * What Zephyr's threads do behind the driver's own nth hold of the scheduler from
 * now on, at which they can interrupt it; n is 0 once they have.
 */
typedef struct {
	void		(*act)(void);
	uint32_t	n;
} meanwhile_t;
extern meanwhile_t	meanwhile;

/* The engine's doorbell. */
extern uint32_t	rings;

/* ---- Zephyr's Bluetooth host ---- */

/* The steps of an update, and those that a start has before and behind them. */
enum { ADVERTISEMENT = 1, SCAN_ANSWER, PARAMETERS, ENABLE };

enum { ROWS_MOST = 100, TOLD_MOST = 40 };

/* A link's packets: what every one carries, and the most. */
enum { SHORTEST_PACKET = 23, LONGEST_PACKET = 247 };

typedef struct {
	/* What the test wants of it. */
	int		enable_error;
	uint32_t	refuses;	/* a step, or 0 for none */
	uint32_t	holds;		/* before the step so far away, or 0 */
	uint32_t	refuses_service;	/* the one so far away, or 0 */
	bool		refuses_name;
	uint32_t	refuses_end;	/* of the host: so many times */
	uint32_t	refuses_reset;	/* of the controller: so many times */
	bool		sending_waits;	/* for a buffer, until the driver has slept */
	bool		phone_is_mute;	/* it keeps its link and every buffer */
	bool		refuses_sending;
	bool		keeps_storage;	/* of a phone that leaves */
	uint32_t	packet;		/* the link's longest, or 0 for the shortest */
	bool		recycles_late;	/* the call waits in the work queue */
	bool		recycled_waits;
	/* What is on the air, and how it came there. */
	bool		ready;
	bool		advertises;
	bool		at_rest;	/* the controller, since its reset */
	int64_t		timer_ends;	/* the tick, of its last event's */
	bool		held;
	smlm_advertisement_packets_t air;
	struct bt_le_adv_param param;
	uint32_t	calls;
	uint32_t	starts;
	uint32_t	updates;
	/* What a phone finds. */
	char		name[CONFIG_BT_DEVICE_NAME_MAX + 1];
	const struct bt_gatt_attr *rows[ROWS_MOST];
	uint32_t	row_count;
	uint32_t	services;
	/* What a phone was told. */
	struct {
		uint32_t	phone;
		uint32_t	characteristic;
		uint32_t	count;
		uint8_t		bytes[LONGEST_PACKET - 3];
	} told[TOLD_MOST];
	uint32_t	told_count;
} zephyr_t;
extern zephyr_t	zephyr;

/* ---- a phone ---- */

/* The identifier of a row whose form is of two bytes, or 0. */
uint32_t	short_identifier(const struct bt_uuid *uuid);

/* The row of a kind that a characteristic has, by its number in the table. */
const struct bt_gatt_attr	*row_of(uint32_t characteristic, uint32_t kind);

/* The one that is connected, numbered from 1, or 0: it comes, and it leaves. */
uint32_t	phone_connected(void);
void		phone_comes(void);
void		phone_leaves(void);

/* What the next phone chooses of its link, a common one's until a case sets it. */
extern struct bt_conn_le_info	chosen;

/* The connected one chooses it anew. */
void		phone_updates(void);

/* One that has left before Zephyr tells the driver that it came. */
void		phone_comes_and_is_gone(void);

/* Zephyr gives back the storage that it kept. */
void		storage_given_back(void);

/*
 * Its requests, each answered as the phone is: with 0 or an error of Bluetooth's.
 * A write in parts reaches the row as from a host that takes one.
 */
uint32_t	phone_reads(const struct bt_gatt_attr *row, uint32_t offset,
		    uint8_t *bytes, uint32_t room, uint32_t *count);
uint32_t	phone_writes(const struct bt_gatt_attr *row, const uint8_t *bytes,
		    uint32_t count, uint32_t offset, uint8_t flags);
void		phone_subscribes(uint32_t characteristic, bool wants);

/* The row of the host's own in which a phone asks to be told of a new table. */
extern const struct bt_gatt_attr	host_row;

/* Writes any number into the row in which it subscribes. */
uint32_t	phone_asks(uint32_t characteristic, uint8_t number);

/* ---- the program and its engine ---- */

/*
 * Configures the advertisement as the engine does, with storage of an arena that no
 * engine before it had.
 */
void	bind_stated_advertisement(const int64_t parameters[],
	    const uint8_t strings[]);
void	bind_advertisement(const smlm_advertisement_lines_t *lines);

/* The advertisement's operation, and whether both packets are on the air. */
void	advertise(const uint8_t *bytes, uint32_t count);
void	advertiser_ends(void);
bool	on_air(const smlm_advertisement_packets_t *packets);

/* Configures the next place of a characteristic as the engine does. */
void	bind_characteristic(const int64_t parameters[], const uint8_t strings[]);

/*
 * The arena is another program's now, which writes over all of it.  given_up_are_left
 * says whether each of those is as that program left it.
 */
void	give_arena_up(void);
bool	given_up_are_left(void);

/* The operations of a characteristic, by its place. */
void		program_writes(uint32_t place, const uint8_t *bytes,
		    uint32_t count);
uint32_t	program_reads(uint32_t place, uint8_t *bytes);
uint32_t	program_counts(uint32_t place);
void		program_ends(uint32_t place);

/* ---- the cases ---- */

/* A case, and how many variants of it there are. */
typedef struct {
	const char	*name;
	void		(*run)(uint32_t variant);
	uint32_t	 variants;
} case_t;

/* Runs the case that the first argument names, or all: 0 if every one passed. */
int	run_cases(const case_t *cases, uint32_t count, int argc, char *argv[]);

#endif /* !SMLM_RADIO_SCRIPT_H */
