/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A Bluetooth characteristic over the scripted port.  Its source is compiled in
 * here with its copies counted.  What contexts share is out of its place without
 * the lock, so the script's steps are all the places where one can interrupt
 * another.
 */

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "characteristic.h"
#include "characteristic_script.h"
#include "fuzz_characteristic.h"
#include "smlm_phone_vectors.h"
#include "unit.h"

/* The copies that the source made, and their bytes. */
static uint32_t copies;
static uint32_t copied;

static void
count_copy(void *to, const void *from, size_t bytes)
{
	copies++;
	copied += (uint32_t)bytes;
	/* Whatever is copied is, on one side or the other, every context's. */
	smlm_characteristic_script.broken = smlm_characteristic_script.broken ||
	    !smlm_characteristic_script.locked;
	memcpy(to, from, bytes);
}

#define	__builtin_memcpy(to, from, bytes)	count_copy((to), (from), (bytes))

#include SMLM_CHARACTERISTIC_SOURCE

#define	COUNT_OF(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

enum { MOST = 4, LINK = 5, NEXT_LINK = 6 };

static smlm_characteristic_t characteristic;
static smlm_ready_t written;
static smlm_characteristic_t *const c = &characteristic;
static smlm_characteristic_script_t *const script = &smlm_characteristic_script;

/* A characteristic of at most most bytes whose first value is one 'F'. */
static void
renew(uint32_t most)
{
	memset(c, 0, sizeof(*c));
	smlm_characteristic_script_watch(c);
	c->most = most;
	c->ready = &written;
	written.signaled = 0;
	c->phone_reads = c->phone_writes = c->phone_listens = true;
	c->first = (smlm_characteristic_value_t){ .length = 1, .bytes = "F" };
	smlm_characteristic_reset(c, 1);
	copies = copied = 0;
}

static smlm_bluetooth_answer_t
phone_writes(const char *bytes)
{
	const smlm_characteristic_write_t write = {
	    .bytes = (const uint8_t *)bytes, .count = (uint32_t)strlen(bytes),
	    .asks = true };

	return (smlm_characteristic_phone_write(c, &write));
}

/* Whether the program could write. */
static bool
program_writes(const char *bytes)
{
	smlm_lent_t lent;

	if (!smlm_characteristic_lend_room(c, &lent))
		return (false);
	memcpy(lent.room, bytes, strlen(bytes));
	smlm_characteristic_replace(c, (uint32_t)strlen(bytes));
	return (true);
}

static bool
is(const smlm_characteristic_value_t *value, const char *bytes)
{
	return (value->length == strlen(bytes) &&
	    memcmp(value->bytes, bytes, value->length) == 0);
}

/* Whether these bytes are the value. */
static bool
now_is(const char *bytes)
{
	return (is(&script->guarded.value, bytes));
}

/* Whether the driver's thread finds a debt of these bytes to the link. */
static bool
tells(const char *bytes, uint32_t link)
{
	smlm_characteristic_sending_t sending;

	return (smlm_characteristic_take_debt(c, &sending) &&
	    is(&sending.value, bytes) && sending.listener == link);
}

static bool
tells_nothing(void)
{
	smlm_characteristic_sending_t sending;

	return (!smlm_characteristic_take_debt(c, &sending));
}

/* ------------------------------------------------------ the forms of a request */

