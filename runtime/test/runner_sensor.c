/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' part that keeps what it is told: see runner_sensor.h. */

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "runner_air.h"
#include "runner_field.h"
#include "runner_lcd.h"
#include "runner_light.h"
#include "runner_motion.h"
#include "runner_screen.h"
#include "runner_sensor.h"
#include "runner_streams.h"

/* The numbers of the kind's operations and of their error cases, in name order. */
enum { OPERATION_ANSWER, OPERATION_EXCHANGE };
enum { ANSWER_EMPTY = 1, ANSWER_NO_ANSWER, ANSWER_TIMEOUT, ANSWER_UNAVAILABLE };
enum { EXCHANGE_BUSY = 1, EXCHANGE_TOO_LARGE, EXCHANGE_UNAVAILABLE };

/* The most bytes that go either way, as on the boards that have a bus. */
enum { ROOM = 32 };

/*
 * The looks that a late reply lets pass, and the starts that a bus refuses after a
 * timeout.
 */
enum { LATE_LOOKS = 5, BUSY_STARTS = 3 };

enum {
	REGISTER_RANGE = 0x1c,
	REGISTER_PULL = 0x3b,
	REGISTER_POWER = 0x6b,
	REGISTER_IDENTITY = 0x75
};
enum { POWER_RESET = 0x80, POWER_ASLEEP = 0x40, IDENTITY = 0x68 };

/*
 * What pulls at the three axes, in the counts of the range of 2 g: flat, on its
 * sides, at a half of a thousandth either way, and at both ends.
 */
enum { AXES = 3, PULL_BYTES = 2 * AXES };
static const int16_t pulls[][AXES] = { { 0, 0, 16384 }, { 8192, 0, 14189 },
	{ -16384, 0, 0 }, { 0, -4096, 15864 }, { 1024, -1024, 1023 },
	{ INT16_MAX, INT16_MIN, -1023 } };

typedef struct {
	runner_device_state_t	device;
	uint32_t		address;
	uint8_t			registers[256];
	runner_fates_t		fates;
	uint32_t		pulls_read;
	bool			pull_told;	/* by a write */
	uint32_t		wanted;		/* bytes back, by the exchange */
	bool			pending;	/* an outcome waits for its take */
	bool			stuck;
	uint32_t		looks_left;	/* until the outcome is there */
	uint32_t		starts_left;	/* that the bus still refuses */
	uint32_t		outcome;	/* 0 or a case of answer */
} sensor_t;

/*
 * The screens, and behind them the sensors of motion, of the air and of light, the
 * micro:bit's of motion, the display of characters, and the micro:bit's of the field.
 */
static sensor_t	sensors[RUNNER_SCREENS + 6];

static bool
is_screen(uint32_t address)
{
	return (address >= RUNNER_SCREEN_ADDRESS &&
	    address < RUNNER_SCREEN_ADDRESS + RUNNER_SCREENS);
}

bool
runner_is_sensor(uint32_t address)
{
	return (is_screen(address) || address == RUNNER_SENSOR_ADDRESS ||
	    address == RUNNER_AIR_ADDRESS ||
	    address == RUNNER_LIGHT_ADDRESS ||
	    address == RUNNER_MOTION_ADDRESS ||
	    address == RUNNER_FIELD_ADDRESS || address == RUNNER_LCD_ADDRESS);
}

static void
reset_registers(sensor_t *s)
{
	memset(s->registers, 0, sizeof(s->registers));
	s->pull_told = false;
	s->registers[REGISTER_IDENTITY] = IDENTITY;
	s->registers[REGISTER_POWER] = POWER_ASLEEP;
}

/* The part, whichever it is, as it is when it just got its power. */
static void
power_on(sensor_t *s)
{
	if (is_screen(s->address))
		runner_screen_power_on(s->address - RUNNER_SCREEN_ADDRESS);
	else if (s->address == RUNNER_AIR_ADDRESS)
		runner_air_power_on();
	else if (s->address == RUNNER_LIGHT_ADDRESS)
		runner_light_power_on();
	else if (s->address == RUNNER_MOTION_ADDRESS)
		runner_motion_power_on();
	else if (s->address == RUNNER_FIELD_ADDRESS)
		runner_field_power_on();
	else if (s->address == RUNNER_LCD_ADDRESS)
		runner_lcd_power_on();
	else
		reset_registers(s);
}

