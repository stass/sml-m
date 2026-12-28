/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The radio driver of the Zephyr port: bluetooth.h. */

#include <stdatomic.h>

#include "bluetooth.h"
#include "identifier.h"
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
#include "radio_console.h"
#endif
#include "smlm_zephyr.h"

#define	ADVERTISEMENT(name)	SMLM_KINDS_PARAMETER_Bluetooth_advertisement_##name
#define	CHARACTERISTIC(name)	SMLM_KINDS_PARAMETER_Bluetooth_characteristic_##name

/*
 * A console that is a service of the firmware's own: how many characteristics it has,
 * which stand ahead of the program's in the table.  Its service is then the last of
 * those stated.
 */
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
enum { CONSOLE_SERVICES = 1 };

static uint32_t
console_rows(void)
{
	return (smlm_radio_console_rows());
}
#else
enum { CONSOLE_SERVICES = 0 };

static inline uint32_t
console_rows(void)
{
	return (0);
}
#endif

/*
 * What the bindings state.  The engine's thread writes it before the driver's
 * thread starts, which then adds the default name and forgets it all at its end.  In
 * between the engine's reads only whether a device was bound, and the most bytes of
 * the data.
 */
static struct {
	smlm_advertisement_lines_t lines;	/* points to the rest from the start on */
	bool		bound;		/* some device of the radio's */
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	uint32_t	characteristics; /* the program's, without the console's */
#endif
	uint8_t		name[SMLM_BLUETOOTH_NAME_BYTES];
	uint8_t		listed[SMLM_BLUETOOTH_LIST_BYTES];
	uint8_t		key[SMLM_BLUETOOTH_IDENTIFIER_BYTES];
	const uint8_t	*services[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES +
			    CONSOLE_SERVICES];
} stated;

/* The characteristics of the program. */
static inline uint32_t
bound_count(void)
{
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	return (stated.characteristics);
#else
	return (stated.lines.service_count);
#endif
}

/*
 * The driver's thread: there is none, or it lives, or it is to retire.  The engine's
 * thread makes each step but the last, which is the driver's own.
 */
enum { ABSENT, LIVES, RETIRES };
static atomic_uint driver = ABSENT;

/* Whether the radio has started, behind which the number of its address stands. */
static atomic_bool started;
static uint32_t address_number;

/* Attempts to tell a phone that Zephyr refused: the driver's thread counts. */
static atomic_uint_least32_t refused;

/* Copies the first string of a row and answers where the next one begins. */
static const uint8_t *
copy_string(uint8_t *to, const uint8_t *strings, uint32_t bytes)
{
	__builtin_memcpy(to, strings, bytes);
	return (strings + bytes);
}

/* ---- the advertisement's device ---- */

smlm_advertisement_t smlm_bluetooth_advertisement;

/* The strings stand in the order of their parameters. */
static_assert(ADVERTISEMENT(key) < ADVERTISEMENT(listed) &&
    ADVERTISEMENT(listed) < ADVERTISEMENT(name));

/* The storage holds the most that the kind has of each. */
#define	MOST(name)	SMLM_KINDS_GREATEST_Bluetooth_advertisement_##name
static_assert(MOST(key) <= sizeof(stated.key) &&
    MOST(listed) <= sizeof(stated.listed) &&
    MOST(name) <= sizeof(stated.name));

void
smlm_bluetooth_advertisement_configure(void *state, smlm_ready_t *ready,
    void *storage, const int64_t parameters[], const uint8_t strings[],
    uint32_t end)
{
	smlm_advertisement_lines_t *lines = &stated.lines;

	(void)ready;
	(void)storage;
	(void)state;
	(void)end;
	lines->data_bytes = (uint32_t)parameters[ADVERTISEMENT(bytes)];
	lines->key_bytes = (uint32_t)parameters[ADVERTISEMENT(key)];
	lines->listed_bytes = (uint32_t)parameters[ADVERTISEMENT(listed)];
	lines->name_bytes = (uint32_t)parameters[ADVERTISEMENT(name)];
	strings = copy_string(stated.key, strings, lines->key_bytes);
	strings = copy_string(stated.listed, strings, lines->listed_bytes);
	copy_string(stated.name, strings, lines->name_bytes);
	stated.bound = true;
}

/* ---- the characteristics' devices ---- */

