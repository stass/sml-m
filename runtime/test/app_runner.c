/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Runs the processes of one image as a host program does and prints what they
 * did that another process can tell (app_record.h), for the comparison of a
 * compiled app with the evaluator:
 *
 *	app_runner IMAGE FUEL OPTIONS
 *	    [PACE [STOP [TAKES [HANDS [TILTS [STORE [PHONE]]]]]]]
 *
 * FUEL is the grant of each run and OPTIONS the configuration's option bits,
 * both decimal.  PACE is the count of ticks that the clock moves on by at each
 * reading, 0 where it is absent; when no process can act before a time that one
 * waits for, the clock moves to it.  From the clock value STOP on, if it is
 * there and no hyphen, the host stops the app before the next run.  Behind each
 * run whose number TAKES divides the host takes all that the app's text queue
 * holds, and never where TAKES is 0 or absent.  HANDS are the hands on the inputs
 * (runner_devices.h) and TILTS how a hand tilts the sensor of motion
 * (runner_motion.h), each empty where none is stated.  STORE is the file in which the
 * values that the app keeps lie between two runs (runner_store.h); without one they are
 * gone with the run.  PHONE is what a phone writes (runner_bluetooth.h), each where the app
 * waits for nothing else.
 *
 * A reading that moves the clock is the line "clock" and its value, and a timer
 * that is served the line "fired", its process's slot and generation, its token and
 * the count of its due times that it was served for.  A device that signals its process, whose watch
 * then fires, is the line "signaled", its process's slot and generation, its
 * place among those of the process and the watch's token.  A monitor that a
 * cleanup fires is the line "told", its process's slot and generation, its token
 * and the KIND of the end.  Each act is a line,
 * which starts with the slot and the generation of the process that acted:
 *
 *	S G send process S G ANSWER
 *	S G send service N ANSWER
 *	S G receive BYTES
 *	S G tick TOKEN MISSED BYTES
 *	S G answer TOKEN BYTES
 *	S G signal TOKEN BYTES
 *	S G removed
 *	S G gave_up
 *	S G registered TOKEN TICKS
 *	S G expected WORD SERIAL TOKEN
 *	S G reply WORD SERIAL ANSWER
 *	S G watched DEVICE TOKEN
 *	S G takes S
 *	S G spawned CLASS S G BYTES
 *	S G spawned CLASS no_slot
 *	S G spawned CLASS too_large
 *	S G monitored S G TOKEN
 *	S G ended TOKEN KIND BYTES
 *	S G canceled TOKEN
 *	S G said BYTES
 *	S G said BYTES cut
 *	S G instant TICKS
 *	S G slept
 *	S G whereis N none
 *	S G whereis N W S G
 *	S G returned
 *	S G faulted NAME
 *	S G halted
 *	S G cleaned COUNT
 *	S G cleaned COUNT TICKS
 *	S G begun
 *	S G started
 *	restarted TICKS S G ...
 *	stopped
 *
 * A process that is halted was ended by the halt of its app.  Cleaned is the last
 * unit of a cleanup, which discarded COUNT messages and firings and, where a
 * restart follows, begins the next process at TICKS; begun is that beginning; and
 * started is the first instruction of a process whose class restarts, or that a
 * spawned process has taken its argument.  Restarted is the start of the app
 * again, whose wait was over at TICKS, with the slot and the generation of each
 * process that is live from it on, and stopped is the host's stop of the app.
 * WORD and SERIAL are the address of a reply target.  ANSWER is the bytes of the
 * message as the receiver's ring or the target has them; "full"
 * and the count of the bytes that found no room; closed; or too_large.  BYTES are
 * hexadecimal digits, a hyphen for none; a tick is a receive of a timer's message,
 * which stands for MISSED firings beyond the first, and a signal one of a
 * watch's; removed is a receive that found a canceled registration's place.
 * A spawn takes a slot whose cleanup it waits for, and spawned is its outcome: the
 * slot and generation of the process and the BYTES of its argument, or the refusal,
 * CLASS being the number of the class in the image.  Ended is a receive of a
 * monitor's message, and KIND the number of an end kind.
 * Said is a text with the BYTES that a host is shown of it, cut where it was
 * longer, whether the queue had room for it or not.
 * TICKS are the instant made, or when a timer that was registered is due.  W is the word a look-up writes before the
 * address, 1 when a process was found.
 * The runner that counts then says of each instruction how often it was started
 * (counted_interp.h).  The last line is "quiet" when no process can act again,
 * or "cut" when the runs reached the most fuel that a program may take.  Exits as
 * engine_start.h states, 0 for both of these.
 */