static void
test_reads(smlm_unit_t *unit)
{
	static const char held[] = "wxyz";
	uint8_t bytes[SMLM_BLUETOOTH_VALUE_BYTES];
	uint32_t count;

	for (uint32_t i = 0; i < COUNT_OF(smlm_phone_read); i++) {
		const smlm_phone_read_t *r = &smlm_phone_read[i];

		renew(SMLM_BLUETOOTH_VALUE_BYTES);
		c->phone_reads = r->allowed != 0;
		script->guarded.value.length = r->held;
		SMLM_CHECK_EQ(unit, smlm_characteristic_phone_read(c, r->offset,
		    bytes, sizeof(bytes), &count), r->answer);
	}

	/* From every offset, into a room that is wide or narrow. */
	renew(MOST);
	SMLM_CHECK(unit, program_writes(held));
	for (uint32_t offset = 0; offset <= MOST; offset++) {
		for (uint32_t room = 0; room <= MOST; room++) {
			const uint32_t rest = MOST - offset;

			SMLM_CHECK_EQ(unit, smlm_characteristic_phone_read(c,
			    offset, bytes, room, &count),
			    SMLM_BLUETOOTH_ANSWER_SERVED);
			SMLM_CHECK_EQ(unit, count, rest < room ? rest : room);
			SMLM_CHECK(unit,
			    memcmp(bytes, &held[offset], count) == 0);
		}
	}
	SMLM_CHECK_EQ(unit, smlm_characteristic_phone_read(c, UINT32_MAX, bytes,
	    MOST, &count), SMLM_BLUETOOTH_ANSWER_OFFSET_PAST_END);
	SMLM_CHECK_EQ(unit, script->rings, 0);
	SMLM_CHECK(unit, !script->broken);
}

/* The one form is stored whole, counted and signaled; no other leaves a trace. */
static void
test_writes(smlm_unit_t *unit)
{
	static const uint8_t bytes[2 * SMLM_BLUETOOTH_VALUE_BYTES] = "abcdefg";
	const smlm_characteristic_value_t *value = &script->guarded.value;

	for (uint32_t i = 0; i < COUNT_OF(smlm_phone_write); i++) {
		const smlm_phone_write_t *w = &smlm_phone_write[i];
		const smlm_characteristic_write_t write = { .bytes = bytes,
		    .count = w->bytes, .offset = w->offset,
		    .asks = w->asks != 0, .part = w->whole == 0 };
		const bool served = w->answer == SMLM_BLUETOOTH_ANSWER_SERVED;

		renew(w->most);
		c->phone_writes = w->allowed != 0;
		SMLM_CHECK_EQ(unit, smlm_characteristic_phone_write(c, &write),
		    w->answer);
		SMLM_CHECK_EQ(unit, value->length, served ? w->bytes : 1);
		SMLM_CHECK(unit, memcmp(value->bytes, served ? bytes :
		    c->first.bytes, value->length) == 0);
		SMLM_CHECK_EQ(unit, c->ready->signaled, served);
		SMLM_CHECK_EQ(unit, script->rings, served);
		SMLM_CHECK_EQ(unit, smlm_characteristic_count(c), served);
		SMLM_CHECK(unit, !script->broken);
	}
}

/* A subscription is no write; one that is not offered is no subscription. */
static void
test_listens(smlm_unit_t *unit)
{
	renew(MOST);
	smlm_characteristic_phone_listens(c, LINK);
	SMLM_CHECK_EQ(unit, smlm_characteristic_count(c), 0);
	SMLM_CHECK_EQ(unit, c->ready->signaled, 0);
	SMLM_CHECK(unit, now_is("F"));

	renew(MOST);
	c->phone_listens = false;
	smlm_characteristic_phone_listens(c, LINK);
	SMLM_CHECK(unit, program_writes("a"));
	SMLM_CHECK(unit, tells_nothing());
}

/* ---------------------------------------------------------- the program's side */

static void
test_count(smlm_unit_t *unit)
{
	renew(MOST);
	for (uint32_t i = 0; i < 10; i++)
		SMLM_CHECK_EQ(unit, phone_writes("a"),
		    SMLM_BLUETOOTH_ANSWER_SERVED);
	SMLM_CHECK(unit, program_writes("p"));
	SMLM_CHECK_EQ(unit, smlm_characteristic_count(c), 10);
	SMLM_CHECK_EQ(unit, smlm_characteristic_count(c), 0);
	for (uint32_t i = 0; i < SMLM_BLUETOOTH_COUNT_MOST + 2; i++)
		(void)phone_writes("a");
	SMLM_CHECK_EQ(unit, smlm_characteristic_count(c),
	    SMLM_BLUETOOTH_COUNT_MOST);
	(void)phone_writes("a");
	SMLM_CHECK_EQ(unit, smlm_characteristic_count(c), 1);
}