smlm_bluetooth_characteristic_t
    smlm_bluetooth_characteristics[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];
smlm_ready_t smlm_bluetooth_written[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];

/* What the driver's thread tells a phone at the moment. */
static smlm_characteristic_sending_t sending;

/*
 * The characteristics in the order of the table, which is also Zephyr's number of
 * each.  The configuration makes it, and nothing changes it afterwards.
 */
static smlm_bluetooth_characteristic_t
    *table[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];

static_assert(SMLM_BLUETOOTH_CHARACTERISTIC_PLACES + CONSOLE_SERVICES ==
    SMLM_ZEPHYR_CHARACTERISTICS);

static bool
same_service(const smlm_bluetooth_characteristic_t *a,
    const smlm_bluetooth_characteristic_t *b)
{
	return (__builtin_memcmp(a->service, b->service,
	    sizeof(a->service)) == 0);
}

/*
 * Puts the next characteristic into the table: the first of its service behind all
 * others, and any other behind those of its service whose place is no greater.
 */
static void
put_in_table(smlm_bluetooth_characteristic_t *next)
{
	const uint32_t count = stated.lines.service_count;
	uint32_t at = count;

	while (at > 0 && !same_service(table[at - 1], next))
		at--;
	if (at == 0)
		at = count;
#ifndef SMLM_ZEPHYR_SEED_PLACE_UNREAD
	/* Seeded fault: without this, the bindings' order stands. */
	while (at > 0 && same_service(table[at - 1], next) &&
	    table[at - 1]->place > next->place)
		at--;
#endif
	for (uint32_t i = count; i > at; i--)
		table[i] = table[i - 1];
	table[at] = next;
	stated.services[count] = next->service;
	stated.lines.service_count = count + 1;
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	stated.characteristics = count + 1;
#endif
}

/* The strings stand in the order of their parameters. */
static_assert(CHARACTERISTIC(description) < CHARACTERISTIC(first) &&
    CHARACTERISTIC(first) < CHARACTERISTIC(identifier) &&
    CHARACTERISTIC(identifier) < CHARACTERISTIC(service));

/* A place has room for the longest description of the kind. */
static_assert(SMLM_KINDS_GREATEST_Bluetooth_characteristic_description <=
    SMLM_BLUETOOTH_DESCRIPTION_BYTES);

void
smlm_bluetooth_characteristic_configure(void *state, smlm_ready_t *ready,
    void *storage, const int64_t parameters[], const uint8_t strings[],
    uint32_t end)
{
	smlm_bluetooth_characteristic_t *c = state;

	(void)ready;
	(void)storage;
	(void)end;
	smlm_characteristic_configure(&c->store,
	    &smlm_bluetooth_written[c - smlm_bluetooth_characteristics],
	    parameters, strings);
	c->description_bytes = (uint32_t)parameters[CHARACTERISTIC(description)];
	c->place = (uint32_t)parameters[CHARACTERISTIC(place)];
	strings = copy_string(c->description, strings, c->description_bytes);
	strings += c->store.first.length;
	strings = copy_string(c->identifier, strings, sizeof(c->identifier));
	copy_string(c->service, strings, sizeof(c->service));
	put_in_table(c);
	stated.bound = true;
}

/*
 * Under the lock: whether a phone has the one connection, whose storage it keeps
 * for a while after it has left; whether that storage was given back since the
 * driver's thread last looked; and whether the board advertises.  Advertising that a
 * phone can connect to has the storage too, so none is under way that began before.
 */
static struct {
	bool	connected;
	bool	gave_back;
	bool	advertises;
} phone;

/* ---- the radio's start and its end ---- */

#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
/*
 * Puts the console's service behind the program's, which makes the board one that can
 * be connected to.  Only a load start, which has no program, lists it.
 */
static void
state_console(void)
{
	if (console_rows() == 0)
		return;
	stated.services[stated.lines.service_count++] = smlm_radio_console_service();
	if (!smlm_radio_console_takes())
		return;
	copy_string(stated.listed, smlm_radio_console_service(),
	    SMLM_BLUETOOTH_IDENTIFIER_BYTES);
	stated.lines.listed_bytes = SMLM_BLUETOOTH_IDENTIFIER_BYTES;
}
#endif

