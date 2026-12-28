/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a board advertises, over a radio that the test plays: both packets of
 * every board of the specification; what a process and its reset change of
 * them; and the updates that reach the radio, each interrupted at every step,
 * and refused at either of the two steps in which a radio's stack takes it.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "advertisement.h"
#include "bluetooth_port.h"
#include "smlm_advertisement_vectors.h"
#include "smlmicro.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

static bool
same_packet(const smlm_advertisement_packet_t *a,
    const smlm_advertisement_packet_t *b)
{
	return (a->count == b->count && a->count <= sizeof(a->bytes) &&
	    memcmp(a->bytes, b->bytes, a->count) == 0);
}

static bool
same_packets(const smlm_advertisement_packets_t *a,
    const smlm_advertisement_packets_t *b)
{
	return (same_packet(&a->advertisement, &b->advertisement) &&
	    same_packet(&a->scan_answer, &b->scan_answer));
}

static const smlm_advertisement_vector_t *
vector(const char *name)
{
	for (uint32_t i = 0; i < COUNT(smlm_advertisement_vector); i++) {
		if (strcmp(smlm_advertisement_vector[i].name, name) == 0)
			return (&smlm_advertisement_vector[i]);
	}
	abort();
}

/* ---------------------------------------------------- the port and radio */

enum { UPDATES_MOST = 50, WANTED_MOST = 8 };

static smlm_advertisement_t advertisement;
static smlm_advertising_t advertising;

/* What the board that is tested states. */
static const smlm_advertisement_lines_t *lines_of_board;

static struct {
	smlm_advertisement_packets_t	air;	/* what the radio sends */
	uint32_t		refuses;	/* step 1 or 2, or 0 for none */
	uint32_t		updates;	/* begun */
	uint32_t		wakes;
	bool			locked;
	bool			broken;	/* a breach of the contract */
	/* What the program has advertised, in turn. */
	smlm_advertisement_data_t wanted[WANTED_MOST];
	uint32_t		wanted_count;
} radio;

/* What another context does at one of the steps, counted from 0. */
static struct {
	void		(*act)(void);	/* null once it has */
	uint32_t	at;
	uint32_t	step;
} interruption;

static void
step(void)
{
	void (*act)(void) = interruption.act;

	if (act != NULL && interruption.step++ == interruption.at) {
		interruption.act = NULL;
		act();
	}
}

void
smlm_bluetooth_lock(void)
{
	step();
	radio.broken = radio.broken || radio.locked;
	radio.locked = true;
}

void
smlm_bluetooth_unlock(void)
{
	radio.broken = radio.broken || !radio.locked;
	radio.locked = false;
	step();
}

void
smlm_bluetooth_wake(void)
{
	radio.broken = radio.broken || radio.locked;
	radio.wakes++;
}

/*
 * Whether the packets are those of the thread's copy, whatever is wanted by
 * now, and the copy is one whole data that the program advertised, or none.
 */
static bool
are_of_one_moment(const smlm_advertisement_packets_t *packets)
{
	const smlm_advertisement_data_t *handed = &advertisement.handed;
	smlm_advertisement_packets_t expected;
	bool known = !handed->present;

	for (uint32_t i = 0; i < radio.wanted_count; i++) {
		const smlm_advertisement_data_t *wanted = &radio.wanted[i];

		known = known || (handed->count == wanted->count &&
		    memcmp(handed->bytes, wanted->bytes, wanted->count) == 0);
	}
	smlm_advertisement_lay(lines_of_board, handed, &expected);
	return (known && same_packets(packets, &expected));
}

/* The radio's stack takes the advertisement, then the answer to a scan. */
static bool
update(const smlm_advertisement_packets_t *packets)
{
	radio.updates++;
	step();
	radio.broken = radio.broken || !are_of_one_moment(packets) ||
	    !smlm_advertising_outstanding(&advertising);
	if (radio.refuses == 1)
		return (false);
	radio.air.advertisement = packets->advertisement;
	step();
	if (radio.refuses == 2)
		return (false);
	radio.air.scan_answer = packets->scan_answer;
	step();
	return (true);
}

