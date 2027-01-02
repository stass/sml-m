/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The radio driver of the Zephyr port: bluetooth.h. */

#include <stdatomic.h>
#include <stddef.h>

#include "bluetooth.h"
#include "board_messages.h"
#include "identifier.h"
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
#include "radio_console.h"
#endif
#include "smlm_zephyr.h"

#define	ADVERTISEMENT(name)	SMLM_KINDS_PARAMETER_Bluetooth_advertisement_##name
#define	CHARACTERISTIC(name)	SMLM_KINDS_PARAMETER_Bluetooth_characteristic_##name

/*
 * A console that is a service of the firmware's own, ahead of the program's in the table.
 * It is then the last of those stated.
 */
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
enum { CONSOLE_SERVICES = 1 };

static bool
has_console(void)
{
	return (smlm_radio_console_serves());
}
#else
enum { CONSOLE_SERVICES = 0 };

static inline bool
has_console(void)
{
	return (false);
}
#endif

/*
 * What the bindings state: the characteristics in the order of the table, and the
 * advertisement.  They lie in places of the program's, and the driver keeps no more of
 * them than this.  The engine's thread writes it before the driver's thread starts,
 * which forgets it at its end.
 */
static struct {
	smlm_bluetooth_characteristic_t	*table;
	smlm_bluetooth_advertisement_t	*advertisement;
} stated;

/* How far the radio is with what is wanted of the advertising. */
static smlm_advertising_t advertising;

/* Whether some device of the radio's is bound. */
static inline bool
is_bound(void)
{
	return (stated.table != NULL || stated.advertisement != NULL);
}

/*
 * The driver's thread: there is none, or it lives, or it is to retire.  The engine's
 * thread makes each step but the last, which is the driver's own.
 */
enum { ABSENT, LIVES, RETIRES };
static atomic_uint driver = ABSENT;

/* Whether the radio has started, behind which the number of its address stands. */
static atomic_bool started;
static atomic_uint_least32_t address_number;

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

/* The strings stand in the order of their parameters. */
static_assert(ADVERTISEMENT(key) < ADVERTISEMENT(listed) &&
    ADVERTISEMENT(listed) < ADVERTISEMENT(name));

/* The place holds the most that the kind has of each. */
#define	MOST(name)	SMLM_KINDS_GREATEST_Bluetooth_advertisement_##name
static_assert(MOST(key) <= SMLM_BLUETOOTH_IDENTIFIER_BYTES &&
    MOST(listed) <= SMLM_BLUETOOTH_LIST_BYTES &&
    MOST(name) <= SMLM_BLUETOOTH_NAME_BYTES);

/* Every other function of a device is handed its place for its state. */
static_assert(offsetof(smlm_bluetooth_advertisement_t, store) == 0 &&
    offsetof(smlm_bluetooth_characteristic_t, store) == 0);

void
smlm_bluetooth_advertisement_configure(void *state, smlm_ready_t *ready,
    void *storage, const int64_t parameters[], const uint8_t strings[],
    uint32_t end)
{
	smlm_bluetooth_advertisement_t *a = storage;

	(void)ready;
	(void)state;
	(void)end;
	smlm_advertisement_begin(&a->store,
	    (uint32_t)parameters[ADVERTISEMENT(bytes)]);
	a->key_bytes = (uint32_t)parameters[ADVERTISEMENT(key)];
	a->listed_bytes = (uint32_t)parameters[ADVERTISEMENT(listed)];
	a->name_bytes = (uint32_t)parameters[ADVERTISEMENT(name)];
	strings = copy_string(a->key, strings, a->key_bytes);
	strings = copy_string(a->listed, strings, a->listed_bytes);
	copy_string(a->name, strings, a->name_bytes);
	stated.advertisement = a;
}

/* ---- the characteristics' devices ---- */

