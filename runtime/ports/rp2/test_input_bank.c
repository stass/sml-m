/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a signal at an input pin costs and tells, over a model of the GPIO bank: one
 * interrupt at most for each read, also of pulses that are over before the handler
 * looks, and never a level that a program waits for and is not told of.
 *
 * The model's core keeps an interrupt that came while it was masked, as the
 * processor's does when the bank asks for it no more.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "board.h"
#include "input.h"
#include "input_model.h"
#include "rp2.h"

#define	CHECK(holds)	check(holds, #holds, __LINE__)

/* Two pins of one register, and one of another. */
enum { PIN = 9, NEIGHBOR = 14, FAR = 25 };

/* The pulses of a noisy wire, and the most entries before a test gives up. */
enum { PULSES = 50, TOO_MANY = 1000 };

static bool high[SMLM_CHIP_PADS];
static uint32_t latched[SMLM_RP2_INPUT_REGISTERS];
static uint32_t enabled[SMLM_RP2_INPUT_REGISTERS];
static bool listening, masked, pending, handling;
static uint32_t entries;

/* A change of the wire at one of the model's calls that a read makes. */
static uint32_t calls_left;
static void (*meanwhile)(void);

/* A change of the wires once the handler has found a pin. */
static void (*behind_the_look)(void);

static bool rung;

static void
check(bool holds, const char *what, int line)
{
	if (holds)
		return;
	fprintf(stderr, "test_input_bank.c:%d: %s (entries: %u)\n", line, what,
	    (unsigned)entries);
	exit(1);
}

/* ---- the model ---- */

static uint32_t
events_of(uint32_t number)
{
	uint32_t events = latched[number];

	for (uint32_t i = 0; i < INPUT_BLOCK_PINS; i++) {
		const uint32_t pin = number * INPUT_BLOCK_PINS + i;

		if (pin < SMLM_CHIP_PADS)
			events |= (high[pin] ? INPUT_BLOCK_HIGH :
			    INPUT_BLOCK_LOW) << i * INPUT_BLOCK_BITS;
	}
	return (events);
}

static bool
bank_interrupts(void)
{
	for (uint32_t i = 0; i < SMLM_RP2_INPUT_REGISTERS; i++)
		if ((events_of(i) & enabled[i]) != 0)
			return (listening);
	return (false);
}

/* Runs the handler as often as the core would by now. */
static void
interrupt(void)
{
	if (handling)
		return;
	pending |= bank_interrupts();
	while (pending && !masked) {
		pending = false;
		handling = true;
		smlm_rp2_input_irq();
		handling = false;
		CHECK(++entries < TOO_MANY);
		pending = bank_interrupts();
	}
}

static void
call(void)
{
	if (!handling && calls_left != 0 && --calls_left == 0)
		meanwhile();
}

void
input_block_give_pad(uint32_t pin, bool up, bool down)
{
	(void)pin;
	(void)up;
	(void)down;
}

void
input_block_listen(void)
{
	listening = true;
}

bool
input_block_level(uint32_t pin)
{
	call();
	return (high[pin]);
}

void
input_block_clear_edges(uint32_t pin)
{
	call();
	latched[pin / INPUT_BLOCK_PINS] &= ~((INPUT_BLOCK_FALL |
	    INPUT_BLOCK_RISE) << pin % INPUT_BLOCK_PINS * INPUT_BLOCK_BITS);
}

void
input_block_ask(uint32_t pin, uint32_t events)
{
	call();
	enabled[pin / INPUT_BLOCK_PINS] |= events <<
	    pin % INPUT_BLOCK_PINS * INPUT_BLOCK_BITS;
	interrupt();
}

void
input_block_withdraw(uint32_t number, uint32_t bits)
{
	call();
	enabled[number] &= ~bits;
}

uint32_t
input_block_found(uint32_t number)
{
	const uint32_t found = events_of(number) & enabled[number];
	void (*const change)(void) = behind_the_look;

	if (found != 0 && change != NULL) {
		behind_the_look = NULL;
		change();
	}
	return (found);
}

void
smlm_rp2_doorbell_ring(void)
{
	rung = true;
}

/* ---- what is wired to a pin, and a program that reads it ---- */

static void
wire(uint32_t pin, bool level)
{
	if (high[pin] != level)
		latched[pin / INPUT_BLOCK_PINS] |= (level ? INPUT_BLOCK_RISE :
		    INPUT_BLOCK_FALL) << pin % INPUT_BLOCK_PINS * INPUT_BLOCK_BITS;
	high[pin] = level;
	interrupt();
}

/* A pulse that is over before the handler looks. */
static void
short_pulse(uint32_t pin)
{
	const bool before = high[pin];

	masked = true;
	wire(pin, !before);
	wire(pin, before);
	masked = false;
	interrupt();
}

static bool
read_pin(uint32_t pin)
{
	return (smlm_input_calls[SMLM_KINDS_OPERATION_Pin_input_read](
	    &smlm_input_ready[pin], 0, 0, 0) != 0);
}

