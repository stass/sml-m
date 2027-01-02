/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The micro:bit V2's table on a host: each name reaches the pad that the board's
 * published pinout gives it, an output drives that pad to its level and an end leaves
 * it so, and an input admits the pulls that the board's own resistors leave of use.  The
 * LEDs' rows and columns are outputs alone, and each column is a contact's pad too.
 *
 *   test_microbit [HEART ARENA_BYTES]
 *
 * With the image of the heart example, and the bytes of the arena that a firmware has,
 * the program runs over the same pads, and the test looks at the LEDs: at each picture
 * that two passes over the rows show alike, first those of a text that moves through.
 * Beside the heart a process computes without rest, so the clock here moves at each
 * reading.
 */

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_image.h"
#include "board.h"
#include "i2c_buses.h"
#include "input.h"
#include "pins.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_port.h"

typedef enum pad { PAD_UNKNOWN, PAD_FREE, PAD_LOW, PAD_HIGH, PAD_INPUT } pad_t;

/*
 * What holds a contact: nothing, a resistor to the supply, or that and a button; or no
 * contact but a line of the LEDs.
 */
typedef enum held { LOOSE, HIGH, BUTTON, LEDS } held_t;

static const struct {
	const char	*name;
	uint32_t	 pad;
	held_t		 held;
} contacts[] = {
	{ "P0", 2, LOOSE }, { "P1", 3, LOOSE }, { "P2", 4, LOOSE },
	{ "P3", 31, LOOSE }, { "P4", 28, LOOSE }, { "P5", 14, BUTTON },
	{ "P6", 32 + 5, LOOSE }, { "P7", 11, LOOSE }, { "P8", 10, LOOSE },
	{ "P9", 9, LOOSE }, { "P10", 30, LOOSE }, { "P11", 23, BUTTON },
	{ "P12", 12, LOOSE }, { "P13", 17, LOOSE }, { "P14", 1, LOOSE },
	{ "P15", 13, LOOSE }, { "P16", 32 + 2, LOOSE }, { "P19", 26, HIGH },
	{ "P20", 32 + 0, HIGH }, { "A", 14, BUTTON }, { "B", 23, BUTTON },
	{ "ROW1", 21, LEDS }, { "ROW2", 22, LEDS }, { "ROW3", 15, LEDS },
	{ "ROW4", 24, LEDS }, { "ROW5", 19, LEDS }, { "COL1", 28, LEDS },
	{ "COL2", 11, LEDS }, { "COL3", 31, LEDS }, { "COL4", 32 + 5, LEDS },
	{ "COL5", 30, LEDS },
};

enum { CONTACTS = sizeof(contacts) / sizeof(contacts[0]) };

static pad_t pads[SMLM_ZEPHYR_PADS];

enum {
	SIDE = 5,
	IMAGE_BYTES = 65536,
	MOST_ARENA_BYTES = 262144,
	/* What a row's turn may last, in ticks: 3 ms, rounded up, and a third more. */
	LEAST_TURN = 99,
	GREATEST_TURN = 132,
	/* The longest run takes 7 s: in 20 something has stopped. */
	LAST_TICK = 20 * 32768,
};

static const uint32_t rows[SIDE] = { 21, 22, 15, 24, 19 };
static const uint32_t columns[SIDE] = { 28, 11, 31, 32 + 5, 30 };

/*
 * HELLO! as its columns move through, row after row from the top, behind the dark that it
 * comes out of and before the one that it leaves; the pictures of it, from its first
 * column at the right to the dark one; and the ticks that each stays: 150 ms, and what
 * two passes over the rows are longer or shorter.
 */
static const char *const hello[SIDE] = {
	".....#..#.####.#....#.....##..#.....",
	".....#..#.#....#....#....#..#.#.....",
	".....####.###..#....#....#..#.#.....",
	".....#..#.#....#....#....#..#.......",
	".....#..#.####.####.####..##..#.....",
};
enum { TEXT_PICTURES = 31, LEAST_STEP = 3932, GREATEST_STEP = 5898 };

