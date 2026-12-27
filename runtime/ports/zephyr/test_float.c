/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The engine's floating point under Zephyr, while a handler interrupts the
 * engine thread and another thread takes the core from it again and again,
 * each of which writes all of the FPU's registers and its modes.
 *
 * First the engine thread's own registers and status, held through a stretch
 * that computes nothing: this shows that the FPU's state survives.  Then the
 * float vectors, pass after pass, whose real steps the final link gave the
 * library of Zephyr's toolchain or the chip's ROM, until enough of the
 * interruptions fell inside those routines, which compute in the core's
 * registers: this shows that they are right, and stay so when interrupted.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "float_steps.h"
#include "port_test.h"
#include "test_float_core.h"
#include "test_source.h"

enum {
	MOST_PASSES = 20000,
	/* Routines further apart have something else between them. */
	SPAN_BYTES = 4096,
};

static void
say_interruptions(const char *name, const smlm_zephyr_disturbed_t *seen)
{
	smlm_port_test_value(name, "interrupted", seen->handlers);
	smlm_port_test_value(name, "switched from", seen->threads);
}

static bool
test_registers_hold(void)
{
	const char *name = "registers_hold";
	uint32_t before[SMLM_ZEPHYR_FLOAT_REGISTERS_MOST];
	smlm_zephyr_float_held_t held;
	smlm_zephyr_disturbed_t seen;
	bool ok = true;

	for (uint32_t i = 0; i < SMLM_ZEPHYR_FLOAT_REGISTERS_MOST; i++)
		before[i] = 0x3f800001u + i * 0x00010101u;
	smlm_zephyr_disturb(NULL, 0);
	smlm_zephyr_float_hold(before, &held);
	seen = smlm_zephyr_disturb_off();
	say_interruptions(name, &seen);
	for (uint32_t i = 0; i < smlm_zephyr_float_registers; i++)
		if (held.after[i] != before[i])
			ok = smlm_port_test_fail(name, "changed, register", i);
	if (held.status != held.modes)
		ok = smlm_port_test_fail(name, "status", held.status);
	if (seen.handlers < 100 || seen.threads < 50)
		ok = smlm_port_test_fail(name, "too few came", seen.handlers);
	return (ok);
}

static bool
test_vectors_hold(void)
{
	const char *name = "vectors_hold";
	smlm_zephyr_disturbed_t seen = { 0 };
	smlm_zephyr_code_t ranges[SMLM_ZEPHYR_DISTURBED_CODE];
	size_t count = smlm_zephyr_float_routines(name, ranges);
	uint32_t passes = 0;
	bool ok = true;

	for (size_t i = 0; i < count; i++) {
		uint32_t span = (uint32_t)(ranges[i].to - ranges[i].from);

		smlm_port_test_value(name, "routines from",
		    (uint32_t)ranges[i].from);
		smlm_port_test_value(name, "routines to",
		    (uint32_t)ranges[i].to);
		if (span > SPAN_BYTES)
			return (smlm_port_test_fail(name, "routines apart",
			    span));
	}
	smlm_zephyr_disturb(ranges, count);
	while (ok && seen.inside < smlm_zephyr_float_inside &&
	    passes < MOST_PASSES) {
		ok = smlm_float_steps_pass();
		passes++;
		seen = smlm_zephyr_disturbed();
	}
	seen = smlm_zephyr_disturb_off();
	smlm_port_test_value(name, "vectors in a pass",
	    smlm_float_steps_vectors);
	smlm_port_test_value(name, "passes", passes);
	say_interruptions(name, &seen);
	smlm_port_test_value(name, "inside a routine", seen.inside);
	if (ok && seen.inside < smlm_zephyr_float_inside)
		return (smlm_port_test_fail(name, "too few came", seen.inside));
	return (ok);
}

bool
smlm_port_test_run(void)
{
	return (smlm_port_test_report("registers_hold",
	    test_registers_hold()) &&
	    smlm_port_test_report("vectors_hold", test_vectors_hold()));
}

/* No device interrupts. */
void
smlm_port_test_device_irq(void)
{
	(void)smlm_port_test_device_fired();
}