/* Runs the thread until it waits, and answers the time until which it does. */
static uint64_t
run_thread(uint64_t now)
{
	const smlm_advertisement_data_t *data;
	smlm_advertisement_packets_t packets;
	uint64_t again;

	while ((data = smlm_advertising_take(&advertising, now, &again)) != NULL &&
	    radio.updates < UPDATES_MOST) {
		smlm_advertisement_lay(lines_of_board, data, &packets);
		smlm_advertising_ended(&advertising, update(&packets), now);
	}
	return (again);
}

static void
begin(const smlm_advertisement_vector_t *v)
{
	lines_of_board = &v->lines;
	smlm_advertisement_begin(&advertisement, v->lines.data_bytes);
	smlm_advertising_begin(&advertising, &advertisement);
}

/* A board that advertises, with nothing yet of its program. */
static void
start(const smlm_advertisement_vector_t *v)
{
	memset(&radio, 0, sizeof(radio));
	memset(&interruption, 0, sizeof(interruption));
	begin(v);
	run_thread(0);
	radio.updates = 0;
}

/* ------------------------------------------------------------ the program */

static bool
advertise(const uint8_t *bytes, uint32_t count)
{
	smlm_lent_t lent;

	if (!smlm_advertisement_lend_room(&advertisement, &lent) ||
	    radio.wanted_count == WANTED_MOST)
		return (false);
	for (uint32_t i = 0; i < count; i++) {
		lent.room[i] = bytes[i];
		radio.wanted[radio.wanted_count].bytes[i] = bytes[i];
	}
	radio.wanted[radio.wanted_count++].count = count;
	smlm_advertisement_accept(&advertisement, count);
	return (true);
}

static const uint8_t older[] = { 0xA1, 0xA2 };
static const uint8_t newer[] = { 0xB1 };

/* The packets of a board with data that no vector has. */
static smlm_advertisement_packets_t
packets_with(const smlm_advertisement_vector_t *v, const uint8_t *bytes,
    uint32_t count)
{
	smlm_advertisement_data_t data = { .count = count, .present = true };
	smlm_advertisement_packets_t packets;

	memcpy(data.bytes, bytes, count);
	smlm_advertisement_lay(&v->lines, &data, &packets);
	return (packets);
}

static void
reset(void)
{
	smlm_advertisement_reset(&advertisement, 1);
}

static void
advertise_newer(void)
{
	advertise(newer, sizeof(newer));
}

static void
run_thread_beside(void)
{
	run_thread(0);
}

/* --------------------------------------------------------------- the cases */

static void
test_packets(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < COUNT(smlm_advertisement_vector); i++) {
		const smlm_advertisement_vector_t *v =
		    &smlm_advertisement_vector[i];
		smlm_advertisement_data_t data = { 0 };
		smlm_advertisement_packets_t packets;

		smlm_advertisement_lay(&v->lines, &data, &packets);
		SMLM_CHECK(unit, same_packets(&packets, &v->empty));
		data.present = v->lines.key_bytes > 0;
		data.count = v->lines.data_bytes;
		smlm_advertisement_lay(&v->lines, &data, &packets);
		SMLM_CHECK(unit, same_packets(&packets, &v->full));
		smlm_advertisement_lay(&v->lines, &v->data, &packets);
		SMLM_CHECK(unit, same_packets(&packets, &v->now));
	}
}

