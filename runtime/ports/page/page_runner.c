/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Runs the program of an image on the board that a page draws, on a clock of its own,
 * and prints what a page would see:
 *
 *	page_runner_BOARD IMAGE FUEL RUNS [PROJECT [LIBRARIES [T:DEVICE:WHAT:VALUE]...]]
 *
 * FUEL is the grant of each run and RUNS how many there are at most.  PROJECT has what
 * the board is told of the program's project file (page.h), and is a hyphen for nothing.
 * LIBRARIES is the number of the bits that smlm_page_start() takes.  Each of what follows is a hand, in
 * the order of its times: once the clock is at T it sets WHAT, a number of
 * smlm_page_takes_t, of the device to VALUE.  Behind a run after which nothing can run
 * the clock moves to the time that the program waits for, or to that of the next hand if
 * that is before it, and behind any other by a thousandth of a second.  The lines,
 * whose T is the clock:
 *
 *	too_large			the board has no room for such an image
 *	start ANSWER			the number of an answer of smlm_page_start()
 *	device D PART PIN CONTACT FIELD	of the bench, by numbers; the field in hex
 *	T hand D WHAT VALUE [refused]
 *	T pin P LEVEL			released, low, high or wave
 *	T light P SHARE			in thousandths, over the time since the last
 *	T pitch P HERTZ			of a buzzer, rounded down
 *	T strip D COLORS		of a strip, where they changed: each LED's in hex
 *	T panel D COLORS		of a panel, likewise
 *	T matrix D COLORS		of LEDs in rows and columns, likewise
 *	T screen D DOTS			of a screen, where they changed: eight of a row in
 *					two digits of hex, the left one highest
 *	T state D STATE			of a microphone or another board, where it changed
 *	T sound D COUNT LOUDNESS SUM	what a loudspeaker played since the last run: how many
 *					levels, the root of the mean of their squares, and a
 *					sum over them all in their order
 *	T said HEX [cut]		a line of the program, a hyphen for none
 *	T lost COUNT			lines that the board did not keep
 *	> WORDS				a line of smlm's, behind a start or a run
 *	T waits | T runs | T quiet	how it stood behind the last run
 *	T stopped			behind which each pin is told of once more
 *
 * web/test/page_runner.mjs prints the same of the board's WebAssembly module, and what is
 * compared is the two outputs.
 */

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "page.h"
#include "section_file.h"

/* More pins than a drawn board has. */
enum { PINS = 64, FILE_CAP = 1 << 20, FAILED = 4 };

#define	A_RUN_US	1000.0

/* A hand that sets a part. */
typedef struct {
	uint32_t	at, device, what;
	int32_t		value;
} hand_t;

enum { HANDS = 64 };

typedef struct {
	hand_t		hands[HANDS];
	uint32_t	count;
	uint32_t	done;
} script_t;

static double	clock_us;

double
smlm_page_clock(void)
{
	return (clock_us);
}

static void
print_levels(void)
{
	static const char *const names[] = { "released", "low", "high",
	    "wave" };
	static smlm_page_level_t last[PINS];

	for (uint32_t pin = 0; pin < PINS; pin++) {
		const smlm_page_level_t level = smlm_page_level(pin);

		if (level != last[pin])
			printf("%.0f pin %" PRIu32 " %s\n", clock_us, pin,
			    names[level]);
		last[pin] = level;
	}
}

static void
print_lights(void)
{
	static uint32_t last[PINS];

	for (uint32_t pin = 0; pin < PINS; pin++) {
		const uint32_t share =
		    (uint32_t)(smlm_page_brightness(pin) * 1000);

		if (share != last[pin])
			printf("%.0f light %" PRIu32 " %" PRIu32 "\n",
			    clock_us, pin, share);
		last[pin] = share;
	}
}

static void
print_pitches(void)
{
	static uint32_t last[PINS];

	for (uint32_t i = 0; i < smlm_page_devices(); i++) {
		const uint32_t pin = smlm_page_device_pin(i);
		const uint32_t hertz = (uint32_t)smlm_page_pitch(pin);

		if (smlm_page_device_part(i) != SMLM_PAGE_PART_BUZZER ||
		    hertz == last[pin])
			continue;
		printf("%.0f pitch %" PRIu32 " %" PRIu32 "\n", clock_us, pin, hertz);
		last[pin] = hertz;
	}
}

/* What has colors, by its part. */
static const char *
colored_name(smlm_page_part_t part)
{
	return (part == SMLM_PAGE_PART_PANEL ? "panel" :
	    part == SMLM_PAGE_PART_MATRIX ? "matrix" : "strip");
}

