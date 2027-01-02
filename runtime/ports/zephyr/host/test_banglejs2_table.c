/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The Bangle.js 2's table on a host: each name reaches the pad of its part, with the kinds
 * that the part has and no other, and no entry reaches any other pad.  The motor and the
 * backlight are off once they are bound and behind each end that they admit, by a pad that
 * is driven low; the button admits its pull up alone, and nothing but a claim of that kind
 * touches its pad; the battery's voltage is four times that of its pad.
 *
 *   test_banglejs2_table [BUZZ ARENA_BYTES]
 *
 * With the image of the firmware's own program, and the bytes of the arena that the
 * firmware has, a hand presses the button over the same pads, and the motor answers.
 */

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "analog.h"
#include "app.h"
#include "app_image.h"
#include "board.h"
#include "input.h"
#include "pins.h"
#include "pwm.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_port.h"

typedef enum pad {
	PAD_UNKNOWN, PAD_FREE, PAD_LOW, PAD_HIGH, PAD_PULLED_UP, PAD_OTHER_INPUT
} pad_t;

/* The parts as the watch's makers wire them. */
enum { BATTERY = 3, BACKLIGHT = 8, BUTTON = 17, MOTOR = 19, CHARGING = 23, PADS = 32 };

static const struct {
	const char	*name;
	uint32_t	 kind;
	uint32_t	 pad;
} parts[] = {
	{ "BTN", SMLM_KINDS_KIND_Pin_input, BUTTON },
	{ "VIBRATE", SMLM_KINDS_KIND_Pin_output, MOTOR },
	{ "BACKLIGHT", SMLM_KINDS_KIND_Pin_output, BACKLIGHT },
	{ "BACKLIGHT", SMLM_KINDS_KIND_Pwm_output, BACKLIGHT },
	{ "CHARGING", SMLM_KINDS_KIND_Pin_input, CHARGING },
	{ "BATTERY", SMLM_KINDS_KIND_Analog_input, BATTERY },
};

enum { PARTS = sizeof(parts) / sizeof(parts[0]) };

enum {
	HZ = 32768,
	IMAGE_BYTES = 65536,
	MOST_ARENA_BYTES = 262144,
	/* The hand's presses: how long each is held, and when the next begins. */
	PRESSES = 3,
	PRESS_EVERY = 2 * HZ,
	LAST_TICK = (PRESSES + 1) * PRESS_EVERY,
	/* From a press to the motor, and the motor's run, in ticks: 20 ms and 100. */
	MOST_WAIT = HZ / 40,
	LEAST_RUN = HZ / 10,
	MOST_RUN = HZ / 9,
};

/* The third press is held for longer than the motor runs. */
static const uint32_t held[PRESSES] = { HZ / 20, HZ / 5, HZ };

static pad_t pads[PADS];
static struct {
	bool		runs;
	uint32_t	period, pulse;
	bool		inverted;
	uint64_t	start_at;
} wave = { .start_at = UINT64_MAX };
static uint32_t converted;

const uint32_t smlm_zephyr_tick_hz = HZ;

static uint64_t now, alarm_at = UINT64_MAX;
static jmp_buf ended;
static bool runs;

alignas(8) static uint8_t image[IMAGE_BYTES];
static size_t image_bytes;
alignas(8) static uint8_t arena[MOST_ARENA_BYTES];
static size_t arena_bytes;

/* The program's motor: how often it ran, and since when it does. */
static struct {
	uint32_t	count;
	uint64_t	since;
	bool		asked, level;	/* the button's report, and for which level */
} buzz;

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	exit(1);
}

/* ---- the pads ----------------------------------------------------------- */

void
smlm_zephyr_pin_release(uint32_t pin)
{
	CHECK(pin < PADS && pin != BUTTON && pin != MOTOR);
	pads[pin] = PAD_FREE;
}

static void
see_motor(bool high)
{
	if (high == (buzz.since != 0))
		return;
	if (high) {
		CHECK(now >= (buzz.count + 1) * (uint64_t)PRESS_EVERY &&
		    now - (buzz.count + 1) * (uint64_t)PRESS_EVERY <= MOST_WAIT);
		buzz.since = now;
		return;
	}
	CHECK(now - buzz.since >= LEAST_RUN && now - buzz.since <= MOST_RUN);
	buzz.since = 0;
	buzz.count++;
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	CHECK(pin < PADS && pin != BUTTON);
	pads[pin] = high ? PAD_HIGH : PAD_LOW;
	if (runs && pin == MOTOR)
		see_motor(high);
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	CHECK(pin < PADS);
	pads[pin] = up && !down ? PAD_PULLED_UP : PAD_OTHER_INPUT;
}

/*
 * The button in the hand, which joins its pad to ground, and bounces for some 4 ms at
 * both ends of a press.
 */