/* A packet that does not fit says how many bytes it has, and writes no more. */
static void
test_too_long(smlm_unit_t *unit)
{
	const smlm_advertisement_vector_t *v = vector("brim");
	static const uint8_t name[SMLM_BLUETOOTH_NAME_BYTES + 1] = { 'a' };
	smlm_advertisement_data_t data = { .present = true };
	smlm_advertisement_lines_t lines = v->lines;
	smlm_advertisement_packets_t *packets = smlm_unit_alloc(sizeof(*packets));

	data.count = lines.data_bytes + 1;
	lines.name = name;
	lines.name_bytes = sizeof(name);
	smlm_advertisement_lay(&lines, &data, packets);
	SMLM_CHECK_EQ(unit, packets->advertisement.count,
	    SMLM_BLUETOOTH_PACKET_BYTES + 1);
	SMLM_CHECK_EQ(unit, packets->scan_answer.count,
	    SMLM_BLUETOOTH_PACKET_BYTES + 1);
	free(packets);
}

/* Fields that begin behind the end of a packet leave the other one alone. */
static void
test_lists_behind_the_end(smlm_unit_t *unit)
{
	const smlm_advertisement_vector_t *v = vector("beacon");
	const uint8_t *short_one = vector("battery")->lines.services[0];
	uint8_t listed[SMLM_BLUETOOTH_LIST_BYTES];
	smlm_advertisement_data_t data = v->data;
	smlm_advertisement_lines_t lines = v->lines;
	smlm_advertisement_packets_t packets;

	/* Every second one is long, and data of the greatest length is first. */
	for (uint32_t i = 0; i < SMLM_BLUETOOTH_LISTED_MOST; i++) {
		uint8_t *at = &listed[i * SMLM_BLUETOOTH_IDENTIFIER_BYTES];

		memcpy(at, short_one, SMLM_BLUETOOTH_IDENTIFIER_BYTES);
		at[0] = i % 2;
	}
	lines.listed = listed;
	lines.listed_bytes = sizeof(listed);
	lines.name = NULL;
	lines.name_bytes = 0;
	smlm_advertisement_lay(&lines, &data, &packets);
	SMLM_CHECK_EQ(unit, packets.advertisement.count,
	    SMLM_BLUETOOTH_PACKET_BYTES +
	    2 * SMLM_BLUETOOTH_FIELD_HEADER_BYTES +
	    7 * SMLM_BLUETOOTH_SHORT_BYTES +
	    6 * SMLM_BLUETOOTH_IDENTIFIER_BYTES);
	SMLM_CHECK_EQ(unit, packets.scan_answer.count,
	    SMLM_BLUETOOTH_FIELD_HEADER_BYTES);
	for (uint32_t i = SMLM_BLUETOOTH_FIELD_HEADER_BYTES;
	    i < SMLM_BLUETOOTH_PACKET_BYTES; i++)
		SMLM_CHECK_EQ(unit, packets.scan_answer.bytes[i], 0);
}

/* The start is the first update, and has no field of data. */
static void
test_start(smlm_unit_t *unit)
{
	const smlm_advertisement_vector_t *v = vector("porch");
	uint64_t again;

	memset(&radio, 0, sizeof(radio));
	begin(v);
	SMLM_CHECK(unit, smlm_advertising_outstanding(&advertising));
	again = run_thread(0);
	SMLM_CHECK(unit, again == SMLM_NEVER);
	SMLM_CHECK_EQ(unit, radio.updates, 1);
	SMLM_CHECK(unit, same_packets(&radio.air, &v->empty));
	SMLM_CHECK(unit, !smlm_advertising_outstanding(&advertising));
	SMLM_CHECK(unit, !radio.broken);
}

/* A board without the device advertises, and is woken for no data. */
static void
test_no_device(smlm_unit_t *unit)
{
	const smlm_advertisement_data_t *data;
	uint64_t again;

	memset(&radio, 0, sizeof(radio));
	smlm_advertising_begin(&advertising, NULL);
	SMLM_CHECK(unit, smlm_advertising_outstanding(&advertising));
	data = smlm_advertising_take(&advertising, 0, &again);
	SMLM_CHECK(unit, data != NULL && !data->present && data->count == 0);
	smlm_advertising_ended(&advertising, true, 0);
	SMLM_CHECK(unit, !smlm_advertising_outstanding(&advertising));
	SMLM_CHECK(unit, smlm_advertising_take(&advertising, 0, &again) == NULL);
	SMLM_CHECK(unit, again == SMLM_NEVER);
	smlm_advertising_stopped(&advertising);
	SMLM_CHECK(unit, smlm_advertising_outstanding(&advertising));
}

