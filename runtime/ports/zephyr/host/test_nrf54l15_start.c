/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The first code of a start of the nRF54L15 (glue/boards/nrf54l15_start.c) over a model
 * of the chip's record of reasons, its retained registers and its constant latency:
 * how many resets it adds behind each reset, and what the firmware then reads, among
 * it each failure of its own and none of a firmware that was here before.  And that it
 * ends where the registers do not take a value or the status never comes.
 */

#include <setjmp.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "fake_nrf54l15_start.h"
#include "nrf54l15_start.h"

enum {
	PIN = NRF_RESET_RESETREAS_RESETPIN_MASK,
	CTRLAPSOFT = NRF_RESET_RESETREAS_CTRLAPSOFT_MASK,
	SREQ = NRF_RESET_RESETREAS_SREQ_MASK,
	LOCKUP = NRF_RESET_RESETREAS_LOCKUP_MASK,
	DOG0 = NRF_RESET_RESETREAS_DOG0_MASK,
	DOG1 = NRF_RESET_RESETREAS_DOG1_MASK,
	FAILURE = NRF54L15_FAILURE,
	/* Every value of the record's 14 bits. */
	RECORDS = 1 << 14,
	/* Uses of the registers before the status says constant latency. */
	LATENCY_USES = 100,
	NEVER = 1 << 30,
	/* More uses than any start makes. */
	USES = 1 << 20,
	/* Values of the retained registers that are no mark, or half of one. */
	OTHER_VALUES = 4,
};

static struct {
	/* What a reset by software keeps. */
	uint32_t	reasons;
	uint32_t	retained[2];
	/* What it does not. */
	bool		asked;
	int		uses;
	NRF_POWER_Type	power;
	/* What the registers do. */
	bool		holds;
	int		latency_uses;
	/* What the start did. */
	int		resets;
	int		inits;
	bool		complete;
} chip;

static jmp_buf reset_vector;

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s (reasons %#x)\n", line, text, chip.reasons);
	exit(1);
}

/* ---- the chip ---- */

NRF_POWER_Type *
smlm_fake_power(void)
{
	check(chip.uses < USES, "a wait without an end", __LINE__);
	chip.uses++;
	chip.power.CONSTLATSTAT = chip.asked && chip.uses > chip.latency_uses;
	return (&chip.power);
}

void
nrf_power_task_trigger(NRF_POWER_Type *power, nrf_power_task_t task)
{
	(void)power;
	chip.asked = task == NRF_POWER_TASK_CONSTLAT;
	chip.uses = 0;
}

void
nrf_power_gpregret_set(NRF_POWER_Type *power, uint32_t n, uint32_t value)
{
	(void)power;
	CHECK(n < 2 && value <= UINT8_MAX);
	/* The mark stands only in constant latency, where the chip reports it. */
	CHECK(value == 0 || chip.power.CONSTLATSTAT != 0 ||
	    chip.latency_uses == NEVER);
	if (chip.holds)
		chip.retained[n] = value;
}

uint32_t
nrf_power_gpregret_get(NRF_POWER_Type const *power, uint32_t n)
{
	(void)power;
	CHECK(n < 2);
	return (chip.retained[n]);
}

uint32_t
nrf_reset_resetreas_get(NRF_RESET_Type const *reset)
{
	(void)reset;
	return (chip.reasons);
}

void
nrf_reset_resetreas_clear(NRF_RESET_Type *reset, uint32_t mask)
{
	(void)reset;
	chip.reasons &= ~mask;
}

void
NVIC_SystemReset(void)
{
	chip.complete = chip.power.CONSTLATSTAT != 0;
	chip.reasons |= SREQ;
	chip.resets++;
	check(chip.resets < 3, "resets without an end", __LINE__);
	longjmp(reset_vector, 1);
}

/* As the maker's: a reset by the pin is the only reason that stays. */
void
SystemInit(void)
{
	if ((chip.reasons & PIN) != 0)
		chip.reasons = PIN;
	chip.inits++;
}

/* A reset for these reasons, and the starts behind it until one goes on. */
static void
reset_for(uint32_t reasons)
{
	chip.reasons |= reasons;
	chip.resets = 0;
	(void)setjmp(reset_vector);
	chip.asked = false;
	chip.uses = 0;
	chip.power.CONSTLATSTAT = 0;
	chip.inits = 0;
	soc_reset_hook();
	CHECK(chip.inits == 1);
}

/* What the firmware reads, which it clears. */
static uint32_t
take_reasons(void)
{
	const uint32_t reasons = chip.reasons;

	chip.reasons = 0;
	return (reasons);
}