/* Whether the pin's watch is signaled, and its host woken, since the last look. */
static bool
told(uint32_t pin)
{
	const bool signaled = smlm_input_ready[pin].signaled != 0;

	CHECK(!signaled || rung);
	smlm_input_ready[pin].signaled = 0;
	return (signaled);
}

/* An input whose wire is low, with no interrupt counted. */
static void
begin(uint32_t pin)
{
	const int64_t parameters[] = { SMLM_KINDS_WORD_Pin_input_pull_none };

	smlm_input_reset(&smlm_input_ready[pin],
	    SMLM_KINDS_END_Pin_input_release);
	wire(pin, false);
	smlm_input_configure(&smlm_input_ready[pin], NULL, NULL, parameters,
	    NULL, SMLM_KINDS_END_Pin_input_release);
	(void)told(pin);
	entries = 0;
	rung = false;
}

/* ---- the tests ---- */

/* Pulses that no handler sees cost one interrupt for a read, and none before one. */
static void
test_pulses(void)
{
	begin(PIN);
	for (uint32_t i = 0; i < PULSES; i++)
		short_pulse(PIN);
	CHECK(entries == 0 && !told(PIN));
	for (uint32_t read = 1; read <= 3; read++) {
		CHECK(!read_pin(PIN));
		CHECK(!told(PIN));
		for (uint32_t i = 0; i < PULSES; i++)
			short_pulse(PIN);
		CHECK(entries == read);
		CHECK(told(PIN));
	}
	CHECK(!read_pin(PIN));
	smlm_input_reset(&smlm_input_ready[PIN],
	    SMLM_KINDS_END_Pin_input_release);
	short_pulse(PIN);
	CHECK(entries == 3 && !told(PIN));
}

/* A button is told of, pressed and let go, whatever its contact did before. */
static void
test_press(void)
{
	begin(PIN);
	for (uint32_t i = 0; i < 4; i++) {
		const bool level = i % 2 == 0;

		CHECK(read_pin(PIN) != level);
		CHECK(!told(PIN));
		wire(PIN, level);
		CHECK(told(PIN));
		CHECK(read_pin(PIN) == level);
		short_pulse(PIN);
		CHECK(told(PIN));
	}
	CHECK(entries == 8);
}

/* A wire is another pin's business in no way. */
static void
test_neighbors(void)
{
	const uint32_t others[] = { NEIGHBOR, FAR };

	begin(NEIGHBOR);
	begin(FAR);
	begin(PIN);
	CHECK(!read_pin(NEIGHBOR) && !read_pin(FAR) && !read_pin(PIN));
	for (uint32_t i = 0; i < PULSES; i++)
		short_pulse(PIN);
	CHECK(entries == 1 && told(PIN));
	for (uint32_t i = 0; i < 2; i++) {
		CHECK(!told(others[i]));
		wire(others[i], true);
		CHECK(told(others[i]) && !told(PIN));
	}
	CHECK(entries == 3);
}

static void
neighbor_rises(void)
{
	wire(NEIGHBOR, true);
}

/* A pin of the same register that rises within the handler is told of as well. */
static void
test_change_within_the_handler(void)
{
	begin(NEIGHBOR);
	begin(PIN);
	CHECK(!read_pin(NEIGHBOR) && !read_pin(PIN));
	behind_the_look = neighbor_rises;
	wire(PIN, true);
	CHECK(told(PIN) && told(NEIGHBOR));
	CHECK(entries == 2);
}

static void
rises(void)
{
	wire(PIN, true);
}

static void
falls(void)
{
	wire(PIN, false);
}

static void
pulses(void)
{
	short_pulse(PIN);
}

/* Whether the read makes that many calls, with a change of the wire at the last. */
static bool
read_with(uint32_t calls, void (*change)(void), bool *answer)
{
	calls_left = calls;
	meanwhile = change;
	*answer = read_pin(PIN);
	if (calls_left != 0) {
		calls_left = 0;
		return (false);
	}
	return (true);
}

/*
 * A change at any moment of a read is in its answer or told of behind it, once and
 * no more before the next read; and a pulse there leaves the next change to be told
 * of.
 */
static void
test_change_within_a_read(void)
{
	bool answer, signaled;

	for (uint32_t before = 0; before < 2; before++) {
		uint32_t calls = 1;

		for (;; calls++) {
			begin(PIN);
			wire(PIN, before != 0);
			if (!read_with(calls, before != 0 ? falls : rises,
			    &answer))
				break;
			signaled = told(PIN);
			CHECK(answer == high[PIN] || signaled);
			CHECK(entries <= 1);
			if (signaled) {
				const uint32_t so_far = entries;

				short_pulse(PIN);
				CHECK(!told(PIN) && entries == so_far);
			}

			begin(PIN);
			wire(PIN, before != 0);
			(void)read_with(calls, pulses, &answer);
			CHECK(answer == (before != 0));
			CHECK(entries <= 1);
			wire(PIN, before == 0);
			CHECK(told(PIN));
			CHECK(entries <= 1);
		}
		CHECK(calls > 3);
	}
}

int
main(void)
{
	test_pulses();
	test_press();
	test_neighbors();
	test_change_within_the_handler();
	test_change_within_a_read();
	return (0);
}
