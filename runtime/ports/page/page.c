/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A board that a page draws: page.h.
 *
 * Seeded faults: SMLM_PAGE_SEED_INVERTED drives a pin to the other level;
 * SMLM_PAGE_SEED_UNJUDGED loads without the verdict; SMLM_PAGE_SEED_ANY_SIZE gives
 * room for an image of any size; SMLM_PAGE_SEED_WHOLE_RUN runs past the caller's grant
 * by nine more; SMLM_PAGE_SEED_CLOCK_BACK lets the clock decrease; and
 * SMLM_PAGE_SEED_TURN_LEFT leaves a turn of the recorder under way behind a program;
 * SMLM_PAGE_SEED_ROOM_LENT gives away the room of a program that runs.
 */

#include <stddef.h>

#include "air.h"
#include "bench.h"
#include "chip.h"
#include "clockwork.h"
#include "hand.h"
#include "i2c_pads.h"
#include "i2c_pair.h"
#include "judge.h"
#include "led_line.h"
#include "light.h"
#include "loudspeaker.h"
#include "matrix.h"
#include "microphone.h"
#include "page.h"
#include "page_time.h"
#include "page_words.h"
#include "panel_line.h"
#include "pins.h"
#include "pulses.h"
#include "pwm.h"
#include "pwm_wave.h"
#include "start.h"

enum {
	TICK_HZ = 1000000,
	/* The largest image that the board's own firmware takes. */
	IMAGE_BYTES = SMLM_CHIP_SLOT(CAPACITY),
};

/* The role in which an image is judged: another only in a module that a test tries. */
#ifndef SMLM_PAGE_ROLE
#define	SMLM_PAGE_ROLE	SMLM_ISA_ROLE_APP
#endif

/* From this on a double skips whole numbers. */
#define	CLOCK_END	0x1p53

static_assert(SMLM_PAGE_ARENA_BYTES % SMLM_ARENA_ALIGN == 0);

/*
 * Each device of the board has a GPIO to itself, but for the parts on its one I2C bus, which
 * share two, and the radio's two, for texts and for voices, which have none: so the bench has
 * room for all.
 */
static_assert(SMLM_PINS == SMLM_CHIP_PADS, "the build's count of the pads");
static_assert(SMLM_PINS + SMLM_RP2_I2C_PARTS + 2 <= SMLM_PAGE_BENCH_DEVICES);

/* The one app of the engine. */
static const smlm_app_id_t the_app = { .number = 1 };

/* The board: all the memory that there is. */
static struct {
	alignas(SMLM_ARENA_ALIGN) uint8_t	arena[SMLM_PAGE_ARENA_BYTES];
	uint8_t		judging[SMLM_VERIFY_SCRATCH_BYTES(IMAGE_BYTES)];
	alignas(SMLM_ARENA_ALIGN) uint8_t	image[IMAGE_BYTES];
	uint32_t	image_bytes;	/* of the room that waits for its start */
	smlm_engine_t	*engine;	/* of the program that runs, or null */
	uint64_t	clock;		/* its last reading for this program */
	uint64_t	wake;
	smlm_page_level_t	levels[SMLM_PINS];
	smlm_page_light_t	lights[SMLM_PINS];
	smlm_page_matrix_t	matrix;
	smlm_page_bench_t	bench;
	uint8_t		line[SMLM_TEXT_SHOWN_BYTES];
	bool		line_cut;
	uint32_t	lines_lost;
	const int16_t	*sound;		/* that the caller was given last */
	uint64_t	lines_told;	/* those said that the caller knows of */
} board;

uint64_t
smlm_page_now(void)
{
	const double reading = smlm_page_clock();

#ifndef SMLM_PAGE_SEED_CLOCK_BACK
	/* What is no number compares false. */
	if (reading > (double)board.clock && reading < CLOCK_END)
#endif
		board.clock = (uint64_t)reading;
	return (board.clock);
}

static uint64_t
port_now([[maybe_unused]] void *ctx)
{
	return (smlm_page_now());
}

/* Nothing interrupts a run: a timer that falls due in one is served at the next. */
static void
port_alarm([[maybe_unused]] void *ctx, [[maybe_unused]] uint64_t at)
{
}

static void
set_level(uint32_t pin, smlm_page_level_t level)
{
	const uint64_t now = smlm_page_now();

	board.levels[pin] = level;
	smlm_page_light_set(&board.lights[pin], level == SMLM_PAGE_LEVEL_HIGH, now);
	if (smlm_page_matrix != NULL)
		smlm_page_matrix_drive(&board.matrix, smlm_page_matrix, pin, level, now);
}