smlm_ready_t smlm_bluetooth_written[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];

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
	smlm_bluetooth_characteristic_t **at = &stated.table;

	while (*at != NULL && !same_service(*at, next))
		at = &(*at)->next;
#ifndef SMLM_ZEPHYR_SEED_PLACE_UNREAD
	while (*at != NULL && same_service(*at, next) &&
	    (*at)->place <= next->place)
		at = &(*at)->next;
#else
	/* Seeded fault: the bindings' order stands. */
	while (*at != NULL && same_service(*at, next))
		at = &(*at)->next;
#endif
	next->next = *at;
	*at = next;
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
	smlm_bluetooth_characteristic_t *c = storage;

	(void)state;
	(void)end;
	smlm_characteristic_configure(&c->store, ready, parameters, strings);
	c->description_bytes = (uint32_t)parameters[CHARACTERISTIC(description)];
	c->place = (uint32_t)parameters[CHARACTERISTIC(place)];
	strings = copy_string(c->description, strings, c->description_bytes);
	strings += c->store.first.length;
	strings = copy_string(c->identifier, strings, sizeof(c->identifier));
	copy_string(c->service, strings, sizeof(c->service));
	put_in_table(c);
}

/*
 * Under the lock: whether a phone has the one connection, whose storage it keeps
 * for a while after it has left; whether that link is one that Bluetooth does not
 * allow; whether the storage was given back since the driver's thread last looked;
 * and whether the board advertises.  Advertising that a phone can connect to has the
 * storage too, so none is under way that began before.
 */
static struct {
	bool	connected;
	bool	disallowed;
	bool	gave_back;
	bool	advertises;
} phone;

/* ---- the radio's start and its end ---- */

void
smlm_bluetooth_start(void)
{
	if (!is_bound() && !has_console() && !smlm_messages_held())
		return;
	smlm_advertising_begin(&advertising, stated.advertisement == NULL ? NULL :
	    &stated.advertisement->store);
	atomic_store_explicit(&driver, LIVES, memory_order_relaxed);
	smlm_zephyr_bluetooth_start();
}

/* Nothing stays of the devices as they were bound, nor of a phone. */
static void
forget(void)
{
	__builtin_memset(&stated, 0, sizeof(stated));
	__builtin_memset(&advertising, 0, sizeof(advertising));
	__builtin_memset(smlm_bluetooth_written, 0,
	    sizeof(smlm_bluetooth_written));
	__builtin_memset(&phone, 0, sizeof(phone));
	smlm_messages_forget();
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
	return (is_bound() && smlm_advertising_outstanding(&advertising));
}

uint32_t
smlm_bluetooth_refused(void)
{
	return (atomic_load_explicit(&refused, memory_order_relaxed));
}