/* The heart, row after row from the top, and the passes that it is looked at. */
static const char heart[] = ".#.#.##########.###...#..";
enum { HEARTS_SEEN = 100 };

static const char dark[] = ".........................";

/* The LEDs: the row that is lit or SIDE, since when, and what the passes showed. */
static struct {
	uint32_t	row, next;
	uint64_t	since;
	char		pass[SIDE * SIDE + 1], before[SIDE * SIDE + 1];
	char		seen[SIDE * SIDE + 1];
	uint32_t	pictures;
} screen;

const uint32_t smlm_zephyr_tick_hz = 32768;

static uint64_t now, alarm_at = UINT64_MAX;
static jmp_buf ended;
static void (*see)(void);	/* what an eye sees is this program's */
static bool runs;

alignas(8) static uint8_t image[IMAGE_BYTES];
static size_t image_bytes;
alignas(8) static uint8_t arena[MOST_ARENA_BYTES];
static size_t arena_bytes;

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	exit(1);
}

/* ---- the LEDs ---- */

/*
 * The places of the marble, row after row: it starts in the middle and rolls to the
 * corner that is held low, at the bottom right, and then along the bottom to the left.
 */
static const uint32_t marble_places[] = { 12, 18, 24, 23, 22, 21, 20 };
enum { PLACES = sizeof(marble_places) / sizeof(marble_places[0]), TO_THE_LEFT = 3 };

static void
see_marble(void)
{
	char expected[SIDE * SIDE + 1] = { 0 };
	uint32_t n;

	if (strcmp(screen.pass, screen.seen) == 0)
		return;
	n = screen.pictures++;
	memset(expected, '.', SIDE * SIDE);
	expected[marble_places[n]] = '#';
	CHECK(strcmp(screen.pass, expected) == 0);
	memcpy(screen.seen, screen.pass, sizeof(screen.seen));
	if (n + 1 == PLACES)
		longjmp(ended, 1);
}

/*
 * The text moves through by a column at a time.  Once the heart is there it stays,
 * whole.
 */
static void
see_heart(void)
{
	static uint64_t moved_at;
	char expected[SIDE * SIDE + 1] = { 0 };

	if (screen.pictures < TEXT_PICTURES) {
		if (strcmp(screen.pass, screen.seen) == 0)
			return;
		screen.pictures++;
		for (uint32_t y = 0; y < SIDE; y++)
			memcpy(&expected[y * SIDE], &hello[y][screen.pictures],
			    SIDE);
		CHECK(strcmp(screen.pass, expected) == 0);
		CHECK(moved_at == 0 || (now - moved_at >= LEAST_STEP &&
		    now - moved_at <= GREATEST_STEP));
		moved_at = now;
		memcpy(screen.seen, screen.pass, sizeof(screen.seen));
		return;
	}
	if (screen.pictures == TEXT_PICTURES && strcmp(screen.pass, dark) == 0)
		return;
	CHECK(strcmp(screen.pass, heart) == 0);
	if (++screen.pictures == TEXT_PICTURES + HEARTS_SEEN)
		longjmp(ended, 1);
}

static void
light_row(uint32_t y)
{
	CHECK(screen.row == SIDE && "one row is lit at a time");
	CHECK(y == screen.next && "each row has its turn");
	CHECK(screen.since == 0 || (now - screen.since >= LEAST_TURN &&
	    now - screen.since <= GREATEST_TURN));
	screen.since = now;
	screen.row = y;
	screen.next = (y + 1) % SIDE;
	for (uint32_t x = 0; x < SIDE; x++)
		screen.pass[y * SIDE + x] = pads[columns[x]] == PAD_LOW ?
		    '#' : '.';
	if (y + 1 < SIDE)
		return;
	if (strcmp(screen.pass, screen.before) == 0)
		see();
	memcpy(screen.before, screen.pass, sizeof(screen.before));
}

static void
watch_leds(uint32_t pin, bool high)
{
	for (uint32_t i = 0; i < SIDE; i++) {
		if (pin == columns[i])
			CHECK(screen.row == SIDE &&
			    "no row is lit while the columns change");
		if (pin != rows[i])
			continue;
		if (high)
			light_row(i);
		else if (screen.row == i)
			screen.row = SIDE;
	}
}

