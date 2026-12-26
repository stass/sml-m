/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The entries of the desk's table that are no pins, through their functions as an
 * engine calls them: the engine takes the table, and each fake does what its kind
 * says of an operation, of a loan and of an end.
 */

#include <string.h>

#include "defs.h"
#include "desk.h"
#include "pins.h"
#include "smlm_kind_Bluetooth_advertisement.h"
#include "smlm_kind_Bluetooth_characteristic.h"
#include "smlm_kind_Temperature_sensor.h"
#include "unit.h"

#define	COUNT(a)	(sizeof(a) / sizeof((a)[0]))

enum {
	READ_CHIP = SMLM_KINDS_OPERATION_Temperature_sensor_read,
	WRITES = SMLM_KINDS_OPERATION_Bluetooth_characteristic_count,
	READ = SMLM_KINDS_OPERATION_Bluetooth_characteristic_read,
	WRITE = SMLM_KINDS_OPERATION_Bluetooth_characteristic_write,
	ADVERTISE = SMLM_KINDS_OPERATION_Bluetooth_advertisement_advertise,
	EMPTY = SMLM_KINDS_ERROR_Bluetooth_characteristic_read_Empty,
	BUSY = SMLM_KINDS_ERROR_Bluetooth_characteristic_write_Busy
};

static const smlm_device_t *
entry_of(uint32_t kind)
{
	for (uint32_t i = 0; i < smlm_board.device_count; i++)
		if (smlm_board.devices[i].kind == &smlm_kinds_table[kind])
			return (&smlm_board.devices[i]);
	return (NULL);
}

static void *
state_of(const smlm_device_t *entry, uint32_t place)
{
	return ((uint8_t *)entry->state + (size_t)place * entry->place_bytes);
}

/* The first word that a call answers, and an opening. */
static uint32_t
called(const smlm_device_t *entry, uint32_t operation, void *state)
{
	return ((uint32_t)entry->calls[operation](state, 0, 0, 0));
}

static uint32_t
opened(const smlm_device_t *entry, uint32_t operation, void *state,
    smlm_lent_t *lent)
{
	return ((uint32_t)entry->scopes[operation].open(state, 0, 0, 0, lent));
}

/* The last event of a fake. */
typedef struct {
	smlm_fake_event_t	last;
} seen_t;

static void
keep(void *ctx, const smlm_fake_event_t *event)
{
	seen_t *seen = ctx;

	seen->last = *event;
}

static void
test_engine_takes_table(smlm_unit_t *unit)
{
	const smlm_config_t config = { .normal_bytes = 65536, .apps = 1,
	    .kinds = smlm_kinds_table, .kind_count = SMLM_KINDS_COUNT,
	    .board = &smlm_board };
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };

	SMLM_CHECK_EQ(unit, smlm_size_arenas(&arena, 1, &config), SMLM_OK);
}

/* An entry that is no pin admits all that its kind does. */
static void
test_admits(smlm_unit_t *unit)
{
	uint32_t compared = 0;

	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *entry = &smlm_board.devices[i];
		const smlm_kind_t *kind = entry->kind;

		for (uint32_t j = 0; j < kind->parameter_count; j++) {
			SMLM_CHECK_EQ(unit, entry->admits[j].least,
			    kind->parameters[j].least);
			SMLM_CHECK_EQ(unit, entry->admits[j].greatest,
			    kind->parameters[j].greatest);
			compared++;
		}
	}
	SMLM_CHECK_EQ(unit, compared,
	    SMLM_KINDS_PARAMETERS_Bluetooth_characteristic +
	    SMLM_KINDS_PARAMETERS_Bluetooth_advertisement);
}

