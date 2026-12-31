/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The drawn board's line of timed pulses, reached as the engine reaches it, by the
 * functions of its entry: what a program hears of a sensor on the line and of none, when
 * a turn is over on the clock that the test sets, and that nothing is left of one behind
 * the program's end.  What the sensors play is test_parts.
 */

#include <string.h>

#include "dht.h"
#include "page.h"
#include "pins.h"
#include "pulse.h"
#include "pulses.h"
#include "unit.h"

enum {
	LINE = 17,			/* the GPIO of GP17 */
	PULSE = 20000,			/* that both sensors answer */
	EXCHANGE = SMLM_KINDS_OPERATION_Pulse_line_exchange,
	ANSWER = SMLM_KINDS_OPERATION_Pulse_line_answer,
	BUSY = SMLM_KINDS_ERROR_Pulse_line_exchange_Busy,
	EMPTY = SMLM_KINDS_ERROR_Pulse_line_answer_Empty,
	FINISH = SMLM_KINDS_END_Pulse_line_finish,
};

static uint64_t now;

double
smlm_page_clock(void)
{
	return ((double)now);
}

/* A line that a program holds. */
typedef struct {
	const smlm_device_t	*entry;
	smlm_ready_t		ready;
	smlm_pulse_line_t	state;
} line_t;

/* A reply that was taken. */
typedef struct {
	uint32_t	count;
	uint32_t	times[SMLM_PULSE_TIMES];
	uint32_t	sum;
} reply_t;

/* The place in the board's table of the first entry of the kind under the name. */
static uint32_t
place_of(uint32_t kind, const char *name)
{
	uint32_t place = 0;

	while (smlm_board.devices[place].kind != &smlm_kinds_table[kind] ||
	    strcmp(smlm_board.devices[place].name, name) != 0)
		place++;
	return (place);
}

/* A new line at the contact, with a trigger or, where that is null, without. */
static void
hold(line_t *line, const char *contact, const char *trigger)
{
	const int64_t parameters[] = {
		[SMLM_KINDS_PARAMETER_Pulse_line_line] =
		    place_of(SMLM_KINDS_KIND_Pin_output, contact),
		[SMLM_KINDS_PARAMETER_Pulse_line_trigger] = trigger == NULL ?
		    SMLM_NONE : place_of(SMLM_KINDS_KIND_Pin_output, trigger),
	};

	*line = (line_t){ .entry = &smlm_board.devices[
	    place_of(SMLM_KINDS_KIND_Pulse_line, "PULSES")] };
	line->entry->configure(line->entry->state, &line->ready, &line->state,
	    parameters, NULL, FINISH);
}

static uint32_t
exchange(line_t *line, uint32_t pulse, uint32_t count)
{
	return ((uint32_t)line->entry->calls[EXCHANGE](&line->state, pulse, count,
	    0));
}

/* The error of the answer, or 0 with the reply taken. */
static uint32_t
take(line_t *line, reply_t *out)
{
	smlm_lent_t lent;
	const uint32_t error = (uint32_t)line->entry->scopes[ANSWER].open(
	    &line->state, 0, 0, 0, &lent);

	if (error != 0)
		return (error);
	*out = (reply_t){ .count = lent.length / 2 };
	for (uint32_t i = 0; i < out->count; i++) {
		out->times[i] = lent.bytes[2 * i] |
		    (uint32_t)lent.bytes[2 * i + 1] << 8;
		out->sum += out->times[i];
	}
	line->entry->scopes[ANSWER].close(&line->state, lent.length);
	return (0);
}

/* How long the turn that is under way still lasts. */
static int64_t
lasts(void)
{
	return ((int64_t)(smlm_page_pulses_due() - now));
}

/* The clock goes to the turn's end, whose reply is then there. */
static uint32_t
end_turn(line_t *line, reply_t *out)
{
	now = smlm_page_pulses_due();
	smlm_page_pulses_serve(now);
	return (take(line, out));
}

/* Whether the reply is the pulse and the sensor's whole answer with that reading. */
static bool
says(const reply_t *reply, uint32_t pulse, const smlm_dht_reading_t *reading)
{
	const smlm_dht_bits_t bits = smlm_dht_bits(reading);

	if (reply->count != 1 + SMLM_DHT_TIMES || reply->times[0] != pulse)
		return (false);
	for (uint32_t i = 0; i < SMLM_DHT_TIMES; i++)
		if (reply->times[1 + i] != smlm_dht_time(reading->sensor, &bits, i))
			return (false);
	return (true);
}

