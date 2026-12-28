/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the program that reaches the watch decides (watch_link.h), over a model. */

#include <string.h>

#include "unit.h"
#include "watch_link.h"

/* The radio: what it was told, how often, and what smlm was handed. */
static struct {
	int		 scans;
	int		 connects;
	void		*peer;
	char		 wrote[256];
	size_t		 wrote_count;
	int		 writes;
	char		 told[256];
	size_t		 told_count;
	int		 ends;
	watch_end_t	 end;
} model;

static watch_link_t	link_of;
static int		watches[2];

static void
scan(void *context)
{
	(void)context;
	model.scans++;
}

static void
connect(void *context, void *peer)
{
	(void)context;
	model.connects++;
	model.peer = peer;
}

static void
write_bytes(void *context, const uint8_t *bytes, size_t count)
{
	(void)context;
	memcpy(model.wrote + model.wrote_count, bytes, count);
	model.wrote_count += count;
	model.writes++;
}

static void
tell(void *context, const uint8_t *bytes, size_t count)
{
	(void)context;
	memcpy(model.told + model.told_count, bytes, count);
	model.told_count += count;
}

static void
end(void *context, watch_end_t why)
{
	(void)context;
	model.ends++;
	model.end = why;
}

static const watch_radio_t	radio = { .scan = scan, .connect = connect,
	.write = write_bytes, .tell = tell, .end = end };

static void
input(const char *text)
{
	watch_link_input(&link_of, (const uint8_t *)text, strlen(text));
}

/* Has ended once, for that reason. */
static bool
ended(watch_end_t why)
{
	return (model.ends == 1 && model.end == why);
}

static bool
has_written(const char *text)
{
	return (model.wrote_count == strlen(text) &&
	    memcmp(model.wrote, text, model.wrote_count) == 0);
}

static void
begin(void)
{
	memset(&model, 0, sizeof(model));
	watch_link_begin(&link_of, &radio, 0);
}

/* A link at 3000 ms, whose writes have so much room. */
static void
begin_linked(size_t room)
{
	begin();
	watch_link_radio(&link_of, WATCH_RADIO_ON, 0);
	watch_link_found(&link_of, &watches[0], 1000);
	watch_link_tick(&link_of, 3000);
	watch_link_ready(&link_of, room);
}

static void
test_search(smlm_unit_t *unit)
{
	begin_linked(20);
	SMLM_CHECK(unit, model.scans == 1 && model.connects == 1 &&
	    model.peer == &watches[0] && link_of.stage == WATCH_LINKED);
	/* None, by the end of the search. */
	begin();
	watch_link_radio(&link_of, WATCH_RADIO_ON, 1000);
	watch_link_tick(&link_of, 60999);
	SMLM_CHECK_EQ(unit, model.ends, 0);
	watch_link_tick(&link_of, 61000);
	SMLM_CHECK(unit, ended(WATCH_END_NONE));
	/* One that is found again and again, and then another. */
	begin();
	watch_link_radio(&link_of, WATCH_RADIO_ON, 0);
	watch_link_found(&link_of, &watches[0], 1000);
	watch_link_found(&link_of, &watches[0], 1500);
	SMLM_CHECK_EQ(unit, model.ends, 0);
	watch_link_found(&link_of, &watches[1], 1900);
	SMLM_CHECK(unit, ended(WATCH_END_SEVERAL) && model.connects == 0);
	/* Nothing more is done behind an end. */
	watch_link_tick(&link_of, 100000);
	watch_link_said(&link_of, (const uint8_t *)"a", 1);
	watch_link_input(&link_of, NULL, 0);
	SMLM_CHECK(unit, model.ends == 1 && model.connects == 0 &&
	    model.told_count == 0);
}

static void
test_radio(smlm_unit_t *unit)
{
	begin();
	watch_link_radio(&link_of, WATCH_RADIO_REFUSED, 0);
	SMLM_CHECK(unit, ended(WATCH_END_REFUSED) && model.scans == 0);
	begin();
	watch_link_radio(&link_of, WATCH_RADIO_OFF, 0);
	SMLM_CHECK(unit, ended(WATCH_END_OFF));
	/* The person never answered whether it may. */
	begin();
	watch_link_tick(&link_of, 60000);
	SMLM_CHECK(unit, ended(WATCH_END_REFUSED));
	/* The system starts its radio anew: nothing that was linked holds. */
	begin();
	watch_link_radio(&link_of, WATCH_RADIO_UNKNOWN, 0);
	SMLM_CHECK_EQ(unit, model.ends, 0);
	begin_linked(20);
	watch_link_radio(&link_of, WATCH_RADIO_UNKNOWN, 4000);
	SMLM_CHECK(unit, ended(WATCH_END_FAILED));
	begin_linked(20);
	watch_link_radio(&link_of, WATCH_RADIO_OFF, 4000);
	SMLM_CHECK(unit, ended(WATCH_END_OFF));
}