static void
test_entries(smlm_unit_t *unit)
{
	const smlm_device_t *sensor =
	    entry_of(SMLM_KINDS_KIND_Temperature_sensor);
	const smlm_device_t *value =
	    entry_of(SMLM_KINDS_KIND_Bluetooth_characteristic);
	const smlm_device_t *sent =
	    entry_of(SMLM_KINDS_KIND_Bluetooth_advertisement);

	SMLM_CHECK(unit, sensor != NULL && value != NULL && sent != NULL);
	SMLM_CHECK(unit, strcmp(sensor->name, "TEMPERATURE") == 0);
	SMLM_CHECK(unit, strcmp(value->name, "BLUETOOTH") == 0 &&
	    strcmp(sent->name, "BLUETOOTH") == 0);
	SMLM_CHECK(unit, value->unit == sent->unit &&
	    sensor->unit != value->unit);
	SMLM_CHECK_EQ(unit, smlm_board.units[value->unit].pin_count, 0);
	SMLM_CHECK(unit, value->kind->setting == 0 && sent->kind->setting == 1);
	SMLM_CHECK_EQ(unit, value->places,
	    SMLM_BLUETOOTH_CHARACTERISTIC_PLACES);
	SMLM_CHECK_EQ(unit, sent->places, 1);
	/* A phone's write signals; the other two never do. */
	SMLM_CHECK(unit, value->ready == smlm_desk_written);
	SMLM_CHECK(unit, sensor->ready == NULL && sent->ready == NULL);
}

/* 25.125 degrees and 40 below zero, as a driver's word has them; then a stray. */
static void
test_temperature(smlm_unit_t *unit)
{
	const smlm_fake_answer_t script[] = {
		{ .operation = READ_CHIP, .words = 25125 },
		{ .operation = READ_CHIP, .words = (uint32_t)-40000 } };
	const smlm_device_t *entry =
	    entry_of(SMLM_KINDS_KIND_Temperature_sensor);
	void *state = state_of(entry, 0);

	smlm_desk_temperature = (smlm_fake_t){ .script = script,
	    .steps = COUNT(script) };
	SMLM_CHECK_EQ(unit, called(entry, READ_CHIP, state), 25125);
	entry->reset(state);
	SMLM_CHECK_EQ(unit,
	    (int32_t)called(entry, READ_CHIP, state), -40000);
	SMLM_CHECK_EQ(unit, smlm_desk_temperature.strays, 0);
	SMLM_CHECK_EQ(unit, called(entry, READ_CHIP, state), 0);
	SMLM_CHECK_EQ(unit, smlm_desk_temperature.strays, 1);
}

/*
 * A value of three bytes, read twice, and an empty one.  While its span is lent
 * the device declines a read and a write alike, and it lends again once the span
 * is back.
 */
static void
test_read(smlm_unit_t *unit)
{
	static const uint8_t color[] = { 0xff, 0x80, 0x00 };
	const smlm_fake_answer_t script[] = {
		{ .operation = READ, .lent = { .bytes = color, .length = 3 } },
		{ .operation = READ, .lent = { .bytes = color, .length = 3 } },
		{ .operation = READ, .lent = { .bytes = color, .length = 0 } } };
	const smlm_device_t *entry =
	    entry_of(SMLM_KINDS_KIND_Bluetooth_characteristic);
	const smlm_scope_t *read = &entry->scopes[READ];
	void *state = state_of(entry, 0);
	smlm_lent_t lent = { .length = 9 };
	seen_t seen;

	smlm_desk_characteristics[0] = (smlm_fake_t){ .script = script,
	    .steps = COUNT(script), .log = keep, .ctx = &seen };
	for (uint32_t i = 0; i < 2; i++) {
		SMLM_CHECK_EQ(unit, opened(entry, READ, state, &lent), 0);
		SMLM_CHECK(unit, lent.bytes == color && lent.length == 3);
		SMLM_CHECK_EQ(unit, opened(entry, READ, state, &lent), EMPTY);
		SMLM_CHECK_EQ(unit,
		    opened(entry, WRITE, state, &lent), BUSY);
		read->close(state, 3);
		SMLM_CHECK(unit, seen.last.operation == SMLM_FAKE_CLOSE &&
		    seen.last.arguments[0] == 3 && seen.last.stray == 0);
	}
	SMLM_CHECK_EQ(unit, opened(entry, READ, state, &lent), 0);
	SMLM_CHECK_EQ(unit, lent.length, 0);
	read->close(state, 0);
	SMLM_CHECK_EQ(unit, seen.last.stray, 0);
}