/* ---- the sensor ---- */

/*
 * The part at 0x19 of the bus inside the board, as its maker's data sheet has it: its
 * registers, of which the bit 0x80 beside a number has the next ones follow, with who it
 * is in 0x0F.  It sleeps until its register 0x20 is written, and what it feels is in those
 * from 0x28 on, the lower byte first.  The first question of all it does not hear.
 */
enum { INTERNAL, EDGE, SENSOR_ADDRESS = 0x19, DEAF_TO = 1 };
enum { WHO = 0x0f, AWAKE = 0x20, FELT = 0x28, FOLLOW = 0x80, REGISTERS = 0x80 };

static struct {
	bool			asked;		/* its bus's handler is due */
	bool			answers;	/* once the engine idles */
	smlm_zephyr_i2c_seen_t	seen;
	uint8_t			registers[REGISTERS];
	uint32_t		questions;
} sensor = { .registers[WHO] = 0x33 };

static smlm_zephyr_i2c_bus_t claimed[SMLM_ZEPHYR_I2C_BUSES];

void
smlm_zephyr_i2c_claim(uint32_t bus, uint32_t data, uint32_t clock)
{
	claimed[bus] = (smlm_zephyr_i2c_bus_t){ bus, data, clock };
}

bool
smlm_zephyr_i2c_data_high(uint32_t bus)
{
	return (bus == INTERNAL);
}

bool
smlm_zephyr_i2c_clock_high(uint32_t bus)
{
	return (bus == INTERNAL);
}

void
smlm_zephyr_i2c_begin(uint32_t bus, bool fast, uint32_t address,
    uint8_t *bytes, uint32_t count, uint32_t wanted)
{
	/* The board pulls down on the right and at the bottom, and later on the left. */
	const int16_t x = screen.pictures < TO_THE_LEFT ? 8000 : -8000;
	const int16_t y = screen.pictures < TO_THE_LEFT ? -8000 : 0;
	const uint32_t first = bytes[0] % REGISTERS;
	uint8_t *felt = &sensor.registers[FELT];

	CHECK(bus == INTERNAL && !fast && address == SENSOR_ADDRESS && !sensor.answers);
	sensor.answers = true;
	sensor.seen = (smlm_zephyr_i2c_seen_t){ .stopped = true, .whole = true };
	if (sensor.questions++ < DEAF_TO) {
		sensor.seen = (smlm_zephyr_i2c_seen_t){ .refused = true,
		    .stopped = true };
		return;
	}
	CHECK(count > 0 && (count == 1) == (wanted > 0));
	CHECK((bytes[0] & FOLLOW) != 0 || count - 1 + wanted == 1);
	CHECK(first + count - 1 + wanted <= REGISTERS);
	memcpy(&sensor.registers[first], bytes + 1, count - 1);
	if (sensor.registers[AWAKE] >> 4 != 0) {
		felt[0] = (uint8_t)x;
		felt[1] = (uint8_t)((uint16_t)x >> 8);
		felt[2] = (uint8_t)y;
		felt[3] = (uint8_t)((uint16_t)y >> 8);
	}
	memcpy(bytes, &sensor.registers[first], wanted);
}

void
smlm_zephyr_i2c_end(uint32_t bus)
{
	CHECK(bus == INTERNAL);
}

void
smlm_zephyr_i2c_clock(uint32_t bus, bool high)
{
	(void)bus;
	(void)high;
	CHECK(false && "a line that is free is not clocked");
}

void
smlm_zephyr_i2c_stop(uint32_t bus)
{
	(void)bus;
	CHECK(false && "each question has its answer in time");
}

void
smlm_zephyr_i2c_pend(uint32_t bus)
{
	CHECK(bus == INTERNAL && !sensor.asked);
	sensor.asked = true;
}

void
smlm_zephyr_i2c_alarm(uint32_t bus, uint64_t at)
{
	(void)bus;
	(void)at;
}

uint32_t
smlm_zephyr_i2c_lock(void)
{
	return (0);
}