static bool
is_pressed(void)
{
	const uint64_t press = now / PRESS_EVERY, within = now % PRESS_EVERY;
	const uint64_t of_a_bounce = 32, bounces = 4 * of_a_bounce;

	if (press < 1 || press > PRESSES || within >= held[press - 1] + bounces)
		return (false);
	return ((within >= bounces && within < held[press - 1]) ||
	    within / of_a_bounce % 2 == 0);
}

bool
smlm_zephyr_pin_high(uint32_t pin)
{
	CHECK(pads[pin] == PAD_PULLED_UP);
	return (pin != BUTTON || !is_pressed());
}

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
{
	CHECK(pin == BUTTON);
	buzz.asked = true;
	buzz.level = high;
}

void
smlm_zephyr_pin_forget(uint32_t pin)
{
	(void)pin;
	buzz.asked = false;
}

void
smlm_zephyr_pwm_set(uint32_t output, uint32_t period, uint32_t pulse,
    bool inverted)
{
	CHECK(output == 0);
	wave.runs = pulse != 0;
	wave.period = period;
	wave.pulse = pulse;
	wave.inverted = inverted;
}

void
smlm_zephyr_pwm_later(uint32_t output, uint64_t at)
{
	CHECK(output == 0);
	wave.start_at = at;
}

uint32_t
smlm_zephyr_analog_count(uint32_t input, bool in_volts)
{
	(void)in_volts;
	CHECK(input == 0 && pads[BATTERY] == PAD_FREE);
	return (converted);
}

/* ---- the table ---------------------------------------------------------- */

static void
configure(const smlm_device_t *entry, uint32_t end)
{
	const int64_t pull[] = { SMLM_KINDS_WORD_Pin_input_pull_up };

	entry->configure(entry->state, entry->ready, NULL, pull, NULL, end);
}

/* The motor's pad is driven throughout; a unit that makes no wave holds its pad low. */
static bool
is_off(uint32_t pad)
{
	return (pad == MOTOR ? pads[pad] == PAD_LOW : !wave.runs);
}

static void
turn_on(const smlm_device_t *entry, uint32_t pad)
{
	if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Pwm_output])
		CHECK(entry->calls[SMLM_KINDS_OPERATION_Pwm_output_set](
		    entry->state, 1000000, 250000, 0) == 0);
	else
		CHECK(entry->calls[SMLM_KINDS_OPERATION_Pin_output_set](
		    entry->state, 1, 0, 0) == 0);
	/* A wave may wait until the unit has stopped. */
	if (wave.start_at != UINT64_MAX) {
		now = wave.start_at;
		wave.start_at = UINT64_MAX;
		smlm_zephyr_pwm_due(0);
	}
	CHECK(!is_off(pad));
	if (pad == MOTOR)
		CHECK(pads[pad] == PAD_HIGH);
	else
		CHECK(!wave.inverted);
	if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Pwm_output])
		CHECK(wave.period == 16000 && wave.pulse == 4000);
}

/* Off once bound and behind every end that the entry admits, and it admits two. */
static void
test_output(const smlm_device_t *entry, uint32_t pad)
{
	const bool is_wave =
	    entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Pwm_output];

	CHECK(entry->end_count == 2);
	CHECK(entry->ends[0] == (is_wave ? SMLM_KINDS_END_Pwm_output_low :
	    SMLM_KINDS_END_Pin_output_low));
	CHECK(entry->ends[1] == (is_wave ? SMLM_KINDS_END_Pwm_output_release :
	    SMLM_KINDS_END_Pin_output_release));
	for (uint32_t i = 0; i < entry->end_count; i++) {
		configure(entry, entry->ends[i]);
		CHECK(is_off(pad));
		turn_on(entry, pad);
		configure(entry, entry->ends[i]);
		CHECK(is_off(pad) && "off once it is bound");
		turn_on(entry, pad);
		entry->reset(entry->state, entry->ends[i]);
		CHECK(is_off(pad) && "off behind its end");
	}
}

static void
test_input(const smlm_device_t *entry, uint32_t pad)
{
	const smlm_range_t *pull =
	    &entry->admits[SMLM_KINDS_PARAMETER_Pin_input_pull];

	CHECK(entry->ready != NULL);
	CHECK(pull->least == SMLM_KINDS_WORD_Pin_input_pull_up);
	CHECK(pull->greatest == SMLM_KINDS_WORD_Pin_input_pull_up);
	configure(entry, entry->ends[0]);
	CHECK(pads[pad] == PAD_PULLED_UP);
	CHECK(entry->end_count == 1);
	entry->reset(entry->state, entry->ends[0]);
	CHECK(pads[pad] == PAD_PULLED_UP && "an end leaves the pad as it is");
}