/* What each board's program advertises, one of them no bytes, is on the air. */
static void
test_advertise(smlm_unit_t *unit)
{
	uint32_t boards = 0;

	for (uint32_t i = 0; i < COUNT(smlm_advertisement_vector); i++) {
		const smlm_advertisement_vector_t *v =
		    &smlm_advertisement_vector[i];

		if (!v->data.present)
			continue;
		boards++;
		start(v);
		SMLM_CHECK(unit, advertise(v->data.bytes, v->data.count));
		SMLM_CHECK(unit,
		    smlm_advertising_outstanding(&advertising));
		run_thread(0);
		SMLM_CHECK(unit, same_packets(&radio.air, &v->now));
		SMLM_CHECK(unit,
		    !smlm_advertising_outstanding(&advertising));
		SMLM_CHECK(unit, !radio.broken);
	}
	SMLM_CHECK(unit, boards >= 4);
}

/* Room is lent once at a time, and what is written there counts when closed. */
static void
test_room(smlm_unit_t *unit)
{
	const smlm_advertisement_vector_t *v = vector("porch");
	smlm_lent_t lent, second;

	start(v);
	SMLM_CHECK(unit, smlm_advertisement_lend_room(&advertisement, &lent));
	SMLM_CHECK_EQ(unit, lent.length, v->lines.data_bytes);
	lent.room[0] = 1;
	SMLM_CHECK(unit,
	    !smlm_advertisement_lend_room(&advertisement, &second));
	smlm_advertisement_discard(&advertisement);
	SMLM_CHECK(unit, !smlm_advertising_outstanding(&advertising));

	/* A holder that ends with room lent leaves the room free, and no data. */
	SMLM_CHECK(unit, smlm_advertisement_lend_room(&advertisement, &lent));
	reset();
	SMLM_CHECK(unit, !smlm_advertising_outstanding(&advertising));
	SMLM_CHECK_EQ(unit, radio.wakes, 0);
	SMLM_CHECK(unit, advertise(newer, sizeof(newer)));
	SMLM_CHECK(unit, !radio.broken);
}

/* Of a burst the radio is handed the last alone; the same bytes are nothing. */
static void
test_burst(smlm_unit_t *unit)
{
	const smlm_advertisement_vector_t *v = vector("porch");
	const smlm_advertisement_packets_t last = packets_with(v, newer,
	    sizeof(newer));

	start(v);
	advertise(older, sizeof(older));
	advertise(older, 0);
	advertise(newer, sizeof(newer));
	SMLM_CHECK_EQ(unit, radio.wakes, 3);
	run_thread(0);
	SMLM_CHECK_EQ(unit, radio.updates, 1);
	SMLM_CHECK(unit, same_packets(&radio.air, &last));

	advertise(newer, sizeof(newer));
	run_thread(0);
	SMLM_CHECK_EQ(unit, radio.wakes, 3);
	SMLM_CHECK_EQ(unit, radio.updates, 1);

	/* What came and went before the thread ran is no update either. */
	advertise(older, sizeof(older));
	advertise(newer, sizeof(newer));
	run_thread(0);
	SMLM_CHECK_EQ(unit, radio.updates, 1);
	SMLM_CHECK(unit, !radio.broken);
}

/*
 * Runs the thread over an update with the older data, and another context's
 * act at one of the thread's steps.  Answers whether there is such a step.
 */