/* One span at a time, whichever opening lent it and however it comes back. */
static void
test_span(smlm_unit_t *unit)
{
	smlm_lent_t lent;
	smlm_lent_t second;

	renew(MOST);
	SMLM_CHECK(unit, smlm_characteristic_lend_value(c, &lent));
	SMLM_CHECK_EQ(unit, lent.length, 1);
	SMLM_CHECK_EQ(unit, lent.bytes[0], 'F');
	SMLM_CHECK(unit, !smlm_characteristic_lend_value(c, &second));
	SMLM_CHECK(unit, !smlm_characteristic_lend_room(c, &second));
	smlm_characteristic_returned(c, 1);

	/* A failed callback, and a holder that ends in one, change nothing. */
	SMLM_CHECK(unit, smlm_characteristic_lend_room(c, &lent));
	SMLM_CHECK_EQ(unit, lent.length, MOST);
	SMLM_CHECK(unit, !smlm_characteristic_lend_value(c, &second));
	lent.room[0] = 'p';
	smlm_characteristic_discard(c);
	SMLM_CHECK(unit, smlm_characteristic_lend_room(c, &lent));
	lent.room[0] = 'p';
	smlm_characteristic_reset(c, 1);
	SMLM_CHECK(unit, now_is("F"));

	/* No bytes are a value too. */
	SMLM_CHECK(unit, program_writes(""));
	SMLM_CHECK(unit, smlm_characteristic_lend_value(c, &lent));
	SMLM_CHECK_EQ(unit, lent.length, 0);
	smlm_characteristic_returned(c, 0);
	SMLM_CHECK_EQ(unit, c->ready->signaled, 0);
	SMLM_CHECK(unit, !script->broken);
}

/* The next holder finds the first value and nothing of the last one's. */
static void
test_reset(smlm_unit_t *unit)
{
	renew(MOST);
	smlm_characteristic_phone_listens(c, LINK);
	(void)phone_writes("ab");
	SMLM_CHECK(unit, program_writes("cd"));
	smlm_characteristic_reset(c, 1);
	SMLM_CHECK(unit, now_is("F"));
	SMLM_CHECK_EQ(unit, smlm_characteristic_count(c), 0);
	SMLM_CHECK(unit, tells_nothing());

	/* The phone listens still, and what comes now is the next holder's. */
	(void)phone_writes("ef");
	SMLM_CHECK(unit, now_is("ef"));
	SMLM_CHECK_EQ(unit, smlm_characteristic_count(c), 1);
	SMLM_CHECK(unit, program_writes("gh"));
	SMLM_CHECK(unit, tells("gh", LINK));
}

/* ----------------------------------------------------------- telling the phone */

static void
test_telling(smlm_unit_t *unit)
{
	renew(MOST);
	SMLM_CHECK(unit, program_writes("a"));
	SMLM_CHECK_EQ(unit, script->wakes, 0);
	smlm_characteristic_phone_listens(c, LINK);
	SMLM_CHECK(unit, tells_nothing());

	/* Each change that stands alone, once. */
	SMLM_CHECK(unit, program_writes("b"));
	SMLM_CHECK_EQ(unit, script->wakes, 1);
	SMLM_CHECK(unit, tells("b", LINK));
	SMLM_CHECK(unit, tells_nothing());
	SMLM_CHECK(unit, program_writes("bc"));
	SMLM_CHECK(unit, tells("bc", LINK));

	/* The same bytes are no change, and of a burst the last is told. */
	SMLM_CHECK(unit, program_writes("bc"));
	SMLM_CHECK_EQ(unit, script->wakes, 2);
	SMLM_CHECK(unit, tells_nothing());
	SMLM_CHECK(unit, program_writes("d"));
	SMLM_CHECK(unit, program_writes("e"));
	SMLM_CHECK(unit, program_writes("e"));
	SMLM_CHECK(unit, tells("e", LINK));
	SMLM_CHECK(unit, tells_nothing());

	/* A phone's write cancels what was not taken, and is not told. */
	SMLM_CHECK(unit, program_writes("f"));
	(void)phone_writes("g");
	SMLM_CHECK(unit, tells_nothing());
	SMLM_CHECK(unit, program_writes("h"));
	SMLM_CHECK(unit, tells("h", LINK));
}

