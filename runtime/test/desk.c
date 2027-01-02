/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The entries of the desk's table that are no pins, through their functions as an
 * engine calls them: the engine takes the table; the thermometer answers from its
 * script; what the radio of a board keeps is there before any phone has come, as a
 * program that is tried without one finds it; and a kept value is kept in RAM alone.
 */

#include <string.h>

#include "defs.h"
#include "desk.h"
#include "pins.h"
#include "smlm_kind_Bluetooth_advertisement.h"
#include "smlm_kind_Bluetooth_characteristic.h"
#include "smlm_kind_ColorLed_strip.h"
#include "smlm_kind_Store_bytes.h"
#include "smlm_kind_Store_number.h"
#include "smlm_kind_Temperature_sensor.h"
#include "unit.h"

#define	COUNT(a)	(sizeof(a) / sizeof((a)[0]))

enum {
	READ_CHIP = SMLM_KINDS_OPERATION_Temperature_sensor_read,
	WRITES = SMLM_KINDS_OPERATION_Bluetooth_characteristic_count,
	READ = SMLM_KINDS_OPERATION_Bluetooth_characteristic_read,
	WRITE = SMLM_KINDS_OPERATION_Bluetooth_characteristic_write,
	ADVERTISE = SMLM_KINDS_OPERATION_Bluetooth_advertisement_advertise,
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

/* The storage of the characteristics' places, which no engine reserves here. */
static smlm_characteristic_t places[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];

/*
 * Configures a place of the characteristics' entry as an engine does, with a value
 * of most bytes at most, which begins as first, and nothing else that a binding
 * states.
 */
static void
configured(const smlm_device_t *entry, uint32_t place, uint32_t most,
    const char *first)
{
	int64_t parameters[SMLM_KINDS_PARAMETERS_Bluetooth_characteristic] = {
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_bytes] = most,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_description] = 4,
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_first] =
		    (int64_t)strlen(first),
		[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_write] = 1 };
	uint8_t strings[4 + SMLM_BLUETOOTH_VALUE_BYTES] = "name";

	memcpy(strings + 4, first, strlen(first));
	memset(&places[place], 0, sizeof(places[place]));
	entry->configure(entry->state, &entry->ready[place], &places[place],
	    parameters, strings, 1);
}

static smlm_bluetooth_answer_t
phone_writes(uint32_t place, const char *bytes)
{
	const smlm_characteristic_write_t write = {
	    .bytes = (const uint8_t *)bytes, .count = (uint32_t)strlen(bytes),
	    .asks = true };

	return (smlm_characteristic_phone_write(
	    smlm_desk_characteristics[place], &write));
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

/* Whether a read of a place lends these bytes. */
static bool
reads(const smlm_device_t *entry, uint32_t place, const char *bytes)
{
	void *state = &places[place];
	smlm_lent_t lent = { .length = 99 };
	bool same;

	if (opened(entry, READ, state, &lent) != 0)
		return (false);
	same = lent.length == strlen(bytes) &&
	    memcmp(lent.bytes, bytes, lent.length) == 0;
	entry->scopes[READ].close(state, lent.length);
	return (same);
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
	    SMLM_KINDS_PARAMETERS_Bluetooth_advertisement +
	    SMLM_KINDS_PARAMETERS_ColorLed_strip +
	    SMLM_KINDS_PARAMETERS_Store_bytes +
	    SMLM_KINDS_PARAMETERS_Store_number);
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
	void *state = entry->state;

	smlm_desk_temperature = (smlm_fake_t){ .script = script,
	    .steps = COUNT(script) };
	SMLM_CHECK_EQ(unit, called(entry, READ_CHIP, state), 25125);
	entry->reset(state, 1);
	SMLM_CHECK_EQ(unit,
	    (int32_t)called(entry, READ_CHIP, state), -40000);
	SMLM_CHECK_EQ(unit, smlm_desk_temperature.strays, 0);
	SMLM_CHECK_EQ(unit, called(entry, READ_CHIP, state), 0);
	SMLM_CHECK_EQ(unit, smlm_desk_temperature.strays, 1);
}

/*
 * A strip plays the entry's script in the storage of its place, from the start each
 * time, and leaves the entry's own fake and its pixels alone.
 */