void
smlm_bluetooth_start(void)
{
	if (!stated.bound && console_rows() == 0)
		return;
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	state_console();
#endif
	stated.lines.name = stated.name;
	stated.lines.listed = stated.listed;
	stated.lines.key = stated.key;
	stated.lines.services = stated.services;
	smlm_advertisement_begin(&smlm_bluetooth_advertisement, &stated.lines);
	atomic_store_explicit(&driver, LIVES, memory_order_relaxed);
	smlm_zephyr_bluetooth_start();
}

/* Nothing stays of the devices as they were bound, nor of a phone. */
static void
forget(void)
{
	__builtin_memset(&stated, 0, sizeof(stated));
	__builtin_memset(&smlm_bluetooth_advertisement, 0,
	    sizeof(smlm_bluetooth_advertisement));
	__builtin_memset(smlm_bluetooth_characteristics, 0,
	    sizeof(smlm_bluetooth_characteristics));
	__builtin_memset(smlm_bluetooth_written, 0,
	    sizeof(smlm_bluetooth_written));
	__builtin_memset(table, 0, sizeof(table));
	__builtin_memset(&sending, 0, sizeof(sending));
	__builtin_memset(&phone, 0, sizeof(phone));
	atomic_store_explicit(&refused, 0, memory_order_relaxed);
}

void
smlm_bluetooth_quiesce(void)
{
	unsigned int was = LIVES;

	if (atomic_compare_exchange_strong_explicit(&driver, &was, RETIRES,
	    memory_order_acq_rel, memory_order_acquire))
		smlm_bluetooth_wake();
	else if (was == ABSENT)
		forget();
}

bool
smlm_bluetooth_quiet(void)
{
#ifndef SMLM_ZEPHYR_SEED_QUIET_AT_ONCE
	return (atomic_load_explicit(&driver, memory_order_acquire) == ABSENT);
#else
	/* Seeded fault: the thread is left with what it does. */
	return (atomic_load_explicit(&driver, memory_order_acquire) != LIVES);
#endif
}

/* ---- what a report says of the radio ---- */

bool
smlm_bluetooth_started(void)
{
	return (atomic_load_explicit(&started, memory_order_acquire));
}

bool
smlm_bluetooth_outstanding(void)
{
	return (stated.bound &&
	    smlm_advertisement_outstanding(&smlm_bluetooth_advertisement));
}

uint32_t
smlm_bluetooth_refused(void)
{
	return (atomic_load_explicit(&refused, memory_order_relaxed));
}

uint32_t
smlm_bluetooth_address_number(void)
{
	return (smlm_bluetooth_started() ? address_number : 0);
}

bool
smlm_bluetooth_advertises(void)
{
	bool advertises;

	smlm_bluetooth_lock();
	advertises = phone.advertises;
	smlm_bluetooth_unlock();
	return (advertises);
}

bool
smlm_bluetooth_connected(void)
{
	bool connected;

	smlm_bluetooth_lock();
	connected = phone.connected;
	smlm_bluetooth_unlock();
	return (connected);
}

/* ---- a phone, in Zephyr's threads ---- */

void
smlm_zephyr_bluetooth_connected(void)
{
	smlm_bluetooth_lock();
	phone.connected = true;
	phone.advertises = false;
	smlm_bluetooth_unlock();
}

void
smlm_zephyr_bluetooth_free(void)
{
	smlm_bluetooth_lock();
#ifndef SMLM_ZEPHYR_SEED_GONE_UNSEEN
	phone.gave_back = true;
#else
	/* Seeded fault: only a phone that the driver saw ends the advertising. */
	phone.gave_back = phone.connected;
#endif
	phone.connected = false;
	phone.advertises = false;
	smlm_bluetooth_unlock();
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	smlm_radio_console_link_ended();
#endif
	smlm_bluetooth_wake();
}

/* Bluetooth's number of an answer, which has one for each. */
static uint32_t
number_of(smlm_bluetooth_answer_t answer)
{
	smlm_bluetooth_answer_info_t info = { 0 };

	(void)smlm_bluetooth_answer_lookup(answer, &info);
	return (info.code);
}

uint32_t
smlm_zephyr_bluetooth_read(uint32_t characteristic, uint32_t offset,
    uint8_t *bytes, uint32_t room, uint32_t *count)
{
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	if (characteristic < console_rows())
		return (number_of(SMLM_BLUETOOTH_ANSWER_READ_NOT_PERMITTED));
#endif
	return (number_of(smlm_characteristic_phone_read(
	    &table[characteristic - console_rows()]->store, offset, bytes, room,
	    count)));
}

