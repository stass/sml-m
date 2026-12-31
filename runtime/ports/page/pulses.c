/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The drawn board's recorder of timed pulses, and the sensors on its lines: pulses.h. */

#include "bench.h"
#include "page_time.h"
#include "pins.h"
#include "pulses.h"
#include "recorder.h"

/* A pin that has no sensor on it, or the reading of the one that it has. */
typedef struct wire {
	bool			has_sensor;
	smlm_dht_reading_t	reading;
} wire_t;

static struct {
	wire_t		wires[SMLM_PINS];	/* by the GPIO */
	bool		at_work;		/* with a turn, and then: */
	uint32_t	count;			/* the times of its reply */
	uint64_t	due;			/* when it ends */
} recorder;

/* A reply's times are that of the pulse and, of a line that is answered, the sensor's. */
static_assert(1 + SMLM_DHT_TIMES <= SMLM_PULSE_TIMES);

smlm_ready_t smlm_rp2_recorder_ready[SMLM_RP2_PULSE_LINES];

/* The line has the numbers of its pins from here on, in the place of their entries'. */
void
smlm_rp2_recorder_attach(smlm_pulse_line_t *line)
{
	line->client.part =
	    smlm_number_of(smlm_board.devices[line->client.part].state);
	line->played = smlm_number_of(smlm_board.devices[line->played].state);
}

/* Whether the pulse is on the line's own wire, and not on a trigger's. */
static bool
is_on_the_line(const smlm_pulse_line_t *line)
{
	return (line->played == line->client.part);
}

static bool
is_answered(const smlm_pulse_line_t *line, uint32_t pulse)
{
	const wire_t *wire = &recorder.wires[line->client.part];

	return (is_on_the_line(line) && wire->has_sensor &&
	    smlm_dht_answers(wire->reading.sensor, pulse));
}

/* The time in the place i of what the wire does once the pulse has begun. */
static uint32_t
time_on_the_wire(const smlm_pulse_line_t *line, const smlm_dht_bits_t *bits,
    uint32_t pulse, uint32_t i)
{
	const wire_t *wire = &recorder.wires[line->client.part];

	if (i > 0)
		return (smlm_dht_time(wire->reading.sensor, bits, i - 1));
	/* Of no length where the pulse is on another wire: this one was high. */
	return (is_on_the_line(line) ? pulse : 0);
}

typedef struct turn {
	uint32_t	count;	/* of the times that are in the room */
	uint32_t	lasts;	/* in microseconds */
} turn_t;

/* Writes the times into the line's room, at most asked. */
static turn_t
record(const smlm_pulse_line_t *line, uint32_t pulse, uint32_t asked)
{
	const smlm_dht_bits_t bits =
	    smlm_dht_bits(&recorder.wires[line->client.part].reading);
	const uint32_t times = is_answered(line, pulse) ? 1 + SMLM_DHT_TIMES : 1;
	uint8_t *room = line->client.bytes;
	turn_t turn = { .count = 0 };
	uint32_t time;

	while (turn.count < times && turn.count < asked) {
		time = time_on_the_wire(line, &bits, pulse, turn.count);
		if (turn.lasts + time > SMLM_PULSE_TURN)
			break;
		turn.lasts += time;
		turn.count++;
		*room++ = (uint8_t)time;
		*room++ = (uint8_t)(time >> 8);
	}
	if (turn.count < asked)
		turn.lasts = SMLM_PULSE_TURN;	/* one more was waited for */
	else if (turn.lasts < pulse)
		turn.lasts = pulse;
	return (turn);
}

static void
recorder_start([[maybe_unused]] smlm_bus_t *unit, const smlm_bus_client_t *client)
{
	const smlm_pulse_line_t *line = (const smlm_pulse_line_t *)client;
	const turn_t turn = record(line, smlm_pulse_length(client),
	    smlm_pulse_asked(client));

	recorder.count = turn.count;
	recorder.due = smlm_page_now() + turn.lasts;
	recorder.at_work = true;
}

/* Nothing runs beside the caller. */
static uint32_t
recorder_lock([[maybe_unused]] smlm_bus_t *unit)
{
	return (0);
}

static void
recorder_unlock([[maybe_unused]] smlm_bus_t *unit, [[maybe_unused]] uint32_t before)
{
}

static const smlm_bus_driver_t driver = { .start = recorder_start,
	.abort = smlm_bus_no_abort, .alarm = smlm_bus_no_alarm,
	.lock = recorder_lock, .unlock = recorder_unlock };

smlm_bus_t smlm_rp2_recorder_unit = SMLM_BUS_UNTIMED(&driver);

void
smlm_page_pulses_put(uint32_t pin, smlm_dht_t sensor)
{
	const bool is_dht11 = sensor == SMLM_DHT11;

	recorder.wires[pin] = (wire_t){ .has_sensor = true, .reading = {
		.sensor = sensor,
		.temperature = smlm_page_takes_at_first(is_dht11 ?
		    SMLM_PAGE_TAKES_DHT11_TEMPERATURE :
		    SMLM_PAGE_TAKES_DHT22_TEMPERATURE),
		.humidity = (uint32_t)smlm_page_takes_at_first(is_dht11 ?
		    SMLM_PAGE_TAKES_DHT11_HUMIDITY :
		    SMLM_PAGE_TAKES_DHT22_HUMIDITY) } };
}

void
smlm_page_pulses_set(uint32_t pin, uint32_t what, int32_t value)
{
	smlm_dht_reading_t *reading = &recorder.wires[pin].reading;

	switch (what) {
	case SMLM_PAGE_TAKES_DHT11_TEMPERATURE:
	case SMLM_PAGE_TAKES_DHT22_TEMPERATURE:
		reading->temperature = value;
		break;
	case SMLM_PAGE_TAKES_DHT11_HUMIDITY:
	case SMLM_PAGE_TAKES_DHT22_HUMIDITY:
		reading->humidity = (uint32_t)value;
		break;
	default:
		break;
	}
}

uint64_t
smlm_page_pulses_due(void)
{
	return (recorder.at_work ? recorder.due : SMLM_NEVER);
}

void
smlm_page_pulses_serve(uint64_t now)
{
	if (!recorder.at_work || now < recorder.due)
		return;
	/* The report may start the next turn from here. */
	recorder.at_work = false;
	smlm_pulse_report(&smlm_rp2_recorder_unit, recorder.count);
}

void
smlm_page_pulses_end(void)
{
	/* No line waits behind this one: the reset took each out of the queue. */
	if (recorder.at_work)
		smlm_page_pulses_serve(recorder.due);
	__builtin_memset(recorder.wires, 0, sizeof(recorder.wires));
}
