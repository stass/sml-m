/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Runs the program of an image on the board that a page draws, on a clock of its own,
 * and prints what a page would see:
 *
 *	page_runner IMAGE FUEL RUNS [PROJECT]
 *
 * PROJECT has what the board is told of the program's project file (page.h).
 * FUEL is the grant of each run and RUNS how many there are at most.  Behind a run
 * after which nothing can run the clock moves to the time that the program waits for,
 * and behind any other by a thousandth of a second.  The lines, whose T is the clock:
 *
 *	too_large			the board has no room for such an image
 *	start ANSWER			the number of an answer of smlm_page_start()
 *	T pin P LEVEL			released, low or high
 *	T light P SHARE			in thousandths, over the time since the last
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

static double	clock_us;

double
smlm_page_clock(void)
{
	return (clock_us);
}

static void
print_levels(void)
{
	static const char *const names[] = { "released", "low", "high" };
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
run(uint32_t fuel, uint32_t runs)
{
	double wake = 0;

	for (uint32_t i = 0; i < runs && !isinf(wake); i++) {
		(void)smlm_page_run(fuel);
		print_levels();
		print_lines();
		print_words();
		wake = smlm_page_wake_time();
		if (wake == 0)
			clock_us += A_RUN_US;
		else if (!isinf(wake) && wake > clock_us)
			clock_us = wake;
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
		fputs("page_runner: FUEL and RUNS are numbers\n", stderr);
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

int
main(int argc, char *argv[])
{
	smlm_page_start_t answer;

	if (argc != 4 && argc != 5) {
		fputs("usage: page_runner IMAGE FUEL RUNS [PROJECT]\n", stderr);
		return (FAILED);
	}
	if (!hand_over(argv[1], smlm_page_room_for)) {
		puts("too_large");
	} else {
		if (argc == 5 && !hand_over(argv[4], smlm_page_project_room_for))
			puts("no room for the project");
		answer = smlm_page_start(1);
		printf("start %" PRIu32 "\n", (uint32_t)answer);
		print_words();
		if (answer == SMLM_PAGE_START_STARTED)
			run(number_of(argv[2]), number_of(argv[3]));
	}
	return (fflush(stdout) == 0 ? 0 : FAILED);
}