uint32_t
smlm_bluetooth_address_number(void)
{
	return (atomic_load_explicit(&address_number, memory_order_relaxed));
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
smlm_zephyr_bluetooth_disallowed(void)
{
	smlm_bluetooth_lock();
	phone.disallowed = true;
	smlm_bluetooth_unlock();
	smlm_bluetooth_wake();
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
	phone.disallowed = false;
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
smlm_zephyr_bluetooth_read(void *characteristic, uint32_t offset, uint8_t *bytes,
    uint32_t room, uint32_t *count)
{
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	if (smlm_radio_console_has(characteristic))
		return (number_of(SMLM_BLUETOOTH_ANSWER_READ_NOT_PERMITTED));
#endif
	return (number_of(smlm_characteristic_phone_read(characteristic, offset,
	    bytes, room, count)));
}

uint32_t
smlm_zephyr_bluetooth_write(void *characteristic, uint32_t offset,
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
	if (smlm_radio_console_has(characteristic))
		return (number_of(smlm_radio_console_write(characteristic,
		    offset, bytes, count, part)));
#endif
	return (number_of(smlm_characteristic_phone_write(characteristic,
	    &write)));
}

void
smlm_zephyr_bluetooth_listens(void *characteristic, uint32_t link)
{
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	if (smlm_radio_console_has(characteristic)) {
		smlm_radio_console_listens(link);
		return;
	}
#endif
	smlm_characteristic_phone_listens(characteristic, link);
}

/* ---- the driver's thread ---- */

/* Has Zephyr take the table, and answers whether it took all of it. */
[[gnu::noinline]] static bool
serve_table(void)
{
	const smlm_bluetooth_characteristic_t *before = NULL;

#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	if (!smlm_radio_console_add())
		return (false);
#endif
	for (smlm_bluetooth_characteristic_t *c = stated.table; c != NULL;
	    c = c->next) {
		const smlm_zephyr_characteristic_t rows = {
			.itself = &c->store,
			.service = c->service,
			.identifier = c->identifier,
			.description = c->description,
			.description_bytes = c->description_bytes,
			.service_is_short = smlm_bluetooth_is_short(c->service),
			.identifier_is_short =
			    smlm_bluetooth_is_short(c->identifier),
			.begins = before == NULL || !same_service(before, c),
			.reads = c->store.phone_reads,
			.writes = c->store.phone_writes,
			.listens = c->store.phone_listens,
		};

		if (!smlm_zephyr_bluetooth_add(&c->rows, &rows)) {
#ifndef SMLM_ZEPHYR_SEED_SERVES_A_PART
			/* Seeded fault: without this, the rest is served. */
			return (false);
#endif
		}
		before = c;
	}
	return (true);
}

/*
 * What a packet is made of, whose name is the default one where the bindings state none:
 * the end of the board's address tells it from others.
 */
typedef struct board_lines {
	smlm_advertisement_lines_t lines;	/* points to the rest too */
	uint8_t		default_name[sizeof(SMLM_BLUETOOTH_DEFAULT_NAME_START) -
			    1 + 4];
	const uint8_t	*services[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES +
			    CONSOLE_SERVICES];
} board_lines_t;

static void
make_default_name(board_lines_t *b)
{
	static const char digits[] = "0123456789ABCDEF";
	static const char start[] = SMLM_BLUETOOTH_DEFAULT_NAME_START;
	const uint32_t number = atomic_load_explicit(&address_number,
	    memory_order_relaxed);
	uint32_t at = sizeof(start) - 1;

	static_assert(sizeof(start) - 1 + 4 == sizeof(b->default_name));
	__builtin_memcpy(b->default_name, start, at);
	for (uint32_t shift = 16; shift > 0; shift -= 4)
		b->default_name[at++] =
		    (uint8_t)digits[number >> (shift - 4) & 0xF];
}

/* A load start, which has no program, lists the console's service. */
static void
state_lines(board_lines_t *b)
{
	const smlm_bluetooth_advertisement_t *a = stated.advertisement;
	smlm_advertisement_lines_t *lines = &b->lines;

	*lines = (smlm_advertisement_lines_t){ .services = b->services };
	if (a != NULL) {
		lines->name = a->name;
		lines->name_bytes = a->name_bytes;
		lines->listed = a->listed;
		lines->listed_bytes = a->listed_bytes;
		lines->key = a->key;
		lines->key_bytes = a->key_bytes;
	}
	if (lines->name_bytes == 0) {
		make_default_name(b);
		lines->name = b->default_name;
		lines->name_bytes = sizeof(b->default_name);
	}
	for (const smlm_bluetooth_characteristic_t *c = stated.table; c != NULL;
	    c = c->next)
		b->services[lines->service_count++] = c->service;
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	if (!has_console())
		return;
	b->services[lines->service_count++] = smlm_radio_console_service();
	if (smlm_radio_console_takes()) {
		lines->listed = smlm_radio_console_service();
		lines->listed_bytes = SMLM_BLUETOOTH_IDENTIFIER_BYTES;
	}
#endif
}

/*
 * What the thread keeps beside a wait in Zephyr is on its stack below Zephyr's own
 * frames.  So what is of no use then is another function's, which has returned.
 */
[[gnu::noinline]] static void
lay_packets(const smlm_advertisement_data_t *data,
    smlm_advertisement_packets_t *packets)
{
	board_lines_t board;

	state_lines(&board);
	smlm_advertisement_lay(&board.lines, data, packets);
}

/*
 * Has Zephyr take both packets, and answers whether it did.  Only lines that no
 * check admitted make one that does not fit, which has no whole fields.
 */
[[gnu::noinline]] static bool
hand_over(const smlm_advertisement_data_t *data)
{
	smlm_advertisement_packets_t packets;
	smlm_zephyr_advertising_t update;

	lay_packets(data, &packets);
	update = (smlm_zephyr_advertising_t){
		.advertisement = packets.advertisement.bytes,
		.scan_answer = packets.scan_answer.bytes,
		.advertisement_bytes = packets.advertisement.count,
		.scan_answer_bytes = packets.scan_answer.count,
		.interval_least = SMLM_BLUETOOTH_INTERVAL_LEAST,
		.interval_most = SMLM_BLUETOOTH_INTERVAL_MOST,
		.connectable = stated.table != NULL || has_console(),
	};
	return (update.advertisement_bytes <= SMLM_BLUETOOTH_PACKET_BYTES &&
	    update.scan_answer_bytes <= SMLM_BLUETOOTH_PACKET_BYTES &&
	    smlm_zephyr_bluetooth_advertise(&update));
}

static inline bool
is_to_retire(void)
{
	return (atomic_load_explicit(&driver, memory_order_acquire) != LIVES);
}

/*
 * Whether the phone's link is one that Bluetooth does not allow, which can last on for
 * good once the phone has gone.  Zephyr's request to end it would wait for the phone as the link
 * itself does, so nothing but the end of the host, which resets the controller, ends
 * it for sure.
 */
static bool
link_is_disallowed(void)
{
	bool disallowed;

	smlm_bluetooth_lock();
	disallowed = phone.disallowed;
	smlm_bluetooth_unlock();
	return (disallowed);
}

bool
smlm_bluetooth_tell(uint32_t link, const smlm_zephyr_rows_t *rows,
    const uint8_t *bytes, uint32_t count)
{
	smlm_zephyr_told_t told;

	for (;;) {
#ifndef SMLM_ZEPHYR_SEED_WAITS_FOR_PHONE
		/* Seeded fault: without this, a phone decides when a sending ends. */
		if (is_to_retire())
			return (false);
#endif
#ifndef SMLM_ZEPHYR_SEED_WAITS_FOR_NOBODY
		/* Seeded fault: without this, a phone that has gone does. */
		if (link_is_disallowed())
			return (true);
#endif
		told = smlm_zephyr_bluetooth_tell(link, rows, bytes, count);
		if (told != SMLM_ZEPHYR_TOLD_LATER)
			return (told == SMLM_ZEPHYR_TOLD);
#ifndef SMLM_ZEPHYR_SEED_PHONE_HOLDS_MESSAGES
		/* Seeded fault: without this, a phone that takes nothing holds up messages. */
		(void)smlm_messages_work();
#endif
		smlm_zephyr_bluetooth_pause();
	}
}

/*
 * Tells the phone of each change that is owed to it.  A change that comes meanwhile
 * wakes the thread again.
 */
[[gnu::noinline]] static void
send_debts(void)
{
	smlm_characteristic_sending_t sending;

	for (smlm_bluetooth_characteristic_t *c = stated.table; c != NULL;
	    c = c->next) {
		const uint8_t *bytes = sending.value.bytes;

		if (!smlm_characteristic_take_debt(&c->store, &sending))
			continue;
#ifdef SMLM_ZEPHYR_SEED_SENDS_VALUE
		/* Seeded fault: what is sent is the value, not the copy. */
		bytes = c->store.value.bytes;
#endif
		if (!smlm_bluetooth_tell(sending.listener, &c->rows, bytes,
		    sending.value.length))
			atomic_fetch_add_explicit(&refused, 1,
			    memory_order_relaxed);
#ifdef SMLM_ZEPHYR_SEED_END_SETTLES
		/* Seeded fault: the end of a sending settles what is owed by then. */
		(void)smlm_characteristic_take_debt(&c->store, &sending);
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
		smlm_advertising_stopped(&advertising);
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
	const smlm_advertisement_data_t *data;
	uint64_t again = SMLM_NEVER;

	while (may_advertise()) {
		bool taken;

		data = smlm_advertising_take(&advertising, smlm_zephyr_uptime_ms(),
		    &again);
		if (data == NULL)
			break;
		taken = hand_over(data);
		if (taken)
			note_advertising();
		smlm_advertising_ended(&advertising, taken,
		    smlm_zephyr_uptime_ms());
	}
	return (again);
}

/* Sets the name that a phone reads, and answers whether Zephyr has it. */
[[gnu::noinline]] static bool
set_name(void)
{
	board_lines_t board;

	state_lines(&board);
	return (smlm_zephyr_bluetooth_name(board.lines.name,
	    board.lines.name_bytes));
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
	atomic_store_explicit(&address_number,
	    (uint32_t)address_end[0] << 8 | address_end[1], memory_order_relaxed);
	if (!set_name() || !smlm_messages_begin())
		return (false);
	atomic_store_explicit(&started, true, memory_order_release);
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	/* A load start tells the person that it listens. */
	smlm_bluetooth_ring();
#endif
	return (true);
}

/* Waits for the pause behind a refusal, or until the thread is to retire. */
static void
pause_radio(void)
{
	const uint64_t until = smlm_zephyr_uptime_ms() +
	    SMLM_BLUETOOTH_UPDATE_PAUSE_MS;

	do
		smlm_zephyr_bluetooth_wait(until);
	while (!is_to_retire() && smlm_zephyr_uptime_ms() < until);
}

/* A host that did not end can only be ended again.  Behind it no callback comes. */
static void
end_radio(void)
{
	atomic_store_explicit(&started, false, memory_order_relaxed);
	while (!smlm_zephyr_bluetooth_disable())
		pause_radio();
}

/*
 * Ends the radio and starts it again, for as long as it takes, and answers whether it
 * has started: not where the thread is to retire.
 */
static bool
restart_radio(void)
{
	for (;;) {
		end_radio();
		if (is_to_retire())
			return (false);
		if (start_radio())
			return (true);
		smlm_messages_give_up();
		pause_radio();
	}
}

/* Behind the last store here nothing of the radio's leads to a place. */
static void
retire(void)
{
	end_radio();
	forget();
	atomic_store_explicit(&driver, ABSENT, memory_order_release);
	smlm_bluetooth_ring();
}

static inline uint64_t
sooner(uint64_t a, uint64_t b)
{
	return (a < b ? a : b);
}

/* A board that holds messages alone offers a phone nothing and does not advertise. */
void
smlm_zephyr_bluetooth_main(void)
{
	bool has_radio = start_radio();

	while (!is_to_retire()) {
		uint64_t again = SMLM_NEVER;

		if (link_is_disallowed()) {
			has_radio = restart_radio();
			/* It may have used up the wake to retire. */
			continue;
		}
		if (has_radio) {
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
			smlm_radio_console_tell();
#endif
			send_debts();
			if (is_bound() || has_console())
				again = update_advertising();
			again = sooner(again, smlm_messages_work());
		} else {
			smlm_messages_give_up();
		}
#ifdef SMLM_ZEPHYR_SEED_WAITS_FOR_ENGINE
		/* Seeded fault: a refused update waits for the program's next. */
		again = SMLM_NEVER;
#endif
		smlm_zephyr_bluetooth_wait(again);
	}
	retire();
}