uint32_t
smlm_zephyr_bluetooth_write(uint32_t characteristic, uint32_t offset,
    const uint8_t *bytes, uint32_t count, bool asks, bool part)
{
	const smlm_characteristic_write_t write = {
		.bytes = bytes,
		.count = count,
		.offset = offset,
		.asks = asks,
		.part = part,
	};

#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	if (characteristic < console_rows())
		return (number_of(smlm_radio_console_write(characteristic,
		    offset, bytes, count, part)));
#endif
	return (number_of(smlm_characteristic_phone_write(
	    &table[characteristic - console_rows()]->store, &write)));
}

void
smlm_zephyr_bluetooth_listens(uint32_t characteristic, uint32_t link)
{
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	if (characteristic < console_rows()) {
		smlm_radio_console_listens(link);
		return;
	}
#endif
	smlm_characteristic_phone_listens(
	    &table[characteristic - console_rows()]->store, link);
}

/* ---- the driver's thread ---- */

/* Has Zephyr take the table, and answers whether it took all of it. */
static bool
serve_table(void)
{
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	smlm_radio_console_add();
#endif
	for (uint32_t i = 0; i < bound_count(); i++) {
		const smlm_bluetooth_characteristic_t *c = table[i];
		const smlm_zephyr_characteristic_t rows = {
			.service = c->service,
			.identifier = c->identifier,
			.description = c->description,
			.description_bytes = c->description_bytes,
			.service_is_short = smlm_bluetooth_is_short(c->service),
			.identifier_is_short =
			    smlm_bluetooth_is_short(c->identifier),
			.begins = i == 0 || !same_service(table[i - 1], c),
			.reads = c->store.phone_reads,
			.writes = c->store.phone_writes,
			.listens = c->store.phone_listens,
		};

		smlm_zephyr_bluetooth_add(&rows);
	}
	return (smlm_zephyr_bluetooth_register());
}

/* The name of a board whose bindings state none: its address tells it apart. */
static void
make_default_name(const uint8_t address_end[2])
{
	static const char digits[] = "0123456789ABCDEF";
	static const char start[] = SMLM_BLUETOOTH_DEFAULT_NAME_START;
	uint32_t at = sizeof(start) - 1;

	static_assert(sizeof(start) - 1 + 4 <= sizeof(stated.name));
	__builtin_memcpy(stated.name, start, at);
	for (uint32_t i = 0; i < 2; i++) {
		stated.name[at++] = (uint8_t)digits[address_end[i] >> 4];
		stated.name[at++] = (uint8_t)digits[address_end[i] & 0xF];
	}
	stated.lines.name_bytes = at;
}

/*
 * Has Zephyr take both packets, and answers whether it did.  Only lines that no
 * check admitted make one that does not fit, which has no whole fields.
 */
static bool
hand_over(const smlm_advertisement_packets_t *packets)
{
	const smlm_zephyr_advertising_t update = {
		.advertisement = packets->advertisement.bytes,
		.scan_answer = packets->scan_answer.bytes,
		.advertisement_bytes = packets->advertisement.count,
		.scan_answer_bytes = packets->scan_answer.count,
		.interval_least = SMLM_BLUETOOTH_INTERVAL_LEAST,
		.interval_most = SMLM_BLUETOOTH_INTERVAL_MOST,
		.connectable = stated.lines.service_count > 0,
	};

	return (update.advertisement_bytes <= SMLM_BLUETOOTH_PACKET_BYTES &&
	    update.scan_answer_bytes <= SMLM_BLUETOOTH_PACKET_BYTES &&
	    smlm_zephyr_bluetooth_advertise(&update));
}

/*
 * Tells the phone of each change that is owed to it.  A change that comes meanwhile
 * wakes the thread again.
 */