void
smlm_pin_release(uint32_t pin)
{
	set_level(pin, SMLM_PAGE_LEVEL_RELEASED);
}

void
smlm_pin_drive(uint32_t pin, bool high)
{
#ifdef SMLM_PAGE_SEED_INVERTED
	high = !high;
#endif
	set_level(pin, high ? SMLM_PAGE_LEVEL_HIGH : SMLM_PAGE_LEVEL_LOW);
}

/* The pad of a PWM output, whose place this is. */
static uint32_t
pad_of(const void *output)
{
	return (((const smlm_pwm_place_t *)output)->pad);
}

void
smlm_pwm_release(void *output)
{
	smlm_pin_release(pad_of(output));
}

void
smlm_pwm_level(void *output, bool high)
{
	smlm_pin_drive(pad_of(output), high);
}

/* The waves that the board's chip makes, and no other. */
bool
smlm_pwm_wave(void *output, uint32_t period, uint32_t high)
{
	smlm_rp2_wave_t made;

	if (!smlm_rp2_wave_of(period, high, &made))
		return (false);
	board.levels[pad_of(output)] = high == 0 ? SMLM_PAGE_LEVEL_LOW :
	    high == period ? SMLM_PAGE_LEVEL_HIGH : SMLM_PAGE_LEVEL_WAVE;
	smlm_page_light_wave(&board.lights[pad_of(output)], period, high,
	    smlm_page_now());
	return (true);
}

/* The board as it is with no program and no room given. */
static void
clear(void)
{
	board.engine = NULL;
	board.image_bytes = 0;
	board.wake = SMLM_NEVER;
	__builtin_memset(board.levels, 0, sizeof(board.levels));
	__builtin_memset(board.lights, 0, sizeof(board.lights));
	__builtin_memset(&board.bench, 0, sizeof(board.bench));
	smlm_page_i2c_clear();
	board.line_cut = false;
	board.lines_lost = 0;
	board.lines_told = 0;
}

static void
end_program(void)
{
	if (board.engine != NULL)
		smlm_reset_devices(board.engine);
#ifndef SMLM_PAGE_SEED_TURN_LEFT
	for (uint32_t i = 0; smlm_page_clockworks[i] != NULL; i++)
		smlm_page_clockworks[i]->end();
#endif
	clear();
}

void
smlm_page_stop(void)
{
	end_program();
	smlm_page_words_clear();
}

uint8_t *
smlm_page_room_for(uint32_t bytes)
{
#ifndef SMLM_PAGE_SEED_ROOM_LENT
	/* The engine holds the room until it ends. */
	smlm_page_stop();
#endif
#ifndef SMLM_PAGE_SEED_ANY_SIZE
	if (bytes > IMAGE_BYTES)
		return (NULL);
#endif
	board.image_bytes = bytes;
	return (bytes == 0 ? NULL : board.image);
}

/* Whether the engine may see the image; its answer where it may not is at *out. */
static bool
judged(const smlm_image_t *image, smlm_page_start_t *out)
{
	smlm_verdict_t verdict;

#ifdef SMLM_PAGE_SEED_UNJUDGED
	return (true);
#endif
	verdict = smlm_judge(SMLM_PAGE_ROLE, smlm_kinds_table, SMLM_KINDS_COUNT,
	    image->bytes, image->size, board.judging, sizeof(board.judging));
	if (verdict.kind == SMLM_VERDICT_ADMITTED)
		return (true);
	smlm_page_words_refused(&verdict);
	*out = verdict.kind == SMLM_VERDICT_UNJUDGED ? SMLM_PAGE_START_UNJUDGED :
	    SMLM_PAGE_START_REFUSED;
	return (false);
}

/* An engine for the one app in an arena of null bytes, or null; *config is its own. */
static smlm_engine_t *
new_engine(uint32_t chance, smlm_config_t *config)
{
	const smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL,
	    .base = board.arena, .bytes = sizeof(board.arena) };
	const smlm_port_t port = { .now = port_now, .alarm = port_alarm,
	    .tick_hz = TICK_HZ, .chance = chance };
	smlm_engine_t *engine;

	__builtin_memset(board.arena, 0, sizeof(board.arena));
	if (!smlm_ready_config(sizeof(board.arena), smlm_kinds_table,
	    SMLM_KINDS_COUNT, &smlm_board, config) ||
	    smlm_init(&engine, &arena, 1, config, &port) != SMLM_OK)
		return (NULL);
	return (engine);
}

/* The program's time begins: its clock, and what each light is asked for. */
static void
begin_time(void)
{
	uint64_t now;

	board.clock = 0;
	now = smlm_page_now();
	for (uint32_t pin = 0; pin < SMLM_PINS; pin++)
		board.lights[pin] = smlm_page_light_from(now);
	board.matrix = smlm_page_matrix_from(now);
}