/* The converter's greatest count is 0.6 V over a half at the pad. */
static void
test_battery(const smlm_device_t *entry)
{
	const uint32_t operation = SMLM_KINDS_OPERATION_Analog_input_microvolts;
	uint64_t microvolts;

	configure(entry, entry->ends[0]);
	converted = 4095;
	CHECK(entry->calls[operation](entry->state, 0, 0, 0) == 4 * 1200000);
	/* 4.2 V of a full battery, within two counts of 1.2 mV. */
	converted = 4095 * 1050 / 1200;
	microvolts = entry->calls[operation](entry->state, 0, 0, 0);
	CHECK(microvolts > 4200000 - 2400 && microvolts < 4200000 + 2400);
}

static void
test_table(void)
{
	uint32_t seen[PARTS] = { 0 }, pinless = 0;

	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *entry = &smlm_board.devices[i];
		const smlm_unit_t *unit = &smlm_board.units[entry->unit];
		pad_t before[PADS];
		uint32_t part = 0;

		if (unit->pin_count == 0) {
			pinless++;
			CHECK(entry->kind ==
			    &smlm_kinds_table[SMLM_KINDS_KIND_Temperature_sensor]);
			CHECK(strcmp(entry->name, "TEMPERATURE") == 0);
			continue;
		}
		while (strcmp(entry->name, parts[part].name) != 0 ||
		    entry->kind != &smlm_kinds_table[parts[part].kind])
			CHECK(++part < PARTS && "a part of the watch's");
		seen[part]++;
		CHECK(!unit->firmware && unit->pins[0] == parts[part].pad &&
		    "the part's pad");
		/* A wave has the unit's counter too, which is behind the pads. */
		CHECK(unit->pin_count ==
		    (parts[part].kind == SMLM_KINDS_KIND_Pwm_output ? 2 : 1));
		CHECK(unit->pin_count == 1 || unit->pins[1] >= PADS);
		memcpy(before, pads, sizeof(pads));
		if (parts[part].kind == SMLM_KINDS_KIND_Pin_input)
			test_input(entry, parts[part].pad);
		else if (parts[part].kind == SMLM_KINDS_KIND_Analog_input)
			test_battery(entry);
		else
			test_output(entry, parts[part].pad);
		for (uint32_t pad = 0; pad < PADS; pad++)
			CHECK((pads[pad] == before[pad] || pad == parts[part].pad) &&
			    "no other pad");
	}
	for (uint32_t i = 0; i < PARTS; i++)
		CHECK(seen[i] == 1);
	CHECK(pinless == 1);
	puts("the table");
}

/* ---- the firmware's own program ----------------------------------------- */

uint64_t
smlm_zephyr_now(void)
{
	return (now);
}

uint32_t
smlm_zephyr_chance(void)
{
	return (SMLM_ZEPHYR_CHANCE_STATED);
}

void
smlm_zephyr_alarm(uint64_t at)
{
	alarm_at = at;
}

bool
smlm_zephyr_alarm_set(void)
{
	return (alarm_at != UINT64_MAX);
}

void
smlm_zephyr_doorbell_ring(void)
{
}

void
smlm_zephyr_doorbell_clear(void)
{
}

/* Goes to the time that is asked for, or to the button's level that is, tick by tick. */
void
smlm_zephyr_idle_until(uint64_t wake)
{
	while (now < wake) {
		if (now >= LAST_TICK)
			longjmp(ended, 1);
		now++;
		if (buzz.asked && !is_pressed() == buzz.level) {
			buzz.asked = false;
			smlm_zephyr_pin_changed(BUTTON);
			return;
		}
	}
}

smlm_zephyr_range_t
smlm_zephyr_arena(void)
{
	return ((smlm_zephyr_range_t){ .base = arena, .bytes = arena_bytes });
}

smlm_image_t
smlm_zephyr_app_image(void)
{
	return ((smlm_image_t){ .bytes = image, .size = image_bytes });
}

void
smlm_zephyr_app_failed(uint32_t flashes)
{
	fprintf(stderr, "the program failed: %u\n", (unsigned int)flashes);
	exit(1);
}

static void
test_buzz(const char *path)
{
	FILE *file = fopen(path, "rb");

	CHECK(file != NULL);
	image_bytes = fread(image, 1, sizeof(image), file);
	CHECK(image_bytes > 0 && image_bytes < sizeof(image));
	(void)fclose(file);
	now = 0;
	runs = true;
	if (setjmp(ended) == 0)
		smlm_zephyr_main();
	CHECK(buzz.count == PRESSES && "the motor answers each press once");
	puts("the program");
}

int
main(int argc, char *argv[])
{
	test_table();
	if (argc == 1)
		return (0);
	CHECK(argc == 3);
	arena_bytes = strtoul(argv[2], NULL, 10);
	CHECK(arena_bytes > 0 && arena_bytes <= sizeof(arena));
	test_buzz(argv[1]);
	return (0);
}