static bool
interrupted_at(const smlm_advertisement_vector_t *v, uint32_t at,
    void (*act)(void))
{
	start(v);
	advertise(older, sizeof(older));
	radio.wakes = 0;
	interruption.step = 0;
	interruption.at = at;
	interruption.act = act;
	run_thread(0);
	if (interruption.act != NULL)
		return (false);
	/* The thread waited before the act or after it: the wake is kept. */
	if (radio.wakes > 0)
		run_thread(0);
	return (true);
}

/*
 * A reset, and a newer advertise, at each step of an update: what they want is
 * on the air in the end, by an update that follows the one under way.
 */
static void
test_changes_at_each_step(smlm_unit_t *unit)
{
	const smlm_advertisement_vector_t *v = vector("porch");
	const smlm_advertisement_packets_t with_newer = packets_with(v, newer,
	    sizeof(newer));
	uint32_t steps, followed = 0;

	for (steps = 0; interrupted_at(v, steps, reset); steps++) {
		SMLM_CHECK_EQ(unit, radio.wakes, 1);
		SMLM_CHECK(unit, same_packets(&radio.air, &v->empty));
		SMLM_CHECK(unit,
		    !smlm_advertising_outstanding(&advertising));
		SMLM_CHECK(unit, radio.updates == 0 || radio.updates == 2);
		followed += radio.updates == 2;
		SMLM_CHECK(unit, !radio.broken);
	}
	/* Before the copy is taken; and after it, between the radio's steps. */
	SMLM_CHECK(unit, steps - followed >= 1 && followed >= 6);

	for (steps = 0; interrupted_at(v, steps, advertise_newer); steps++) {
		SMLM_CHECK(unit, same_packets(&radio.air, &with_newer));
		SMLM_CHECK(unit,
		    !smlm_advertising_outstanding(&advertising));
		SMLM_CHECK(unit, !radio.broken);
	}
	SMLM_CHECK(unit, steps >= 7);
}

/* The thread runs at each step of an advertise and of a reset. */
static void
test_thread_at_each_step(smlm_unit_t *unit)
{
	static void (*const acts[])(void) = { advertise_newer, reset };
	const smlm_advertisement_vector_t *v = vector("porch");
	const smlm_advertisement_packets_t after[] = { packets_with(v, newer,
	    sizeof(newer)),
	    v->empty };

	for (uint32_t i = 0; i < COUNT(acts); i++) {
		uint32_t at = 0;

		for (;; at++) {
			start(v);
			advertise(older, sizeof(older));
			interruption.at = at;
			interruption.act = run_thread_beside;
			acts[i]();
			if (interruption.act != NULL)
				break;
			run_thread(0);
			SMLM_CHECK(unit, same_packets(&radio.air, &after[i]));
			SMLM_CHECK(unit, !smlm_advertising_outstanding(
			    &advertising));
			SMLM_CHECK(unit, !radio.broken);
		}
		SMLM_CHECK_EQ(unit, at, 2);
	}
}

/*
 * A board that no longer advertises has an update outstanding whatever the radio
 * took before, and one that was refused keeps its pause.
 */
static void
test_stopped(smlm_unit_t *unit)
{
	const smlm_advertisement_vector_t *v = vector("porch");

	start(v);
	advertise(older, sizeof(older));
	run_thread(0);
	SMLM_CHECK(unit, !smlm_advertising_outstanding(&advertising));
	smlm_advertising_stopped(&advertising);
	SMLM_CHECK(unit, smlm_advertising_outstanding(&advertising));
	radio.refuses = 1;
	SMLM_CHECK(unit, run_thread(0) == SMLM_BLUETOOTH_UPDATE_PAUSE_MS);
	SMLM_CHECK_EQ(unit, radio.updates, 2);
	smlm_advertising_stopped(&advertising);
	SMLM_CHECK(unit, run_thread(0) == SMLM_BLUETOOTH_UPDATE_PAUSE_MS);
	SMLM_CHECK_EQ(unit, radio.updates, 2);
	radio.refuses = 0;
	run_thread(SMLM_BLUETOOTH_UPDATE_PAUSE_MS);
	SMLM_CHECK_EQ(unit, radio.updates, 3);
	SMLM_CHECK(unit, !smlm_advertising_outstanding(&advertising));
}