/* A write at a time, none longer than the room, and what is said as it comes. */
static void
test_bytes(smlm_unit_t *unit)
{
	begin_linked(4);
	input("abcdefghi\n");
	SMLM_CHECK(unit, has_written("abcd"));
	watch_link_written(&link_of, true);
	input("jk\n");
	SMLM_CHECK(unit, has_written("abcdefgh") && model.writes == 2);
	for (int i = 0; i < 4; i++)
		watch_link_written(&link_of, true);
	SMLM_CHECK(unit, has_written("abcdefghi\njk\n") && model.writes == 4);
	watch_link_said(&link_of, (const uint8_t *)"lo", 2);
	watch_link_said(&link_of, (const uint8_t *)"ader\n", 5);
	SMLM_CHECK(unit, model.told_count == 7 &&
	    memcmp(model.told, "loader\n", 7) == 0);
	/* A write that was refused takes the rest of its line along. */
	begin_linked(4);
	input("abcdefgh\n");
	watch_link_written(&link_of, false);
	input("ij\n");
	SMLM_CHECK(unit, has_written("abcdij\n"));
	/* A console that takes no bytes is given none. */
	begin_linked(0);
	input("abc\n");
	SMLM_CHECK(unit, model.writes == 0);
	watch_link_input(&link_of, NULL, 0);
	SMLM_CHECK(unit, ended(WATCH_END_CLOSED));
}

/* More than the room for what waits: a line that does not fit is dropped whole. */
static void
test_full(smlm_unit_t *unit)
{
	static uint8_t line[WATCH_QUEUE];

	begin_linked(1);
	watch_link_input(&link_of, line, sizeof(line) - 1);
	watch_link_input(&link_of, line, 2);
	SMLM_CHECK(unit, link_of.count == sizeof(line) - 1);
	watch_link_input(&link_of, line, 1);
	SMLM_CHECK(unit, link_of.count == sizeof(line));
}

/* The watch's resets: the same peer again, and no line over two links. */
static void
test_links(smlm_unit_t *unit)
{
	begin_linked(4);
	input("abcdefgh\n");
	watch_link_lost(&link_of, 10000);
	input("ij");
	watch_link_tick(&link_of, 10050);
	SMLM_CHECK(unit, model.connects == 2 && model.peer == &watches[0]);
	/* A link that could not be made is tried again, once a tick. */
	watch_link_lost(&link_of, 11000);
	watch_link_lost(&link_of, 11000);
	watch_link_tick(&link_of, 11050);
	watch_link_tick(&link_of, 11100);
	SMLM_CHECK_EQ(unit, model.connects, 3);
	watch_link_ready(&link_of, 4);
	SMLM_CHECK_EQ(unit, model.writes, 1);
	input("kl\n");
	SMLM_CHECK(unit, has_written("abcdkl\n"));
	/* An answer to a write of the link before. */
	watch_link_lost(&link_of, 20000);
	watch_link_written(&link_of, true);
	watch_link_tick(&link_of, 39999);
	SMLM_CHECK_EQ(unit, model.ends, 0);
	watch_link_tick(&link_of, 40000);
	SMLM_CHECK(unit, ended(WATCH_END_GONE));
	/* A start that serves no console. */
	begin_linked(4);
	watch_link_lost(&link_of, 10000);
	watch_link_unserved(&link_of);
	SMLM_CHECK(unit, ended(WATCH_END_GONE));
}

static const smlm_unit_case_t	cases[] = {
	SMLM_UNIT_CASE(test_search),
	SMLM_UNIT_CASE(test_radio),
	SMLM_UNIT_CASE(test_bytes),
	SMLM_UNIT_CASE(test_full),
	SMLM_UNIT_CASE(test_links),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