/* A chip that has just got its power, whose first start goes on at once. */
static void
power_on(void)
{
	chip.reasons = 0;
	chip.retained[0] = chip.retained[1] = 0;
	chip.holds = true;
	chip.latency_uses = LATENCY_USES;
	reset_for(0);
	CHECK(chip.resets == 0 && take_reasons() == 0);
}

/* ---- the cases ---- */

/*
 * Behind any record, one complete reset or none, and no trace of it but a reason.  A
 * failure stays in the record where it stood alone.
 */
static void
every_record(void)
{
	for (uint32_t record = 0; record < RECORDS; record++) {
		const bool partial = (record & (SREQ | CTRLAPSOFT | LOCKUP)) != 0;
		const bool own = (record & ~(uint32_t)FAILURE) == 0;
		const uint32_t left = own ? record : record & ~(uint32_t)FAILURE;
		const uint32_t added = left | (partial ? SREQ : 0);

		power_on();
		reset_for(record);
		CHECK(chip.resets == (partial ? 1 : 0));
		CHECK(!partial || chip.complete);
		CHECK(!chip.asked);
		CHECK(chip.retained[0] == 0 && chip.retained[1] == 0);
		CHECK(take_reasons() == ((record & PIN) != 0 ? PIN : added));
	}
}

/* Each of a life's resets has its own second one, the firmware's among them. */
static void
one_behind_each(void)
{
	power_on();
	for (int n = 0; n < 3; n++) {
		reset_for(SREQ);
		CHECK(chip.resets == 1 && take_reasons() == SREQ);
		reset_for(DOG1);
		CHECK(chip.resets == 0 && take_reasons() == DOG1);
		reset_for(LOCKUP);
		CHECK(chip.resets == 1 && take_reasons() == (LOCKUP | SREQ));
	}
}

/*
 * Another firmware failed here and cleared nothing.  Whoever then installs this one ends
 * with a reset of these, and the next failure is this one's own.
 */
static void
failure_of_another(void)
{
	static const uint32_t failures[] = { DOG0, DOG1, LOCKUP, DOG1 | LOCKUP };
	static const uint32_t installs[] = { SREQ, CTRLAPSOFT, PIN };

	for (size_t f = 0; f < sizeof(failures) / sizeof(failures[0]); f++) {
		for (size_t i = 0; i < sizeof(installs) / sizeof(installs[0]); i++) {
			power_on();
			chip.reasons = failures[f];
			reset_for(installs[i]);
			CHECK((take_reasons() & FAILURE) == 0);
			reset_for(failures[f]);
			CHECK((take_reasons() & FAILURE) == failures[f]);
		}
	}
}

/* A reset that comes between the mark and the start's own finds the mark. */
static void
mark_found(void)
{
	static const uint32_t resets[] = { SREQ, DOG1, PIN, LOCKUP };
	uint32_t mark[2];

	power_on();
	chip.reasons = SREQ;
	if (setjmp(reset_vector) == 0) {
		soc_reset_hook();
		check(false, "no reset", __LINE__);
	}
	mark[0] = chip.retained[0];
	mark[1] = chip.retained[1];
	CHECK(mark[0] != 0 && mark[1] != 0);
	for (size_t i = 0; i < sizeof(resets) / sizeof(resets[0]); i++) {
		chip.retained[0] = mark[0];
		chip.retained[1] = mark[1];
		reset_for(resets[i]);
		CHECK(chip.resets == 0);
		CHECK(chip.retained[0] == 0 && chip.retained[1] == 0);
		(void)take_reasons();
		reset_for(SREQ);
		CHECK(chip.resets == 1);
		(void)take_reasons();
	}
	/* What is not the whole mark is no mark, and is left as it is. */
	for (int i = 0; i < OTHER_VALUES; i++) {
		chip.retained[0] = i == 0 ? mark[0] : 0x57;
		chip.retained[1] = i == 1 ? mark[1] : i == 2 ? 0 : 0xff;
		reset_for(DOG1);
		CHECK(chip.resets == 0 && chip.retained[0] != 0);
		(void)take_reasons();
		reset_for(SREQ);
		CHECK(chip.resets == 1);
		(void)take_reasons();
	}
}

static void
registers_fail(void)
{
	/* Registers that keep nothing: the start goes on, and as a start does. */
	power_on();
	chip.holds = false;
	reset_for(SREQ);
	CHECK(chip.resets == 0 && !chip.asked && take_reasons() == SREQ);
	/* A status that never comes delays the reset, and no more. */
	power_on();
	chip.latency_uses = NEVER;
	reset_for(SREQ);
	CHECK(chip.resets == 1 && take_reasons() == SREQ);
}

int
main(void)
{
	one_behind_each();
	registers_fail();
	mark_found();
	failure_of_another();
	every_record();
	return (0);
}