static void
print_strips(void)
{
	enum { BYTES = 3 * SMLM_PAGE_PANEL_COLUMNS * SMLM_PAGE_PANEL_ROWS };
	static uint8_t last[SMLM_PAGE_BENCH_DEVICES][BYTES];

	for (uint32_t i = 0; i < smlm_page_devices(); i++) {
		const uint32_t count = 3 * smlm_page_device_leds(i);
		const uint8_t *const colors = smlm_page_device_colors(i);

		if (count == 0 || memcmp(colors, last[i], count) == 0)
			continue;
		printf("%.0f %s %" PRIu32 " ", clock_us,
		    colored_name(smlm_page_device_part(i)), i);
		for (uint32_t b = 0; b < count; b++)
			printf("%02x", colors[b]);
		putchar('\n');
		memcpy(last[i], colors, count);
	}
}

static void
print_screens(void)
{
	enum { BYTES = SMLM_PAGE_SCREEN_ROWS * SMLM_PAGE_SCREEN_COLUMNS / 8 };
	static uint8_t last[SMLM_PAGE_BENCH_DEVICES][BYTES];
	uint8_t seen[BYTES];

	for (uint32_t i = 0; i < smlm_page_devices(); i++) {
		const uint8_t *const dots = smlm_page_device_dots(i);

		if (dots == NULL)
			continue;
		memset(seen, 0, sizeof(seen));
		for (uint32_t dot = 0; dot < 8 * BYTES; dot++)
			seen[dot / 8] |= (uint8_t)(dots[dot] << (7 - dot % 8));
		if (memcmp(seen, last[i], sizeof(seen)) == 0)
			continue;
		printf("%.0f screen %" PRIu32 " ", clock_us, i);
		for (uint32_t b = 0; b < BYTES; b++)
			printf("%02x", seen[b]);
		putchar('\n');
		memcpy(last[i], seen, sizeof(seen));
	}
}

static void
print_states(void)
{
	static uint32_t last[SMLM_PAGE_BENCH_DEVICES];

	for (uint32_t i = 0; i < smlm_page_devices(); i++) {
		const uint32_t state = smlm_page_device_state(i);

		if (state != last[i])
			printf("%.0f state %" PRIu32 " %" PRIu32 "\n", clock_us, i, state);
		last[i] = state;
	}
}

static void
print_sounds(void)
{
	for (uint32_t i = 0; i < smlm_page_devices(); i++) {
		const uint32_t count = smlm_page_device_levels(i);
		const int16_t *const levels = smlm_page_levels_address();
		double squares = 0;
		uint32_t sum = 0;

		for (uint32_t at = 0; at < count; at++) {
			squares += (double)levels[at] * levels[at];
			sum = sum * 31 + (uint16_t)levels[at];
		}
		if (count != 0)
			printf("%.0f sound %" PRIu32 " %" PRIu32 " %.0f %08" PRIx32 "\n",
			    clock_us, i, count, floor(sqrt(squares / count)), sum);
	}
}

static void
print_bench(void)
{
	for (uint32_t i = 0; i < smlm_page_devices(); i++) {
		printf("device %" PRIu32 " %" PRIu32 " %" PRIu32 " %s ", i,
		    (uint32_t)smlm_page_device_part(i), smlm_page_device_pin(i),
		    smlm_page_device_contact(i));
		for (uint32_t b = 0; b < smlm_page_device_field_bytes(i); b++)
			printf("%02x", (unsigned char)smlm_page_device_field(i)[b]);
		putchar('\n');
	}
}

/* The hands whose time has come; the time of the next, or infinity. */
static double
move_hands(script_t *script)
{
	for (; script->done < script->count; script->done++) {
		const hand_t *hand = &script->hands[script->done];

		if (hand->at > clock_us)
			return (hand->at);
		printf("%.0f hand %" PRIu32 " %" PRIu32 " %" PRId32 "%s\n", clock_us,
		    hand->device, hand->what, hand->value,
		    smlm_page_set(hand->device, hand->what, hand->value) ? "" :
		    " refused");
	}
	return ((double)INFINITY);
}