void
smlm_zephyr_i2c_unlock(uint32_t before)
{
	(void)before;
}

/* ---- the glue ---- */

/* No reading finds the time of the one before, though no process waits. */
uint64_t
smlm_zephyr_now(void)
{
	CHECK(now < LAST_TICK && "the pictures go on");
	return (++now);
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
smlm_zephyr_doorbell_clear(void)
{
}

void
smlm_zephyr_idle_until(uint64_t wake)
{
	CHECK((see == see_marble || screen.pictures <= TEXT_PICTURES ||
	    wake == 0) && "a process computes");
	if (sensor.asked) {
		sensor.asked = false;
		smlm_zephyr_i2c_event(INTERNAL, &(smlm_zephyr_i2c_seen_t){ 0 });
	} else if (sensor.answers) {
		sensor.answers = false;
		smlm_zephyr_i2c_event(INTERNAL, &sensor.seen);
	} else if (now < wake) {
		CHECK(wake < LAST_TICK && "something is still to come");
		now = wake;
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

void
smlm_zephyr_pin_release(uint32_t pin)
{
	pads[pin] = PAD_FREE;
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	CHECK(pads[pin] != PAD_UNKNOWN && "a pad is released before it is driven");
	pads[pin] = high ? PAD_HIGH : PAD_LOW;
	if (runs)
		watch_leds(pin, high);
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	CHECK(!(up && down));
	pads[pin] = PAD_INPUT;
}

bool
smlm_zephyr_pin_high(uint32_t pin)
{
	return (pads[pin] == PAD_HIGH);
}

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
}

void
smlm_zephyr_pin_forget(uint32_t pin)
{
	(void)pin;
}

void
smlm_zephyr_doorbell_ring(void)
{
}

/* ---- the table ---- */

static uint32_t
contact_of(const char *name)
{
	uint32_t i = 0;

	while (strcmp(name, contacts[i].name) != 0)
		CHECK(++i < CONTACTS);
	return (i);
}

static void
test_output(const smlm_device_t *entry, uint32_t pad)
{
	entry->configure(entry->state, NULL, NULL, NULL, NULL,
	    SMLM_KINDS_END_Pin_output_low);
	CHECK(pads[pad] == PAD_FREE);
	(void)entry->calls[SMLM_KINDS_OPERATION_Pin_output_set](entry->state, 1,
	    0, 0);
	CHECK(pads[pad] == PAD_HIGH);
	entry->reset(entry->state, SMLM_KINDS_END_Pin_output_low);
	CHECK(pads[pad] == PAD_LOW);
	entry->configure(entry->state, NULL, NULL, NULL, NULL,
	    SMLM_KINDS_END_Pin_output_release);
	entry->reset(entry->state, SMLM_KINDS_END_Pin_output_release);
	CHECK(pads[pad] == PAD_FREE);
}

static void
test_input(const smlm_device_t *entry, held_t held)
{
	const smlm_range_t *pull =
	    &entry->admits[SMLM_KINDS_PARAMETER_Pin_input_pull];

	CHECK(entry->ready != NULL);
	CHECK(pull->greatest == SMLM_KINDS_WORD_Pin_input_pull_up);
	CHECK(pull->least == (held == LOOSE ?
	    SMLM_KINDS_WORD_Pin_input_pull_down : held == HIGH ?
	    SMLM_KINDS_WORD_Pin_input_pull_none :
	    SMLM_KINDS_WORD_Pin_input_pull_up));
}

/*
 * The bus inside the board, on pads that no contact has, takes the addresses of the
 * sensors that the makers fit, 0x19, 0x1E and 0x1F, and none of the interface chip's,
 * from 0x70 on.  The edge's takes any, on the pads of P20 and P19.
 */
static void
test_bus(const smlm_device_t *entry, const smlm_unit_t *unit)
{
	const bool inside = strcmp(entry->name, "INTERNAL") == 0;
	const uint32_t bus = inside ? INTERNAL : EDGE;
	const int64_t values[] = { 0x19, SMLM_I2C_SLOW };
	struct {
		smlm_bus_client_t	client;
		uint8_t			room[SMLM_ZEPHYR_I2C_ROOM];
	} storage = { 0 };

	CHECK(inside || strcmp(entry->name, "I2C") == 0);
	CHECK(unit->pin_count == 2 && !unit->firmware);
	CHECK(unit->pins[0] == (inside ? 16 : contacts[contact_of("P20")].pad));
	CHECK(unit->pins[1] == (inside ? 8 : contacts[contact_of("P19")].pad));
	CHECK(entry->admits[0].least == (inside ? 0x19 :
	    SMLM_KINDS_LEAST_I2c_device_address));
	CHECK(entry->admits[0].greatest == (inside ? 0x1F :
	    SMLM_KINDS_GREATEST_I2c_device_address));
	/* What the interface chip bears on the bus inside is not known. */
	CHECK(entry->range_counts[1] == (inside ? 1 : 2));
	CHECK(entry->storage.fixed == sizeof(storage));
	entry->configure(entry->state, entry->ready, &storage, values, NULL,
	    SMLM_KINDS_END_I2c_device_cancel);
	CHECK(claimed[bus].data == unit->pins[0] &&
	    claimed[bus].clock == unit->pins[1]);
	entry->reset(&storage, SMLM_KINDS_END_I2c_device_cancel);
	CHECK(smlm_zephyr_i2c_quiet());
}

/* A half of the serial line has the contact's pad, and answers for both by the whole. */
static void
test_half(const smlm_unit_t *unit, uint32_t pad, bool receives)
{
	CHECK(unit->pin_count == 2 && !unit->firmware && unit->whole == 1);
	CHECK(unit->pins[0] == pad);
	CHECK(unit->pins[1] == SMLM_ZEPHYR_FIRST_HALF + (receives ? 0 : 1));
	CHECK(unit->pins[1] < smlm_board.pin_count);
}

/* The edge's SPI bus is on P13, P15 and P14, of the clock, the data out and in. */
static void
test_spi(const smlm_unit_t *unit)
{
	CHECK(unit->pin_count == 3 && unit->firmware == 0);
	CHECK(unit->pins[0] == contacts[contact_of("P13")].pad);
	CHECK(unit->pins[1] == contacts[contact_of("P15")].pad);
	CHECK(unit->pins[2] == contacts[contact_of("P14")].pad);
}

/* The recorder has a pad of its own for its clock, which no contact is wired to. */
static void
test_recorder(const smlm_unit_t *unit)
{
	CHECK(unit->pin_count == 1 && unit->firmware == 0);
	for (uint32_t i = 0; i < CONTACTS; i++)
		CHECK(contacts[i].pad != unit->pins[0]);
}

enum { CONVERTER_INPUTS = 8 };

/* The converter's input that a pad is, by the chip's own list. */
static uint32_t
input_of(uint32_t pad)
{
	static const uint32_t of_inputs[CONVERTER_INPUTS] = { 2, 3, 4, 5, 28, 29, 30, 31 };
	uint32_t input = 0;

	while (of_inputs[input] != pad)
		CHECK(++input < CONVERTER_INPUTS);
	return (input);
}

/* A unit of the converter: its pad, and so many of the converter's inputs from first on. */
static void
test_converter(const smlm_unit_t *unit, uint32_t pad, uint32_t first, uint32_t count)
{
	CHECK(unit->pin_count == 1 + count && !unit->firmware && unit->pins[0] == pad);
	for (uint32_t i = 0; i < count; i++)
		CHECK(unit->pins[1 + i] == SMLM_ZEPHYR_FIRST_ANALOG + first + i);
}

static void
test_table(void)
{
	uint32_t buses = 0, spi = 0, recorders = 0, waves = 0, voltages = 0,
	    microphones = 0, touches = 0;
	uint32_t receivers[CONTACTS] = { 0 }, senders[CONTACTS] = { 0 };
	uint32_t outputs[CONTACTS] = { 0 }, inputs[CONTACTS] = { 0 };

	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *entry = &smlm_board.devices[i];
		const smlm_unit_t *unit = &smlm_board.units[entry->unit];
		uint32_t contact;

		if (unit->pin_count == 0)
			continue;
		if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_I2c_device]) {
			test_bus(entry, unit);
			buses++;
			continue;
		}
		if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Spi_device]) {
			test_spi(unit);
			spi++;
			continue;
		}
		if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Pulse_line]) {
			test_recorder(unit);
			recorders++;
			continue;
		}
		/* test_waves.c has what these make. */
		if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Pwm_output]) {
			waves++;
			continue;
		}
		/* test_microphone.c has what this one hears. */
		if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Samples_input]) {
			test_converter(unit, 5, 0, CONVERTER_INPUTS);
			microphones++;
			continue;
		}
		/* test_touch.c has what these feel, and each one's pad. */
		if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Touch_pad]) {
			CHECK(unit->pin_count == 1 && !unit->firmware);
			touches++;
			continue;
		}
		contact = contact_of(entry->name);
		/* test_touch.c has what this one measures too. */
		if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Light_row]) {
			CHECK(contacts[contact].held == LEDS && unit->pin_count == 1 &&
			    unit->pins[0] == contacts[contact].pad && !unit->firmware);
			continue;
		}
		/* test_voltages.c has what these answer. */
		if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Analog_input]) {
			test_converter(unit, contacts[contact].pad,
			    input_of(contacts[contact].pad), 1);
			voltages++;
			continue;
		}
		if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Stream_reader]) {
			test_half(unit, contacts[contact].pad, true);
			receivers[contact]++;
			continue;
		}
		if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Stream_writer]) {
			test_half(unit, contacts[contact].pad, false);
			senders[contact]++;
			continue;
		}
		CHECK(unit->pin_count == 1 && !unit->firmware);
		CHECK(unit->pins[0] == contacts[contact].pad);
		if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Pin_output]) {
			test_output(entry, contacts[contact].pad);
			outputs[contact]++;
		} else {
			CHECK(entry->kind ==
			    &smlm_kinds_table[SMLM_KINDS_KIND_Pin_input]);
			test_input(entry, contacts[contact].held);
			inputs[contact]++;
		}
	}
	/* A button would short an output that is high to ground. */
	for (uint32_t i = 0; i < CONTACTS; i++) {
		CHECK(inputs[i] == (contacts[i].held == LEDS ? 0 : 1));
		CHECK(outputs[i] == (contacts[i].held == BUTTON ? 0 : 1));
		/* What goes both ways is either half of the line. */
		CHECK(receivers[i] == inputs[i] * outputs[i]);
		CHECK(senders[i] == inputs[i] * outputs[i]);
	}
	CHECK(buses == SMLM_ZEPHYR_I2C_BUSES && spi == 1 && recorders == 1 &&
	    waves == 4 && voltages == 6 && microphones == 1 && touches == 4);
	puts("the table");
}

/* The program of an image, until an eye has seen all that it is to see. */
static void
test_program(const char *path, void (*eye)(void), const char *what)
{
	FILE *file = fopen(path, "rb");

	CHECK(file != NULL);
	image_bytes = fread(image, 1, sizeof(image), file);
	CHECK(image_bytes > 0 && image_bytes < sizeof(image));
	fclose(file);
	memset(pads, 0, sizeof(pads));
	memset(screen.pass, '.', SIDE * SIDE);
	memcpy(screen.seen, dark, sizeof(screen.seen));
	screen.row = SIDE;
	see = eye;
	runs = true;
	if (setjmp(ended) == 0)
		smlm_zephyr_main();
	puts(what);
}

int
main(int argc, char *argv[])
{
	test_table();
	if (argc == 1)
		return (0);
	CHECK(argc == 4);
	arena_bytes = strtoul(argv[2], NULL, 10);
	CHECK(arena_bytes > 0 && arena_bytes <= sizeof(arena));
	/* A program does not end, so each run of the test has one. */
	if (strcmp(argv[3], "marble") == 0)
		test_program(argv[1], see_marble, "the marble");
	else
		test_program(argv[1], see_heart, "the heart");
	return (0);
}