static void
test_strip(smlm_unit_t *unit)
{
	const smlm_fake_answer_t script[] = {
		{ .operation = SMLM_KINDS_OPERATION_ColorLed_strip_length,
		    .words = 2 } };
	const smlm_device_t *entry = entry_of(SMLM_KINDS_KIND_ColorLed_strip);
	const int64_t parameters[SMLM_KINDS_PARAMETERS_ColorLed_strip] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = 2 };
	struct { smlm_fake_t fake; uint32_t pixels[2]; } place;

	SMLM_CHECK_EQ(unit, entry->storage.fixed + 2 * entry->storage.each,
	    sizeof(place));
	smlm_desk_strip = (smlm_fake_t){ .script = script,
	    .steps = COUNT(script) };
	for (uint32_t i = 0; i < 2; i++) {
		memset(&place, 0, sizeof(place));
		entry->configure(entry->state, NULL, &place, parameters, NULL,
		    SMLM_KINDS_END_ColorLed_strip_off);
		SMLM_CHECK_EQ(unit, called(entry,
		    SMLM_KINDS_OPERATION_ColorLed_strip_length, &place), 2);
		entry->reset(&place, SMLM_KINDS_END_ColorLed_strip_off);
		SMLM_CHECK_EQ(unit, place.fake.taken, 1);
		SMLM_CHECK_EQ(unit, place.fake.strays, 0);
		SMLM_CHECK_EQ(unit, smlm_desk_strip.taken, 0);
	}
}

/*
 * With no script and no phone a program reads the first value, or no bytes where
 * its line states none, as often as it asks, and counts no write.
 */
static void
test_untouched(smlm_unit_t *unit)
{
	const smlm_device_t *entry =
	    entry_of(SMLM_KINDS_KIND_Bluetooth_characteristic);

	configured(entry, 0, 1, "d");
	configured(entry, 1, 3, "");
	for (uint32_t i = 0; i < 2; i++) {
		SMLM_CHECK(unit, reads(entry, 0, "d"));
		SMLM_CHECK(unit, reads(entry, 1, ""));
		SMLM_CHECK_EQ(unit,
		    called(entry, WRITES, &places[0]), 0);
	}
}

/*
 * What a phone writes is read and counted and signals in the place's own flag; a
 * write that a board refuses is refused here; and the holder's end brings the
 * first value back.
 */
static void
test_phone(smlm_unit_t *unit)
{
	const smlm_device_t *entry =
	    entry_of(SMLM_KINDS_KIND_Bluetooth_characteristic);
	void *state = &places[1];

	memset(smlm_desk_written, 0, sizeof(smlm_desk_written));
	configured(entry, 0, 1, "d");
	configured(entry, 1, 1, "f");
	SMLM_CHECK_EQ(unit, phone_writes(1, "g"),
	    SMLM_BLUETOOTH_ANSWER_SERVED);
	SMLM_CHECK_EQ(unit, phone_writes(1, "abc"),
	    SMLM_BLUETOOTH_ANSWER_WRONG_LENGTH);
	SMLM_CHECK(unit, smlm_desk_written[1].signaled != 0 &&
	    smlm_desk_written[0].signaled == 0);
	SMLM_CHECK(unit, reads(entry, 1, "g"));
	SMLM_CHECK_EQ(unit, called(entry, WRITES, state), 1);
	entry->reset(state, 1);
	SMLM_CHECK(unit, reads(entry, 1, "f"));
}

/*
 * The room of an operation that writes, once given back unused and then written;
 * while it is lent, another opening is declined.
 */
static void
fills(smlm_unit_t *unit, const smlm_device_t *entry, void *state,
    uint32_t operation, uint32_t room, uint32_t busy)
{
	const smlm_scope_t *fill = &entry->scopes[operation];
	smlm_lent_t lent = { .length = 0 };

	SMLM_CHECK_EQ(unit, opened(entry, operation, state, &lent), 0);
	SMLM_CHECK_EQ(unit, lent.length, room);
	SMLM_CHECK_EQ(unit, opened(entry, operation, state, &lent), busy);
	lent.room[0] = 'x';
	fill->discard(state);
	SMLM_CHECK_EQ(unit, opened(entry, operation, state, &lent), 0);
	lent.room[0] = 'y';
	fill->close(state, 1);
}