static void
print_lines(void)
{
	int32_t bytes;

	do {
		bytes = smlm_page_next_line();
		if (smlm_page_lines_lost() != 0)
			printf("%.0f lost %" PRIu32 "\n", clock_us,
			    smlm_page_lines_lost());
		if (bytes == SMLM_PAGE_NO_LINE)
			return;
		printf("%.0f said %s", clock_us, bytes == 0 ? "-" : "");
		for (int32_t i = 0; i < bytes; i++)
			printf("%02x", smlm_page_line_address()[i]);
		puts(smlm_page_line_cut() ? " cut" : "");
	} while (true);
}

static void
print_words(void)
{
	const uint32_t bytes = smlm_page_words();
	const uint8_t *const words = smlm_page_words_address();

	for (uint32_t i = 0; i < bytes; i++) {
		if (i == 0 || words[i - 1] == '\n')
			fputs("> ", stdout);
		putchar(words[i]);
	}
}

/* Runs the started program, and stops it. */
static void
run(uint32_t fuel, uint32_t runs, script_t *script)
{
	double wake = 0, next = 0;

	for (uint32_t i = 0; i < runs && !isinf(fmin(wake, next)); i++) {
		next = move_hands(script);
		(void)smlm_page_run(fuel);
		print_levels();
		print_pitches();
		print_strips();
		print_screens();
		print_states();
		print_sounds();
		print_lines();
		print_words();
		wake = smlm_page_wake_time();
		if (wake == 0)
			clock_us += A_RUN_US;
		else if (!isinf(fmin(wake, next)) && fmin(wake, next) > clock_us)
			clock_us = fmin(wake, next);
		print_lights();
	}
	printf("%.0f %s\n", clock_us,
	    wake == 0 ? "runs" : isinf(wake) ? "quiet" : "waits");
	smlm_page_stop();
	printf("%.0f stopped\n", clock_us);
	print_levels();
	clock_us += A_RUN_US;
	print_lights();
}

static uint32_t
number_of(const char *text)
{
	char *end;
	const unsigned long number = strtoul(text, &end, 10);

	if (*text < '0' || *text > '9' || *end != '\0' || number > UINT32_MAX) {
		fputs("page_runner: FUEL, RUNS and LIBRARIES are numbers\n",
		    stderr);
		exit(FAILED);
	}
	return ((uint32_t)number);
}

/* Puts the file into the room that room_for gives; false for none or for no file. */
static bool
hand_over(const char *path, uint8_t *(*room_for)(uint32_t bytes))
{
	section_file_t file;
	uint8_t *room;

	if (!section_read("page_runner", untrusted_string(path), FILE_CAP, &file))
		exit(FAILED);
	room = room_for((uint32_t)file.size);
	if (room != NULL)
		memcpy(room, file.bytes, file.size);
	free(file.bytes);
	return (room != NULL);
}

/* Reads the hands of the arguments at texts. */
static void
read_hands(char *const texts[], uint32_t count, script_t *script)
{
	int used;

	if (count > HANDS) {
		fputs("page_runner: too many hands\n", stderr);
		exit(FAILED);
	}
	for (uint32_t i = 0; i < count; i++) {
		hand_t *hand = &script->hands[i];

		used = 0;
		if (sscanf(texts[i], "%" SCNu32 ":%" SCNu32 ":%" SCNu32 ":%" SCNd32
		    "%n", &hand->at, &hand->device, &hand->what, &hand->value,
		    &used) != 4 || texts[i][used] != '\0') {
			fputs("page_runner: a hand is T:DEVICE:WHAT:VALUE\n", stderr);
			exit(FAILED);
		}
	}
	script->count = count;
}

int
main(int argc, char *argv[])
{
	static script_t script;
	smlm_page_start_t answer;

	if (argc < 4) {
		fputs("usage: page_runner_BOARD IMAGE FUEL RUNS [PROJECT [LIBRARIES "
		    "[T:DEVICE:WHAT:VALUE]...]]\n", stderr);
		return (FAILED);
	}
	if (argc > 6)
		read_hands(&argv[6], (uint32_t)argc - 6, &script);
	if (!hand_over(argv[1], smlm_page_room_for)) {
		puts("too_large");
	} else {
		if (argc > 4 && strcmp(argv[4], "-") != 0 &&
		    !hand_over(argv[4], smlm_page_project_room_for))
			puts("no room for the project");
		answer = smlm_page_start(1, argc > 5 ? number_of(argv[5]) : 0);
		printf("start %" PRIu32 "\n", (uint32_t)answer);
		print_words();
		if (answer == SMLM_PAGE_START_STARTED) {
			print_bench();
			run(number_of(argv[2]), number_of(argv[3]), &script);
		}
	}
	return (fflush(stdout) == 0 ? 0 : FAILED);
}
