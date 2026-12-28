/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a start makes of the record of a chip of the nRF52 series
 * (glue/boards/nrf52_start.h), over a model of that record and of the RAM behind each
 * reset: which failures hold a program back, and which are another firmware's.
 */

#include <string.h>

#include "nrf52_start.h"
#include "restart.h"
#include "unit.h"

enum {
	PIN = NRF_POWER_RESETREAS_RESETPIN_MASK,
	WATCHDOG = NRF_POWER_RESETREAS_DOG_MASK,
	SOFTWARE = NRF_POWER_RESETREAS_SREQ_MASK,
	LOCKUP = NRF_POWER_RESETREAS_LOCKUP_MASK,
	/* The end of the sleep that a pad ends. */
	WAKE = 1 << 16,
	NUMBER = 77,
	/* The bytes that RAM has behind a start by power are any; these are some. */
	FILLS = 256,
};

NRF_POWER_Type smlm_fake_nrf52_power;

static uint8_t mark[SMLM_SLOT_MARK_SIZE];

static void
stay(void *context)
{
	(void)context;
}

static const smlm_restart_t restart = { .mark = mark, .reset = stay };

static void
reset_for(uint32_t reason)
{
	smlm_fake_nrf52_power.RESETREAS |= reason;
}

static void
power_on(int fill)
{
	smlm_fake_nrf52_power.RESETREAS = 0;
	memset(mark, fill, sizeof(mark));
}

/* A start of this firmware's. */
static smlm_start_choice_t
start(void)
{
	const smlm_zephyr_start_t why = nrf52_start_of(nrf52_take_reasons());

	return (smlm_restart_choose(&restart, (smlm_reset_record_t){
	    .power = why.power, .pin = why.pin, .watchdog = why.watchdog,
	    .software = why.software, .other = why.other }));
}

static bool
runs(smlm_start_choice_t choice)
{
	return (choice.mode == SMLM_SLOT_START_MODE_NORMAL && choice.number == 0);
}

static bool
holds_back(smlm_start_choice_t choice)
{
	return (choice.mode == SMLM_SLOT_START_MODE_LOAD && choice.number == 0);
}

static void
test_power(smlm_unit_t *unit)
{
	for (int fill = 0; fill < FILLS; fill++) {
		power_on(fill);
		SMLM_CHECK(unit, runs(start()));
	}
}

/*
 * Every failure of this firmware's.  Its handler of a fault halts, which the watchdog
 * ends as it ends a hang.  RAM is any behind the watchdog's reset.
 */
static void
test_own_failure(smlm_unit_t *unit)
{
	power_on(0);
	(void)start();
	for (int fill = 0; fill < FILLS; fill++) {
		memset(mark, fill, sizeof(mark));
		reset_for(WATCHDOG);
		SMLM_CHECK(unit, holds_back(start()));
		reset_for(LOCKUP);
		SMLM_CHECK(unit, holds_back(start()));
		reset_for(SOFTWARE);
		SMLM_CHECK(unit, runs(start()));
	}
}

/*
 * Another firmware is installed over this one, whose watchdog may still run; it fails
 * and starts again, any number of times, and clears nothing; and this one is installed
 * again.  Each installation ends with a reset.
 */
static void
test_failure_of_another(smlm_unit_t *unit)
{
	static const uint32_t failures[] = { WATCHDOG, LOCKUP, WATCHDOG | LOCKUP };
	static const uint32_t installs[] = { SOFTWARE, PIN };

	for (size_t f = 0; f < sizeof(failures) / sizeof(failures[0]); f++) {
		for (size_t i = 0; i < sizeof(installs) / sizeof(installs[0]); i++) {
			power_on(0);
			(void)start();
			reset_for(installs[i]);
			reset_for(failures[f]);
			reset_for(installs[i]);
			SMLM_CHECK(unit, runs(start()));
			reset_for(SOFTWARE);
			SMLM_CHECK(unit, runs(start()));
			reset_for(failures[f]);
			SMLM_CHECK(unit, holds_back(start()));
		}
	}
}

/*
 * The record is given as it stands and once.  So a failure beside the reset of a loader
 * that installs a firmware is not that reset alone, by which a board clears its slot.
 */
static void
test_record(smlm_unit_t *unit)
{
	power_on(0);
	reset_for(WATCHDOG);
	reset_for(SOFTWARE);
	SMLM_CHECK_EQ(unit, nrf52_take_reasons(), WATCHDOG | SOFTWARE);
	SMLM_CHECK_EQ(unit, nrf52_take_reasons(), 0);
}

/* What is no failure keeps its place, with another's failure beside it or not. */
static void
test_other_reasons(smlm_unit_t *unit)
{
	for (uint32_t failure = 0; failure <= LOCKUP; failure += LOCKUP) {
		SMLM_CHECK(unit, nrf52_start_of(failure | WAKE).other);
		SMLM_CHECK(unit, nrf52_start_of(failure | PIN).pin);
		SMLM_CHECK(unit, nrf52_start_of(failure | SOFTWARE).software);
		SMLM_CHECK(unit, !nrf52_start_of(failure | SOFTWARE).power);
	}
}

/* A command's reset goes on as asked, also where another's failure stands beside it. */
static void
test_command(smlm_unit_t *unit)
{
	for (uint32_t before = 0; before <= LOCKUP; before += LOCKUP) {
		smlm_start_choice_t choice;

		power_on(0);
		reset_for(before);
		smlm_restart_with_mark(&restart, SMLM_SLOT_MARK_KIND_LOAD, NUMBER);
		reset_for(SOFTWARE);
		choice = start();
		SMLM_CHECK(unit, choice.mode == SMLM_SLOT_START_MODE_LOAD &&
		    choice.number == NUMBER);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_power),
	SMLM_UNIT_CASE(test_own_failure),
	SMLM_UNIT_CASE(test_failure_of_another),
	SMLM_UNIT_CASE(test_record),
	SMLM_UNIT_CASE(test_other_reasons),
	SMLM_UNIT_CASE(test_command),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