/* A debt is to the phone that listened, and to no other. */
static void
test_links(smlm_unit_t *unit)
{
	renew(MOST);
	smlm_characteristic_phone_listens(c, LINK);
	SMLM_CHECK(unit, program_writes("a"));
	smlm_characteristic_phone_listens(c, 0);
	SMLM_CHECK(unit, tells_nothing());
	SMLM_CHECK(unit, program_writes("b"));
	smlm_characteristic_phone_listens(c, NEXT_LINK);
	SMLM_CHECK(unit, tells_nothing());

	/* A phone that subscribes again is owed what it was owed. */
	SMLM_CHECK(unit, program_writes("c"));
	smlm_characteristic_phone_listens(c, NEXT_LINK);
	SMLM_CHECK(unit, tells("c", NEXT_LINK));
	SMLM_CHECK(unit, program_writes("d"));
	smlm_characteristic_phone_listens(c, LINK);
	SMLM_CHECK(unit, tells_nothing());
}

/* What happens while a sending waits leaves its copy, and is told after it. */
static void
test_sending_waits(smlm_unit_t *unit)
{
	smlm_characteristic_sending_t sending;

	renew(MOST);
	smlm_characteristic_phone_listens(c, LINK);
	SMLM_CHECK(unit, program_writes("a"));
	SMLM_CHECK(unit, smlm_characteristic_take_debt(c, &sending));
	(void)phone_writes("b");
	smlm_characteristic_reset(c, 1);
	SMLM_CHECK(unit, program_writes("c"));
	SMLM_CHECK(unit, is(&sending.value, "a"));
	SMLM_CHECK_EQ(unit, sending.listener, LINK);
	SMLM_CHECK(unit, tells("c", LINK));

	/* The phone leaves and another comes: the copy is still the first one's. */
	SMLM_CHECK(unit, program_writes("d"));
	SMLM_CHECK(unit, smlm_characteristic_take_debt(c, &sending));
	smlm_characteristic_phone_listens(c, 0);
	smlm_characteristic_phone_listens(c, NEXT_LINK);
	SMLM_CHECK(unit, is(&sending.value, "d"));
	SMLM_CHECK_EQ(unit, sending.listener, LINK);
	SMLM_CHECK(unit, tells_nothing());
	SMLM_CHECK(unit, program_writes("e"));
	SMLM_CHECK(unit, tells("e", NEXT_LINK));
}

/* ----------------------------------------------- one context at another's steps */

/* What a context does: the engine's, the phone's or the driver's thread. */
typedef enum {
	READ,
	WRITE,
	COUNT,
	RESET,
	PHONE_WRITE,
	PHONE_ECHOES,		/* writes what the program does */
	PHONE_READ,
	PHONE_LISTENS,
	PHONE_LEAVES,
	TELL,
	ACTIONS
} action_t;

/*
 * What two actions left and were answered.  It has no padding, and behind the
 * length of each value are zeros, so memcmp compares it.
 */
typedef struct {
	smlm_characteristic_value_t	bytes[ACTIONS];
	uint32_t			number[ACTIONS];
	smlm_characteristic_value_t	value;
	uint32_t			writes;
	uint32_t			listener;
	uint32_t			owed;
} outcome_t;

/* The action that interrupts another, at one of its steps, 0 for none. */
static struct {
	outcome_t	*outcome;
	action_t	 action;
	uint32_t	 interrupts_at;
	uint32_t	 steps_seen;
	bool		 running;
} other;

static uint32_t
context_of(action_t action)
{
	if (action == TELL)
		return (2);
	return (action >= PHONE_WRITE ? 1 : 0);
}

/* The program's callback, or the wait of a sending: bytes must stay as they are. */
static void
stay(const uint8_t *bytes, uint32_t length)
{
	uint8_t before[SMLM_BLUETOOTH_VALUE_BYTES];

	memcpy(before, bytes, length);
	script->step();
	script->broken = script->broken || memcmp(before, bytes, length) != 0;
}

static void
put(smlm_characteristic_value_t *value, const uint8_t *bytes, uint32_t length)
{
	value->length = length;
	memcpy(value->bytes, bytes, length);
}