static void
test_write(smlm_unit_t *unit)
{
	const smlm_device_t *entry =
	    entry_of(SMLM_KINDS_KIND_Bluetooth_characteristic);

	configured(entry, 0, 2, "");
	fills(unit, entry, &places[0], WRITE, 2, BUSY);
	SMLM_CHECK(unit, reads(entry, 0, "y"));
}

/* Nothing is advertised before the first call, nor after the holder's end. */
static void
test_advertise(smlm_unit_t *unit)
{
	const int64_t parameters[SMLM_KINDS_PARAMETERS_Bluetooth_advertisement] =
	    { [SMLM_KINDS_PARAMETER_Bluetooth_advertisement_bytes] = 2 };
	const smlm_advertisement_data_t *wanted =
	    &smlm_desk_advertisement.wanted;
	const smlm_device_t *entry =
	    entry_of(SMLM_KINDS_KIND_Bluetooth_advertisement);

	entry->configure(entry->state, NULL, NULL, parameters,
	    (const uint8_t *)"", 1);
	SMLM_CHECK(unit, !wanted->present);
	fills(unit, entry, entry->state, ADVERTISE, 2,
	    SMLM_KINDS_ERROR_Bluetooth_advertisement_advertise_Busy);
	SMLM_CHECK(unit, wanted->present && wanted->count == 1 &&
	    wanted->bytes[0] == 'y');
	entry->reset(entry->state, 1);
	SMLM_CHECK(unit, !wanted->present);
}

/* Each place counts its own phone's writes, and the last place's are its own. */
static void
test_places_apart(smlm_unit_t *unit)
{
	const smlm_device_t *entry =
	    entry_of(SMLM_KINDS_KIND_Bluetooth_characteristic);

	for (uint32_t i = 0; i < entry->places; i++)
		configured(entry, i, 1, "");
	for (uint32_t i = 0; i < entry->places; i++)
		for (uint32_t j = 0; j <= i; j++)
			(void)phone_writes(i, "p");
	for (uint32_t i = 0; i < entry->places; i++)
		SMLM_CHECK_EQ(unit,
		    called(entry, WRITES, &places[i]), i + 1);
}

/*
 * Without a test that plays the memory a number is its first value, and what it is set
 * to, until the next start of the desk.
 */
static void
test_kept_number(smlm_unit_t *unit)
{
	const int64_t parameters[SMLM_KINDS_PARAMETERS_Store_number] = {
		[SMLM_KINDS_PARAMETER_Store_number_first] = -3,
		[SMLM_KINDS_PARAMETER_Store_number_key] = 8 };
	const smlm_device_t *entry = entry_of(SMLM_KINDS_KIND_Store_number);
	const smlm_device_t *bytes = entry_of(SMLM_KINDS_KIND_Store_bytes);
	smlm_store_number_t place;

	SMLM_CHECK(unit, strcmp(entry->name, "STORE") == 0);
	/* Bytes are beside the numbers, and both are judged together. */
	SMLM_CHECK(unit, bytes != NULL && strcmp(bytes->name, "STORE") == 0);
	SMLM_CHECK(unit, bytes->state == entry->state &&
	    bytes->unit == entry->unit);
	for (uint32_t i = 0; i < 2; i++) {
		smlm_store_devices_open(&smlm_desk_store, 1000, 0);
		entry->configure(entry->state, NULL, &place, parameters,
		    (const uint8_t *)"a key it", 1);
		SMLM_CHECK_EQ(unit, (int32_t)called(entry,
		    SMLM_KINDS_OPERATION_Store_number_get, &place), -3);
		(void)entry->calls[SMLM_KINDS_OPERATION_Store_number_set](
		    &place, 40, 0, 0);
		SMLM_CHECK_EQ(unit, called(entry,
		    SMLM_KINDS_OPERATION_Store_number_get, &place), 40);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_engine_takes_table),
	SMLM_UNIT_CASE(test_entries),
	SMLM_UNIT_CASE(test_admits),
	SMLM_UNIT_CASE(test_temperature),
	SMLM_UNIT_CASE(test_strip),
	SMLM_UNIT_CASE(test_untouched),
	SMLM_UNIT_CASE(test_phone),
	SMLM_UNIT_CASE(test_write),
	SMLM_UNIT_CASE(test_advertise),
	SMLM_UNIT_CASE(test_places_apart),
	SMLM_UNIT_CASE(test_kept_number),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