static bool
is_thermometer(const smlm_page_device_t *device)
{
	return (device->part == SMLM_PAGE_PART_DHT11 ||
	    device->part == SMLM_PAGE_PART_DHT22);
}

/* Puts the thermometers of the bench on their lines. */
static void
wire_thermometers(void)
{
	const smlm_page_device_t *device;

	for (uint32_t i = 0; i < board.bench.count; i++) {
		device = smlm_page_bench_device(&board.bench, i);
		if (is_thermometer(device))
			smlm_page_pulses_put(device->pin,
			    device->part == SMLM_PAGE_PART_DHT11 ? SMLM_DHT11 :
			    SMLM_DHT22);
	}
}

static smlm_page_start_t
answer_of(smlm_err loaded)
{
	switch (loaded) {
	case SMLM_OK:
		return (SMLM_PAGE_START_STARTED);
	case SMLM_ERR_CATALOG:
		return (SMLM_PAGE_START_NO_DEVICE);
	case SMLM_ERR_MEMORY:
		return (SMLM_PAGE_START_NO_MEMORY);
	default:
		return (SMLM_PAGE_START_NOT_LOADED);
	}
}

smlm_page_start_t
smlm_page_start(uint32_t chance, uint32_t libraries)
{
	const smlm_image_t image = { .bytes = board.image,
	    .size = board.image_bytes };
	smlm_page_start_t answer;
	smlm_config_t config;
	smlm_err loaded;

	if (image.size == 0)
		return (SMLM_PAGE_START_NO_PROGRAM);
	board.image_bytes = 0;
	if (!judged(&image, &answer))
		return (answer);
	begin_time();
	board.engine = new_engine(chance, &config);
	if (board.engine == NULL)
		return (SMLM_PAGE_START_NOT_LOADED);
	loaded = smlm_ready_load(board.engine, &image);
	smlm_page_words_begin(&config, board.engine, &image, loaded);
	if (loaded != SMLM_OK) {
		end_program();
		return (answer_of(loaded));
	}
	smlm_page_bench_lay(&board.bench, board.engine, the_app, &smlm_board,
	    libraries);
	wire_thermometers();
	board.wake = 0;
	return (SMLM_PAGE_START_STARTED);
}

static uint64_t
earlier(uint64_t one, uint64_t other)
{
	return (one < other ? one : other);
}

uint32_t
smlm_page_run(uint32_t fuel)
{
	smlm_result_t result;

	if (board.engine == NULL)
		return (0);
	for (uint32_t i = 0; smlm_page_clockworks[i] != NULL; i++)
		smlm_page_clockworks[i]->serve(smlm_page_now());
	result = smlm_run(board.engine, fuel, SMLM_NEVER);
#ifdef SMLM_PAGE_SEED_WHOLE_RUN
	for (uint32_t more = 0; result.reason == SMLM_RUN_GRANT && more < 9; more++)
		result = smlm_run(board.engine, fuel, SMLM_NEVER);
#endif
	board.wake = result.wake;
	for (uint32_t i = 0; smlm_page_clockworks[i] != NULL; i++)
		board.wake = earlier(board.wake, smlm_page_clockworks[i]->due());
	return (result.reason);
}

double
smlm_page_wake_time(void)
{
	return (board.wake == SMLM_NEVER ? __builtin_inf() : (double)board.wake);
}

smlm_page_level_t
smlm_page_level(uint32_t pin)
{
	return (pin < SMLM_PINS ? board.levels[pin] : SMLM_PAGE_LEVEL_RELEASED);
}

double
smlm_page_brightness(uint32_t pin)
{
	if (pin >= SMLM_PINS)
		return (0);
	return (smlm_page_light_share(&board.lights[pin], smlm_page_now()));
}

double
smlm_page_pitch(uint32_t pin)
{
	return (pin < SMLM_PINS ? smlm_page_light_pitch(&board.lights[pin]) : 0);
}

uint32_t
smlm_page_devices(void)
{
	return (board.bench.count);
}

/* The device of that number; of one that there is not, a contact with nothing. */
static const smlm_page_device_t *
device_at(uint32_t device)
{
	static const smlm_page_device_t nothing = { .contact = "",
	    .pin = SMLM_PAGE_NO_PIN, .part = SMLM_PAGE_PART_NONE };
	const smlm_page_device_t *found =
	    smlm_page_bench_device(&board.bench, device);

	return (found != NULL ? found : &nothing);
}