/* A sensor has its reading at first, and then what a hand sets, one at a time. */
static void
test_sensor(smlm_unit_t *unit)
{
	static const struct {
		smlm_dht_t	sensor;
		uint32_t	temperature, humidity;	/* what a hand sets */
	} sensors[] = {
		{ SMLM_DHT11, SMLM_PAGE_TAKES_DHT11_TEMPERATURE,
		    SMLM_PAGE_TAKES_DHT11_HUMIDITY },
		{ SMLM_DHT22, SMLM_PAGE_TAKES_DHT22_TEMPERATURE,
		    SMLM_PAGE_TAKES_DHT22_HUMIDITY },
	};
	smlm_dht_reading_t reading;
	reply_t reply;
	line_t line;

	for (size_t i = 0; i < sizeof(sensors) / sizeof(sensors[0]); i++) {
		hold(&line, "GP17", NULL);
		smlm_page_pulses_put(LINE, sensors[i].sensor);
		reading = (smlm_dht_reading_t){ .sensor = sensors[i].sensor,
		    .temperature = 210, .humidity = 450 };
		SMLM_CHECK_EQ(unit, exchange(&line, PULSE, SMLM_PULSE_TIMES), 0);
		SMLM_CHECK_EQ(unit, end_turn(&line, &reply), 0);
		SMLM_CHECK(unit, says(&reply, PULSE, &reading));

		smlm_page_pulses_set(LINE, sensors[i].temperature, -157);
		reading.temperature = -157;
		SMLM_CHECK_EQ(unit, exchange(&line, PULSE, SMLM_PULSE_TIMES), 0);
		SMLM_CHECK_EQ(unit, end_turn(&line, &reply), 0);
		SMLM_CHECK(unit, says(&reply, PULSE, &reading));

		smlm_page_pulses_set(LINE, sensors[i].humidity, 830);
		reading.humidity = 830;
		SMLM_CHECK_EQ(unit, exchange(&line, PULSE, SMLM_PULSE_TIMES), 0);
		/* What a hand sets behind the start is of the next answer. */
		smlm_page_pulses_set(LINE, sensors[i].humidity, 90);
		SMLM_CHECK_EQ(unit, end_turn(&line, &reply), 0);
		SMLM_CHECK(unit, says(&reply, PULSE, &reading));
		smlm_page_pulses_end();
	}
}

/*
 * A turn lasts as long as the times that were asked for and as the pulse, and where
 * fewer come, the kind's whole turn.  Until then the line is busy and has no answer.
 */
static void
test_turn(smlm_unit_t *unit)
{
	reply_t reply;
	line_t line;

	hold(&line, "GP17", NULL);
	smlm_page_pulses_put(LINE, SMLM_DHT22);
	SMLM_CHECK(unit, smlm_page_pulses_due() == SMLM_NEVER);
	now = 1000000;
	SMLM_CHECK_EQ(unit, exchange(&line, 2000, SMLM_PULSE_TIMES), 0);
	SMLM_CHECK(unit, lasts() > 2000 + 40 * (50 + 27));
	SMLM_CHECK(unit, lasts() < 2000 + 400 + 40 * (50 + 75));
	smlm_page_pulses_serve(smlm_page_pulses_due() - 1);
	SMLM_CHECK_EQ(unit, exchange(&line, 2000, SMLM_PULSE_TIMES), BUSY);
	SMLM_CHECK_EQ(unit, take(&line, &reply), EMPTY);
	SMLM_CHECK_EQ(unit, end_turn(&line, &reply), 0);
	SMLM_CHECK_EQ(unit, reply.sum, (int64_t)(now - 1000000));
	SMLM_CHECK(unit, smlm_page_pulses_due() == SMLM_NEVER);

	/* The pulse alone, and then a sensor that is cut short. */
	SMLM_CHECK_EQ(unit, exchange(&line, 2000, 0), 0);
	SMLM_CHECK_EQ(unit, lasts(), 2000);
	SMLM_CHECK_EQ(unit, end_turn(&line, &reply), 0);
	SMLM_CHECK_EQ(unit, reply.count, 0);
	SMLM_CHECK_EQ(unit, exchange(&line, 65000, SMLM_PULSE_TIMES), 0);
	SMLM_CHECK_EQ(unit, lasts(), SMLM_PULSE_TURN);
	SMLM_CHECK_EQ(unit, end_turn(&line, &reply), 0);
	SMLM_CHECK(unit, reply.count > 1 && reply.count < SMLM_PULSE_TIMES);
	SMLM_CHECK(unit, reply.sum <= SMLM_PULSE_TURN);
	smlm_page_pulses_end();
}