/*
 * Room that is given back unused, then written; and room that the holder's end
 * takes back, after which the next holder is lent it.
 */
static void
fills(smlm_unit_t *unit, const smlm_device_t *entry, smlm_fake_t *fake,
    uint32_t operation, uint32_t busy)
{
	uint8_t room[2] = { 0 };
	const smlm_fake_answer_t step = { .operation = operation,
	    .lent = { .room = room, .length = sizeof(room) } };
	const smlm_fake_answer_t script[] = { step, step, step, step };
	const smlm_scope_t *fill = &entry->scopes[operation];
	void *state = state_of(entry, 0);
	smlm_lent_t lent;
	seen_t seen;

	*fake = (smlm_fake_t){ .script = script, .steps = COUNT(script),
	    .log = keep, .ctx = &seen };
	SMLM_CHECK_EQ(unit, opened(entry, operation, state, &lent), 0);
	SMLM_CHECK(unit, lent.room == room && lent.length == sizeof(room));
	SMLM_CHECK_EQ(unit, opened(entry, operation, state, &lent), busy);
	fill->discard(state);
	SMLM_CHECK_EQ(unit, seen.last.operation, SMLM_FAKE_DISCARD);
	SMLM_CHECK_EQ(unit, opened(entry, operation, state, &lent), 0);
	lent.room[0] = 0xc4;
	fill->close(state, 1);
	SMLM_CHECK(unit, seen.last.operation == SMLM_FAKE_CLOSE &&
	    seen.last.arguments[0] == 1 && seen.last.lent.room[0] == 0xc4);
	SMLM_CHECK_EQ(unit, opened(entry, operation, state, &lent), 0);
	entry->reset(state);
	SMLM_CHECK_EQ(unit, seen.last.operation, SMLM_FAKE_RESET);
	SMLM_CHECK_EQ(unit, opened(entry, operation, state, &lent), 0);
	fill->close(state, 0);
	SMLM_CHECK_EQ(unit, fake->strays, 1);
}

static void
test_write(smlm_unit_t *unit)
{
	fills(unit, entry_of(SMLM_KINDS_KIND_Bluetooth_characteristic),
	    &smlm_desk_characteristics[0], WRITE, BUSY);
}

static void
test_advertise(smlm_unit_t *unit)
{
	fills(unit, entry_of(SMLM_KINDS_KIND_Bluetooth_advertisement),
	    &smlm_desk_advertisement, ADVERTISE,
	    SMLM_KINDS_ERROR_Bluetooth_advertisement_advertise_Busy);
}

/* Each place counts its own phone's writes, and the last place's are its own. */
static void
test_places_apart(smlm_unit_t *unit)
{
	smlm_fake_answer_t scripts[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];
	const smlm_device_t *entry =
	    entry_of(SMLM_KINDS_KIND_Bluetooth_characteristic);

	for (uint32_t i = 0; i < entry->places; i++) {
		scripts[i] = (smlm_fake_answer_t){ .operation = WRITES,
		    .words = i + 1 };
		smlm_desk_characteristics[i] = (smlm_fake_t){
		    .script = &scripts[i], .steps = 1 };
	}
	for (uint32_t i = 0; i < entry->places; i++)
		SMLM_CHECK_EQ(unit,
		    called(entry, WRITES, state_of(entry, i)), i + 1);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_engine_takes_table),
	SMLM_UNIT_CASE(test_entries),
	SMLM_UNIT_CASE(test_admits),
	SMLM_UNIT_CASE(test_temperature),
	SMLM_UNIT_CASE(test_read),
	SMLM_UNIT_CASE(test_write),
	SMLM_UNIT_CASE(test_advertise),
	SMLM_UNIT_CASE(test_places_apart),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