#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef SMLM_RUNNER_COUNTS
#include "counted_interp.h"
#endif
#include "engine.h"
#include "engine_start.h"
#include "runner_bluetooth.h"
#include "runner_devices.h"
#include "runner_microphone.h"
#include "runner_motion.h"
#include "runner_radio.h"
#include "runner_sound.h"
#include "runner_store.h"
#include "smlmicro.h"
#include "section_file.h"

/* The fuel after which a program counts as one that does not end. */
#define	FUEL_BOUND	150000000u

/* When the host stops the app; SMLM_NEVER once it has, or where it does not. */
static uint64_t	stop_at = SMLM_NEVER;

/* The runs from one take of what the app said to the next; 0 for no take. */
static uint64_t	takes;

/* A reading of the clock, up to which a loudspeaker has played and the air was heard. */
static void
print_reading(uint64_t now)
{
	static uint64_t last;

	if (now != last)
		printf("clock %" PRIu64 "\n", now);
	last = now;
	runner_microphone_until(now);
	runner_radio_until(now);
	runner_sound_until(now);
}

/* The one app of the engine. */
static const smlm_app_id_t	the_app = { .number = 1 };

/* Takes all that the app's text queue holds, if it has one. */
static void
take_texts(smlm_engine_t *e)
{
	smlm_text_item_t item;

	while (smlm_text_next(e, the_app, &item) &&
	    item.kind != SMLM_TEXT_NOTHING)
		if (!smlm_text_release(e, the_app,
		    item.kind == SMLM_TEXT_RECORD ? item.number + 1 : item.said))
			abort();
}

static int
run(const section_file_t *file, uint32_t fuel, uint32_t options,
    runner_clock_t *clock)
{
	started_engine_t started;
	uint64_t spent = 0, runs = 0;
	smlm_result_t r;
	bool more;
	int status;

	clock->read = print_reading;
	status = engine_start(file, options, clock, &started);
	if (status != 0)
		return (status);
	do {
		if (clock->now >= stop_at) {
			stop_at = SMLM_NEVER;
			puts("stopped");
			if (smlm_stop(started.engine, the_app) != SMLM_OK)
				abort();
		}
		runner_store_turn(clock->now);
		more = engine_run_on(started.engine, clock, fuel, &r) ||
		    runner_phone_writes();
		spent += r.spent;
		if (takes != 0 && ++runs % takes == 0)
			take_texts(started.engine);
	} while (more && spent < FUEL_BOUND);
	if (!runner_store_close()) {
		fputs("app_runner: STORE cannot be written\n", stderr);
		return (RUNNER_FAILED);
	}
	free(started.memory);
	/* A grant below the cost of a step runs nothing. */
	if (r.spent == 0 && r.reason == SMLM_RUN_GRANT) {
		puts("a step costs more than FUEL");
		return (RUNNER_FAILED);
	}
#ifdef SMLM_RUNNER_COUNTS
	print_starts();
#endif
	puts(more ? "cut" : "quiet");
	return (0);
}

/* The number that text is; ends the runner where it is none of 64 bits. */
static uint64_t
number_of(const char *name, const char *text)
{
	char *end;
	uint64_t number;

	errno = 0;
	number = strtoull(text, &end, 10);
	if (*text < '0' || *text > '9' || *end != '\0' || errno != 0) {
		fprintf(stderr, "app_runner: %s is no number\n", name);
		exit(RUNNER_FAILED);
	}
	return (number);
}

int
main(int argc, char *argv[])
{
	if (argc > 11) {
		fputs("usage: app_runner IMAGE FUEL OPTIONS"
		    " [PACE [STOP [TAKES [HANDS [TILTS [STORE [PHONE]]]]]]]\n",
		    stderr);
		return (RUNNER_FAILED);
	}
	if (argc > 7 && *argv[7] != '\0' && !runner_hands(argv[7])) {
		fputs("app_runner: HANDS are not of their form\n", stderr);
		return (RUNNER_FAILED);
	}
	if (argc > 8 && *argv[8] != '\0' && !runner_motion_tilts(argv[8])) {
		fputs("app_runner: TILTS are not of their form\n", stderr);
		return (RUNNER_FAILED);
	}
	if (argc > 9 && !runner_store_open(argv[9])) {
		fputs("app_runner: STORE is no range that a runner wrote\n", stderr);
		return (RUNNER_FAILED);
	}
	if (argc > 10 && *argv[10] != '\0' && !runner_phone(argv[10])) {
		fputs("app_runner: PHONE is not of its form\n", stderr);
		return (RUNNER_FAILED);
	}
	if (argc > 6)
		takes = number_of("TAKES", argv[6]);
	if (argc > 5 && strcmp(argv[5], "-") != 0)
		stop_at = number_of("STOP", argv[5]);
	return (engine_runner_main("app_runner", argc > 5 ? 5 : argc, argv,
	    run));
}