/* A wire that nothing answers on: its own pulse, or none, and high from there on. */
static void
test_silence(smlm_unit_t *unit)
{
	static const struct {
		const char	*trigger;
		bool		has_sensor;
		uint32_t	pulse, first;
	} wires[] = {
		{ NULL, false, PULSE, PULSE },
		{ NULL, true, 999, 999 },
		{ NULL, true, 0, 0 },
		/* The sensor is on the line and hears no trigger. */
		{ "GP18", true, PULSE, 0 },
	};
	reply_t reply;
	line_t line;

	for (size_t i = 0; i < sizeof(wires) / sizeof(wires[0]); i++) {
		hold(&line, "GP17", wires[i].trigger);
		if (wires[i].has_sensor)
			smlm_page_pulses_put(LINE, SMLM_DHT22);
		SMLM_CHECK_EQ(unit, exchange(&line, wires[i].pulse, 3), 0);
		SMLM_CHECK_EQ(unit, lasts(), SMLM_PULSE_TURN);
		SMLM_CHECK_EQ(unit, end_turn(&line, &reply), 0);
		SMLM_CHECK_EQ(unit, reply.count, 1);
		SMLM_CHECK_EQ(unit, reply.times[0], wires[i].first);
		/* The one time that there is ends no turn before its pulse. */
		SMLM_CHECK_EQ(unit, exchange(&line, wires[i].pulse, 1), 0);
		SMLM_CHECK_EQ(unit, lasts(), wires[i].pulse);
		SMLM_CHECK_EQ(unit, end_turn(&line, &reply), 0);
		smlm_page_pulses_end();
	}
}

/* Two lines have their turns one behind the other, and each its own sensor. */
static void
test_two_lines(smlm_unit_t *unit)
{
	const smlm_dht_reading_t warm = { .sensor = SMLM_DHT11, .temperature = 305,
	    .humidity = 450 };
	line_t line, other;
	uint64_t first_end;
	reply_t reply;

	hold(&line, "GP17", NULL);
	hold(&other, "GP16", NULL);
	smlm_page_pulses_put(LINE, SMLM_DHT11);
	smlm_page_pulses_set(LINE, SMLM_PAGE_TAKES_DHT11_TEMPERATURE, 305);
	SMLM_CHECK_EQ(unit, exchange(&other, PULSE, 2), 0);
	first_end = smlm_page_pulses_due();
	SMLM_CHECK_EQ(unit, exchange(&line, PULSE, SMLM_PULSE_TIMES), 0);
	SMLM_CHECK(unit, smlm_page_pulses_due() == first_end);
	SMLM_CHECK_EQ(unit, end_turn(&other, &reply), 0);
	SMLM_CHECK_EQ(unit, reply.count, 1);
	SMLM_CHECK_EQ(unit, take(&line, &reply), EMPTY);
	SMLM_CHECK(unit, smlm_page_pulses_due() > first_end + PULSE);
	SMLM_CHECK_EQ(unit, end_turn(&line, &reply), 0);
	SMLM_CHECK(unit, says(&reply, PULSE, &warm));
	smlm_page_pulses_end();
}

/*
 * A program that ends in a turn, with another line that waits for it, leaves nothing: no
 * turn, no line in the unit's queue, no sensor.
 */
static void
test_end_in_a_turn(smlm_unit_t *unit)
{
	line_t line, other;
	reply_t reply;

	hold(&line, "GP17", NULL);
	hold(&other, "GP16", NULL);
	smlm_page_pulses_put(LINE, SMLM_DHT22);
	SMLM_CHECK_EQ(unit, exchange(&line, PULSE, SMLM_PULSE_TIMES), 0);
	SMLM_CHECK_EQ(unit, exchange(&other, PULSE, SMLM_PULSE_TIMES), 0);
	line.entry->reset(&line.state, FINISH);
	other.entry->reset(&other.state, FINISH);
	smlm_page_pulses_end();
	SMLM_CHECK(unit, smlm_page_pulses_due() == SMLM_NEVER);
	SMLM_CHECK(unit, smlm_bus_quiet(line.state.client.bus));

	hold(&line, "GP17", NULL);
	SMLM_CHECK_EQ(unit, exchange(&line, PULSE, SMLM_PULSE_TIMES), 0);
	SMLM_CHECK_EQ(unit, end_turn(&line, &reply), 0);
	SMLM_CHECK_EQ(unit, reply.count, 1);
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_sensor),
		SMLM_UNIT_CASE(test_turn),
		SMLM_UNIT_CASE(test_silence),
		SMLM_UNIT_CASE(test_two_lines),
		SMLM_UNIT_CASE(test_end_in_a_turn),
	};

	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