void *
runner_sensor_of(const runner_device_state_t *held, uint32_t address)
{
	sensor_t *s = &sensors[is_screen(address) ?
	    address - RUNNER_SCREEN_ADDRESS :
	    address == RUNNER_AIR_ADDRESS ? RUNNER_SCREENS + 1 :
	    address == RUNNER_LIGHT_ADDRESS ? RUNNER_SCREENS + 2 :
	    address == RUNNER_MOTION_ADDRESS ? RUNNER_SCREENS + 3 :
	    address == RUNNER_LCD_ADDRESS ? RUNNER_SCREENS + 4 :
	    address == RUNNER_FIELD_ADDRESS ? RUNNER_SCREENS + 5 :
	    RUNNER_SCREENS];

	*s = (sensor_t){ .device = *held, .address = address };
	power_on(s);
	return (s);
}

void
runner_sensor_reset(void *state, uint32_t end)
{
	sensor_t *s = state;

	(void)end;
	s->device.out = false;
	s->pending = false;
}

void
runner_fates_told(runner_fates_t *fates, const uint8_t *told, uint32_t count)
{
	fates->count = count < sizeof(fates->told) ? count : sizeof(fates->told);
	fates->met = 0;
	memcpy(fates->told, told, fates->count);
}

uint32_t
runner_next_fate(runner_fates_t *fates)
{
	uint8_t *told = &fates->told[fates->met];
	uint32_t fate;

	if (fates->count == 0)
		return (FATE_WHOLE);
	if (*told == FATE_WHOLES && fates->met + 1 < fates->count) {
		fates->met++;
		told++;
	}
	if (*told > FATE_WHOLES) {
		--*told;
		return (FATE_WHOLE);
	}
	fate = *told == FATE_WHOLES ? FATE_WHOLE : *told;
	if (fates->met + 1 < fates->count)
		fates->met++;
	return (fate);
}

static uint64_t
exchange_declined(uint32_t status)
{
	printf(" = declined %" PRIu32 "\n", status);
	return (status);
}

static uint64_t
exchange_open(void *state, uint32_t count, uint32_t b, uint32_t c,
    smlm_lent_t *lent)
{
	sensor_t *s = state;

	(void)b;
	(void)c;
	runner_print_act(&s->device, "opened", OPERATION_EXCHANGE);
	printf(" %" PRId32, (int32_t)count);
	if (s->stuck && !s->pending)
		return (exchange_declined(EXCHANGE_UNAVAILABLE));
	if (s->device.out || s->pending)
		return (exchange_declined(EXCHANGE_BUSY));
	if (s->starts_left > 0) {
		s->starts_left--;
		smlm_device_ready(s->device.ready);
		return (exchange_declined(EXCHANGE_BUSY));
	}
	if (count > ROOM)
		return (exchange_declined(EXCHANGE_TOO_LARGE));
	s->wanted = count;
	s->device.out = true;
	memset(s->device.held, 0xee, sizeof(s->device.held));
	*lent = (smlm_lent_t){ .room = s->device.held, .length = ROOM };
	printf(" = room %d\n", ROOM);
	return (0);
}

/* The registers from first on take the bytes behind their number. */
static void
write_registers(sensor_t *s, uint32_t first, const uint8_t *bytes,
    uint32_t count)
{
	for (uint32_t i = 0; i < count; i++)
		s->registers[(first + i) % sizeof(s->registers)] = bytes[i];
	s->pull_told |= first == REGISTER_PULL;
	if ((s->registers[REGISTER_POWER] & POWER_RESET) != 0)
		reset_registers(s);
}

/* Puts the next pull into its registers, or zeros where the part is asleep. */
static void
measure(sensor_t *s)
{
	const uint32_t range = s->registers[REGISTER_RANGE] >> 3 & 3;
	const int16_t *pull;

	if ((s->registers[REGISTER_POWER] & POWER_ASLEEP) != 0)
		memset(s->registers + REGISTER_PULL, 0, PULL_BYTES);
	if (s->pull_told || (s->registers[REGISTER_POWER] & POWER_ASLEEP) != 0) {
		s->pull_told = false;
		return;
	}
	pull = pulls[s->pulls_read++ % (sizeof(pulls) / sizeof(*pulls))];
	for (uint32_t axis = 0; axis < AXES; axis++) {
		const uint32_t counts = (uint32_t)(pull[axis] / (1 << range));

		s->registers[REGISTER_PULL + 2 * axis] = (uint8_t)(counts >> 8);
		s->registers[REGISTER_PULL + 2 * axis + 1] = (uint8_t)counts;
	}
}

static void
exchange_registers(sensor_t *s, const uint8_t *sent, uint32_t count)
{
	const uint32_t first = count == 0 ? 0 : sent[0];

	if (count > 1)
		write_registers(s, first, sent + 1, count - 1);
	if (first == REGISTER_PULL && s->wanted > 0)
		measure(s);
	for (uint32_t i = 0; i < s->wanted; i++)
		s->device.held[i] = s->registers[(first + i) %
		    sizeof(s->registers)];
}