static void
act(action_t action, outcome_t *outcome)
{
	smlm_characteristic_value_t *const bytes = &outcome->bytes[action];
	uint32_t *const number = &outcome->number[action];
	smlm_characteristic_sending_t sending;
	smlm_lent_t lent;

	switch (action) {
	case READ:
		*number = smlm_characteristic_lend_value(c, &lent);
		stay(lent.bytes, lent.length);
		put(bytes, lent.bytes, lent.length);
		smlm_characteristic_returned(c, lent.length);
		break;
	case WRITE:
		*number = smlm_characteristic_lend_room(c, &lent);
		memcpy(lent.room, "ppp", 3);
		stay(lent.room, 3);
		smlm_characteristic_replace(c, 3);
		break;
	case COUNT:
		*number = smlm_characteristic_count(c);
		break;
	case RESET:
		smlm_characteristic_reset(c, 1);
		break;
	case PHONE_WRITE:
		*number = phone_writes("ab");
		break;
	case PHONE_ECHOES:
		*number = phone_writes("ppp");
		break;
	case PHONE_READ:
		*number = smlm_characteristic_phone_read(c, 0, bytes->bytes, MOST,
		    &bytes->length);
		break;
	case PHONE_LISTENS:
		smlm_characteristic_phone_listens(c, NEXT_LINK);
		break;
	case PHONE_LEAVES:
		smlm_characteristic_phone_listens(c, 0);
		break;
	case TELL:
		if (!smlm_characteristic_take_debt(c, &sending))
			break;
		stay(sending.value.bytes, sending.value.length);
		put(bytes, sending.value.bytes, sending.value.length);
		*number = sending.listener;
		break;
	case ACTIONS:
	default:
		abort();
	}
}

static void
interrupt(void)
{
	if (other.running || ++other.steps_seen != other.interrupts_at)
		return;
	other.running = true;
	act(other.action, other.outcome);
	other.running = false;
}

/* The state in which there is something for each action to change. */
static void
prepare(outcome_t *outcome)
{
	renew(MOST);
	smlm_characteristic_phone_listens(c, LINK);
	(void)phone_writes("a");
	(void)program_writes("wxyz");
	memset(outcome, 0, sizeof(*outcome));
	memset(&other, 0, sizeof(other));
	other.outcome = outcome;
	script->step = interrupt;
}

static void
conclude(outcome_t *outcome)
{
	const smlm_characteristic_guarded_t *state = &script->guarded;

	put(&outcome->value, state->value.bytes, state->value.length);
	outcome->writes = state->writes;
	outcome->listener = state->listener;
	outcome->owed = state->owed;
}

static void
one_after_the_other(action_t first, action_t second, outcome_t *outcome)
{
	prepare(outcome);
	act(first, outcome);
	act(second, outcome);
	conclude(outcome);
}

/* An action that another interrupts, at any step, is as one before or after it. */
static void
test_interrupted(smlm_unit_t *unit)
{
	static outcome_t before, after, got;

	for (uint32_t pair = 0; pair < ACTIONS * ACTIONS; pair++) {
		const action_t action = (action_t)(pair / ACTIONS);
		const action_t second = (action_t)(pair % ACTIONS);
		uint32_t at = 0;

		if (context_of(action) == context_of(second))
			continue;
		one_after_the_other(second, action, &before);
		one_after_the_other(action, second, &after);
		for (;;) {
			prepare(&got);
			other.action = second;
			other.interrupts_at = ++at;
			act(action, &got);
			if (other.steps_seen < at)
				break;
			conclude(&got);
			SMLM_CHECK(unit, !script->broken);
			SMLM_CHECK(unit, memcmp(&got, &before, sizeof(got)) == 0 ||
			    memcmp(&got, &after, sizeof(got)) == 0);
		}
		SMLM_CHECK(unit, at > 2);
	}
}

/*
 * The engine looks at the flag whenever it can while a phone writes, and at the
 * doorbell for the last time: by then the program has found the write.
 */
static struct {
	smlm_characteristic_value_t	value;
	uint32_t			writes;
} found;

