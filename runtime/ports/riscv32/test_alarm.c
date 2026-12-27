/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The engine's alarm on this port.  A program runs to its end in runs that have
 * fuel for all of it and a deadline a millisecond away.  An alarm that fires finds
 * the interpreter in the middle of its steps and asks it to stop, and the run says
 * so.  Without one (the seed SMLM_VIRT_SEED_NO_ALARM, clock.c) the engine still
 * sees each deadline between two turns, and no run says that it was stopped.
 * The clock has to count the core's instructions, so that the interrupt comes
 * before the turn's end.
 */

#include "app_images.h"
#include "engine.h"
#include "port_test.h"

enum { HEAP_BYTES = 1 << 20 };

static const char name[] = "alarm";

/* The second program of the app test takes many deadlines' time. */
static const smlm_app_program_t *
long_program(void)
{
	return (&smlm_app_programs[1]);
}

/*
 * Runs until nothing is left to run, each run with a deadline of its own, and
 * counts the runs that were stopped.
 */
static bool
run_by_deadlines(smlm_engine_t *engine, uint32_t *stopped)
{
	smlm_result_t run;

	do {
		run = smlm_run(engine, UINT32_MAX,
		    smlm_port_test_now() + smlm_port_test_ms);
		if (run.reason == SMLM_RUN_STOP)
			++*stopped;
	} while (run.reason == SMLM_RUN_STOP ||
	    run.reason == SMLM_RUN_DEADLINE);
	return (run.reason == SMLM_RUN_IDLE ||
	    smlm_port_test_fail(name, "last reason", run.reason));
}

static bool
test_alarm(void)
{
	const smlm_app_program_t *program = long_program();
	const smlm_config_t config = { .apps = 1, .normal_bytes = HEAP_BYTES };
	const smlm_image_t image = { .bytes = program->image,
	    .size = program->bytes };
	smlm_engine_t *engine = smlm_port_test_engine(&config);
	uint32_t stopped = 0;
	smlm_err err;

	if (engine == NULL)
		return (false);
	err = smlm_load(engine, &image, NULL, NULL);
	if (err == SMLM_OK)
		err = smlm_start(engine);
	if (err != SMLM_OK)
		return (smlm_port_test_fail(name, "load and start", err));
	if (!run_by_deadlines(engine, &stopped))
		return (false);
	smlm_port_test_quiesce();
	return (stopped > 0 ||
	    smlm_port_test_fail(name, "stopped runs", stopped));
}

bool
smlm_port_test_run(void)
{
	return (smlm_port_test_report(name, test_alarm()));
}

/* No device interrupts. */
void
smlm_port_test_device_irq(void)
{
}