static void
exchange_close(void *state, uint32_t count)
{
	sensor_t *s = state;
	const uint8_t *sent = s->device.held;
	const bool tells_fates = count > 1 && sent[0] == RUNNER_FATES;
	uint32_t fate = FATE_WHOLE;

	s->device.out = false;
	runner_print_act(&s->device, "closed", OPERATION_EXCHANGE);
	runner_print_bytes("sent", sent, count);
	s->pending = true;
	if (tells_fates)
		runner_fates_told(&s->fates, sent + 1, count - 1);
	else
		fate = runner_next_fate(&s->fates);
	s->looks_left = fate == FATE_LATE ? LATE_LOOKS : 0;
	s->starts_left = fate == FATE_TIMEOUT ? BUSY_STARTS : 0;
	s->stuck = fate == FATE_STUCK;
	s->outcome = fate == FATE_NO_ANSWER ? ANSWER_NO_ANSWER :
	    fate == FATE_TIMEOUT || fate == FATE_STUCK ? ANSWER_TIMEOUT :
	    fate == FATE_BUS_FAILED ? ANSWER_UNAVAILABLE : 0;
	if (s->outcome != 0 && is_screen(s->address) && count > 0)
		runner_screen_exchange(s->address - RUNNER_SCREEN_ADDRESS, sent,
		    count - 1, s->device.held, 0);
	if (s->outcome != 0 && s->address == RUNNER_LCD_ADDRESS)
		runner_lcd_exchange_cut(sent, count);
	if (s->outcome == 0 && !tells_fates) {
		if (is_screen(s->address))
			runner_screen_exchange(s->address - RUNNER_SCREEN_ADDRESS,
			    sent, count, s->device.held, s->wanted);
		else if (s->address == RUNNER_AIR_ADDRESS)
			runner_air_exchange(sent, count, s->device.held, s->wanted);
		else if (s->address == RUNNER_LIGHT_ADDRESS)
			runner_light_exchange(sent, count, s->device.held, s->wanted);
		else if (s->address == RUNNER_MOTION_ADDRESS)
			runner_motion_exchange(sent, count, s->device.held,
			    s->wanted);
		else if (s->address == RUNNER_FIELD_ADDRESS)
			runner_field_exchange(sent, count, s->device.held,
			    s->wanted);
		else if (s->address == RUNNER_LCD_ADDRESS)
			runner_lcd_exchange(sent, count, s->device.held, s->wanted);
		else
			exchange_registers(s, sent, count);
		if (fate == FATE_ONES)
			memset(s->device.held, 0xff, s->wanted);
		if (fate == FATE_POWER_CUT)
			power_on(s);
	}
	smlm_device_ready(s->device.ready);
}

static void
exchange_discard(void *state)
{
	sensor_t *s = state;

	s->device.out = false;
	runner_print_act(&s->device, "closed", OPERATION_EXCHANGE);
	puts(" nothing");
}

static uint64_t
answer_open(void *state, uint32_t a, uint32_t b, uint32_t c, smlm_lent_t *lent)
{
	sensor_t *s = state;
	uint32_t status = s->outcome;

	(void)a;
	(void)b;
	(void)c;
	runner_print_act(&s->device, "opened", OPERATION_ANSWER);
	if (s->device.out || !s->pending) {
		status = ANSWER_EMPTY;
	} else if (s->looks_left > 0) {
		s->looks_left--;
		smlm_device_ready(s->device.ready);
		status = ANSWER_EMPTY;
	}
	if (status != 0) {
		if (status != ANSWER_EMPTY)
			s->pending = false;
		printf(" = declined %" PRIu32 "\n", status);
		return (status);
	}
	s->device.out = true;
	*lent = (smlm_lent_t){ .bytes = s->device.held, .length = s->wanted };
	runner_print_bytes("= lent", s->device.held, s->wanted);
	return (0);
}

static void
answer_close(void *state, uint32_t count)
{
	sensor_t *s = state;

	(void)count;
	s->device.out = false;
	s->pending = false;
	runner_print_act(&s->device, "closed", OPERATION_ANSWER);
	puts(" whole");
}

const smlm_scope_t runner_sensor_scopes[] = {
	[OPERATION_ANSWER] = { .open = answer_open, .close = answer_close },
	[OPERATION_EXCHANGE] = { .open = exchange_open,
	    .close = exchange_close, .discard = exchange_discard } };