static void
observe(void)
{
	smlm_lent_t lent;

	if (other.running || c->ready->signaled == 0)
		return;
	other.running = true;
	c->ready->signaled = 0;
	found.writes += smlm_characteristic_count(c);
	(void)smlm_characteristic_lend_value(c, &lent);
	put(&found.value, lent.bytes, lent.length);
	smlm_characteristic_returned(c, lent.length);
	other.running = false;
}

static void
test_signal(smlm_unit_t *unit)
{
	renew(MOST);
	memset(&other, 0, sizeof(other));
	memset(&found, 0, sizeof(found));
	script->step = observe;
	(void)phone_writes("ab");
	SMLM_CHECK_EQ(unit, found.writes, 1);
	SMLM_CHECK(unit, is(&found.value, "ab"));
}

/* -------------------------------------------------------------------- the costs */

/* Each action makes one copy of the value's bytes at most, and a count none. */
static void
test_copies(smlm_unit_t *unit)
{
	static outcome_t outcome;
	static const struct {
		action_t	action;
		uint32_t	copies;
		uint32_t	bytes;
	} costs[] = { { READ, 1, 4 }, { WRITE, 1, 3 }, { COUNT, 0, 0 },
	    { RESET, 1, 1 }, { PHONE_WRITE, 1, 2 },
	    { PHONE_READ, 1, 4 }, { PHONE_LISTENS, 0, 0 }, { TELL, 1, 4 } };

	for (uint32_t i = 0; i < COUNT_OF(costs); i++) {
		prepare(&outcome);
		copies = copied = 0;
		act(costs[i].action, &outcome);
		SMLM_CHECK_EQ(unit, copies, costs[i].copies);
		SMLM_CHECK_EQ(unit, copied, costs[i].bytes);
	}

	/* A write of the bytes that are there copies nothing. */
	renew(MOST);
	SMLM_CHECK(unit, program_writes("F"));
	SMLM_CHECK_EQ(unit, copies, 0);
}

/* -------------------------------------------------------------- the fuzz target */

static void
test_fuzz_corpus(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < SMLM_FUZZ_CHARACTERISTIC_SEEDS; i++) {
		const smlm_fuzz_characteristic_seed_t *seed =
		    &smlm_fuzz_characteristic_seeds[i];

		memset(script, 0, sizeof(*script));
		SMLM_CHECK(unit, smlm_fuzz_characteristic(seed->bytes, seed->size));
		SMLM_CHECK(unit, !script->broken);
	}
}

/* Every committed finding of the fuzz target replays. */
static void
test_findings_replay(smlm_unit_t *unit)
{
	static uint8_t input[1u << 12];
	char path[1024];
	struct dirent *entry;
	DIR *dir = opendir(SMLM_FUZZ_CHARACTERISTIC_FINDINGS);

	SMLM_CHECK(unit, dir != NULL);
	memset(script, 0, sizeof(*script));
	while ((entry = readdir(dir)) != NULL) {
		FILE *file;

		if (entry->d_name[0] == '.' ||
		    strcmp(entry->d_name, "README.md") == 0)
			continue;
		(void)snprintf(path, sizeof(path), "%s/%s",
		    SMLM_FUZZ_CHARACTERISTIC_FINDINGS, entry->d_name);
		file = fopen(path, "rb");
		if (file == NULL || !smlm_fuzz_characteristic(input,
		    fread(input, 1, sizeof(input), file)))
			smlm_unit_fail(unit, __FILE__, __LINE__, entry->d_name);
		if (file != NULL)
			fclose(file);
	}
	closedir(dir);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_reads),
	SMLM_UNIT_CASE(test_writes),
	SMLM_UNIT_CASE(test_listens),
	SMLM_UNIT_CASE(test_count),
	SMLM_UNIT_CASE(test_span),
	SMLM_UNIT_CASE(test_reset),
	SMLM_UNIT_CASE(test_telling),
	SMLM_UNIT_CASE(test_links),
	SMLM_UNIT_CASE(test_sending_waits),
	SMLM_UNIT_CASE(test_interrupted),
	SMLM_UNIT_CASE(test_signal),
	SMLM_UNIT_CASE(test_copies),
	SMLM_UNIT_CASE(test_fuzz_corpus),
	SMLM_UNIT_CASE(test_findings_replay),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT_OF(cases), argc, argv));
}