static void
send_debts(void)
{
	for (uint32_t i = 0; i < bound_count(); i++) {
		const uint8_t *bytes = sending.value.bytes;

		if (!smlm_characteristic_take_debt(&table[i]->store, &sending))
			continue;
#ifdef SMLM_ZEPHYR_SEED_SENDS_VALUE
		/* Seeded fault: what is sent is the value, not the copy. */
		bytes = table[i]->store.value.bytes;
#endif
		if (!smlm_zephyr_bluetooth_tell(sending.listener,
		    console_rows() + i, bytes, sending.value.length))
			atomic_fetch_add_explicit(&refused, 1,
			    memory_order_relaxed);
#ifdef SMLM_ZEPHYR_SEED_END_SETTLES
		/* Seeded fault: the end of a sending settles what is owed by then. */
		(void)smlm_characteristic_take_debt(&table[i]->store, &sending);
#endif
	}
}

/*
 * Whether the board may advertise now, which it does until a phone connects.  Once
 * the phone's connection has given its storage back, the advertising is to start
 * again.
 */
static bool
may_advertise(void)
{
	bool may, ended;

	smlm_bluetooth_lock();
#ifndef SMLM_ZEPHYR_SEED_TRIES_BESIDE_PHONE
	/* Seeded fault: without this, a start is tried beside a phone. */
	may = !phone.connected;
#else
	may = true;
#endif
	ended = phone.gave_back;
	phone.gave_back = false;
	smlm_bluetooth_unlock();
#ifdef SMLM_ZEPHYR_SEED_STAYS_SILENT
	/* Seeded fault: nothing starts the advertising again. */
	ended = false;
#endif
	if (ended)
		smlm_advertisement_stopped(&smlm_bluetooth_advertisement);
	return (may);
}

/*
 * Zephyr has taken an update, so the board advertises, unless a phone has come since:
 * one that is gone already has given the storage back.
 */
static void
note_advertising(void)
{
	smlm_bluetooth_lock();
	phone.advertises = !phone.connected && !phone.gave_back;
	smlm_bluetooth_unlock();
}

/*
 * Hands Zephyr what is wanted of the advertisement until nothing is due, and
 * answers when to look again.
 */
static uint64_t
update_advertising(void)
{
	const smlm_advertisement_packets_t *packets;
	uint64_t again = SMLM_NEVER;

	while (may_advertise()) {
		bool taken;

		packets = smlm_advertisement_take(&smlm_bluetooth_advertisement,
		    smlm_zephyr_uptime_ms(), &again);
		if (packets == NULL)
			break;
		taken = hand_over(packets);
		if (taken)
			note_advertising();
		smlm_advertisement_ended(&smlm_bluetooth_advertisement, taken,
		    smlm_zephyr_uptime_ms());
	}
	return (again);
}

/*
 * The table is Zephyr's before its host starts, and the name before a phone can
 * connect.  Answers whether the radio has started.
 */
static bool
start_radio(void)
{
	uint8_t address_end[2];

	if (!serve_table() || !smlm_zephyr_bluetooth_enable(address_end))
		return (false);
	if (stated.lines.name_bytes == 0)
		make_default_name(address_end);
	if (!smlm_zephyr_bluetooth_name(stated.name, stated.lines.name_bytes))
		return (false);
	address_number = (uint32_t)address_end[0] << 8 | address_end[1];
	atomic_store_explicit(&started, true, memory_order_release);
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	/* A load start tells the person that it listens. */
	smlm_bluetooth_ring();
#endif
	return (true);
}

/*
 * A host that did not end can only be ended again.  Behind it no callback comes, and
 * behind the last store here the devices are the next engine's.
 */
static void
retire(void)
{
	atomic_store_explicit(&started, false, memory_order_relaxed);
	while (!smlm_zephyr_bluetooth_disable())
		smlm_zephyr_bluetooth_wait(smlm_zephyr_uptime_ms() +
		    SMLM_BLUETOOTH_UPDATE_PAUSE_MS);
	forget();
	atomic_store_explicit(&driver, ABSENT, memory_order_release);
	smlm_bluetooth_ring();
}

void
smlm_zephyr_bluetooth_main(void)
{
	const bool has_radio = start_radio();
	uint64_t again = SMLM_NEVER;

	while (atomic_load_explicit(&driver, memory_order_acquire) == LIVES) {
		if (has_radio) {
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
			smlm_radio_console_tell();
#endif
			send_debts();
			again = update_advertising();
		}
#ifdef SMLM_ZEPHYR_SEED_WAITS_FOR_ENGINE
		/* Seeded fault: a refused update waits for the program's next. */
		again = SMLM_NEVER;
#endif
		smlm_zephyr_bluetooth_wait(again);
	}
	retire();
}