/*
 * An update that is refused, at either step, stays outstanding and is tried
 * again whole after the pause, whatever is wanted meanwhile.
 */
static void
test_refused(smlm_unit_t *unit)
{
	enum { NOW = 5000, PAUSED = NOW + SMLM_BLUETOOTH_UPDATE_PAUSE_MS };
	const smlm_advertisement_vector_t *v = vector("porch");
	const smlm_advertisement_packets_t before = packets_with(v, older,
	    sizeof(older));

	for (uint32_t refuses = 1; refuses <= 2; refuses++) {
		uint64_t again;

		start(v);
		advertise(older, sizeof(older));
		run_thread(0);
		SMLM_CHECK_EQ(unit, radio.updates, 1);

		radio.refuses = refuses;
		advertise(newer, sizeof(newer));
		again = run_thread(NOW);
		SMLM_CHECK_EQ(unit, radio.updates, 2);
		SMLM_CHECK(unit, again == PAUSED);
		SMLM_CHECK(unit,
		    smlm_advertising_outstanding(&advertising));

		/* Neither a reset nor data ends the pause. */
		reset();
		again = run_thread(NOW);
		SMLM_CHECK_EQ(unit, radio.updates, 2);
		SMLM_CHECK(unit, again == PAUSED);

		/*
		 * The data that the radio had before the refusal is wanted
		 * again.  What it sends now is not known, so that is no end.
		 */
		advertise(older, sizeof(older));
		SMLM_CHECK(unit,
		    smlm_advertising_outstanding(&advertising));
		again = run_thread(PAUSED - 1);
		SMLM_CHECK_EQ(unit, radio.updates, 2);
		SMLM_CHECK(unit, again == PAUSED);

		radio.refuses = 0;
		memset(&radio.air, 0, sizeof(radio.air));
		again = run_thread(PAUSED);
		SMLM_CHECK(unit, again == SMLM_NEVER);
		SMLM_CHECK_EQ(unit, radio.updates, 3);
		SMLM_CHECK(unit, same_packets(&radio.air, &before));
		SMLM_CHECK(unit,
		    !smlm_advertising_outstanding(&advertising));
		SMLM_CHECK(unit, !radio.broken);
	}
}

/* A radio that refuses for good costs one try for each pause. */
static void
test_refused_for_good(smlm_unit_t *unit)
{
	uint64_t now = 0;

	start(vector("porch"));
	advertise(older, sizeof(older));
	radio.refuses = 1;
	for (uint32_t i = 1; i <= 5; i++) {
		now = run_thread(now);
		SMLM_CHECK(unit, now == i * SMLM_BLUETOOTH_UPDATE_PAUSE_MS);
		SMLM_CHECK_EQ(unit, radio.updates, i);
	}
	SMLM_CHECK(unit, smlm_advertising_outstanding(&advertising));
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_packets),
	SMLM_UNIT_CASE(test_too_long),
	SMLM_UNIT_CASE(test_lists_behind_the_end),
	SMLM_UNIT_CASE(test_start),
	SMLM_UNIT_CASE(test_no_device),
	SMLM_UNIT_CASE(test_advertise),
	SMLM_UNIT_CASE(test_room),
	SMLM_UNIT_CASE(test_burst),
	SMLM_UNIT_CASE(test_changes_at_each_step),
	SMLM_UNIT_CASE(test_thread_at_each_step),
	SMLM_UNIT_CASE(test_stopped),
	SMLM_UNIT_CASE(test_refused),
	SMLM_UNIT_CASE(test_refused_for_good),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