smlm_page_part_t
smlm_page_device_part(uint32_t device)
{
	return (device_at(device)->part);
}

uint32_t
smlm_page_device_pin(uint32_t device)
{
	return (device_at(device)->pin);
}

uint32_t
smlm_page_device_leds(uint32_t device)
{
	return (device_at(device)->leds);
}

const uint8_t *
smlm_page_device_colors(uint32_t device)
{
	const smlm_page_device_t *at = device_at(device);

	if (at->leds == 0)
		return (NULL);
	if (at->part == SMLM_PAGE_PART_STRIP)
		return (smlm_page_led_line_colors(smlm_page_now()));
	if (at->part == SMLM_PAGE_PART_PANEL)
		return (smlm_page_panel_line_colors(smlm_page_now()));
	return (smlm_page_matrix_colors(&board.matrix, smlm_page_now()));
}

const char *
smlm_page_device_contact(uint32_t device)
{
	return (device_at(device)->contact);
}

const char *
smlm_page_device_field(uint32_t device)
{
	return (device_at(device)->field.untrusted);
}

uint32_t
smlm_page_device_field_bytes(uint32_t device)
{
	const uint32_t bytes = device_at(device)->field.bytes;

	return (bytes < SMLM_NAME_BYTES_MAX ? bytes : SMLM_NAME_BYTES_MAX);
}

const uint8_t *
smlm_page_device_dots(uint32_t device)
{
	const smlm_page_device_t *at = device_at(device);

	return (at->part == SMLM_PAGE_PART_SCREEN ?
	    smlm_page_i2c_dots(at->address) : NULL);
}

uint32_t
smlm_page_device_state(uint32_t device)
{
	const smlm_page_device_t *at = device_at(device);

	if (at->part == SMLM_PAGE_PART_MICROPHONE)
		return (smlm_page_microphone_listens());
	if (at->part == SMLM_PAGE_PART_OTHER_BOARD)
		return (smlm_page_air_other());
	return (0);
}

uint32_t
smlm_page_device_levels(uint32_t device)
{
	board.sound = NULL;
	if (device_at(device)->part != SMLM_PAGE_PART_LOUDSPEAKER)
		return (0);
	return (smlm_page_loudspeaker_take(&board.sound));
}

const int16_t *
smlm_page_levels_address(void)
{
	return (board.sound);
}

bool
smlm_page_set(uint32_t device, uint32_t what, int32_t value)
{
	const smlm_page_device_t *at = device_at(device);

	if (!smlm_page_device_takes(at, what, value))
		return (false);
	if (is_thermometer(at))
		smlm_page_pulses_set(at->pin, what, value);
	else if (at->part == SMLM_PAGE_PART_MICROPHONE) {
		if (value != 0)
			smlm_page_microphone_clap();
	} else if (smlm_page_hand_sets(at->pin, (uint32_t)value))
		board.wake = 0;
	return (true);
}

int32_t
smlm_page_next_line(void)
{
	smlm_text_item_t item;
	uint64_t before, lost;

	board.line_cut = false;
	board.lines_lost = 0;
	if (board.engine == NULL ||
	    !smlm_text_next(board.engine, the_app, &item) ||
	    item.kind == SMLM_TEXT_NOTHING)
		return (SMLM_PAGE_NO_LINE);
	before = item.kind == SMLM_TEXT_RECORD ? item.number : item.said;
	lost = before - board.lines_told;
	board.lines_lost = lost < UINT32_MAX ? (uint32_t)lost : UINT32_MAX;
	if (item.kind != SMLM_TEXT_RECORD) {
		board.lines_told = before;
		(void)smlm_text_release(board.engine, the_app, before);
		return (SMLM_PAGE_NO_LINE);
	}
	__builtin_memcpy(board.line, item.first, item.first_bytes);
	__builtin_memcpy(&board.line[item.first_bytes], item.second,
	    item.second_bytes);
	board.line_cut = item.cut;
	board.lines_told = before + 1;
	(void)smlm_text_release(board.engine, the_app, before + 1);
	return ((int32_t)(item.first_bytes + item.second_bytes));
}

const uint8_t *
smlm_page_line_address(void)
{
	return (board.line);
}

uint32_t
smlm_page_lines_lost(void)
{
	return (board.lines_lost);
}

bool
smlm_page_line_cut(void)
{
	return (board.line_cut);
}

uint32_t
smlm_page_words(void)
{
	smlm_text_item_t item;

	if (board.engine != NULL &&
	    smlm_text_next(board.engine, the_app, &item) &&
	    item.kind != SMLM_TEXT_NOTHING)
		return (0);
	return (smlm_page_words_make(smlm_page_now()));
}
