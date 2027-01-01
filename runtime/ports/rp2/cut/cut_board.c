/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The firmware of the board that cuts a Pico's power (README.md), for a Pico 2.  It
 * holds the Pico's 3V3_EN low or lets it go, measures the Pico's 3.3 V, and carries the
 * serial line between the Pico and the computer, whose one USB port it is.
 *
 * The computer sends frames of CUT_FRAME_BYTES.  These are this board's own:
 *
 *   v         answers "cut board" with the firmware's build and the Pico's supply
 *   0         power off; answers once the supply has been at nothing for a while
 *   1         power on; answers once the supply is there
 *   c DDDDDD  the next frame is an operation for the Pico: power goes off DDDDDD
 *             microseconds, to the base 16, behind its mark that one is to come
 *   d NN      the next NN frames, to the base 16, are bytes for the Pico
 *
 * and every other frame goes to the Pico as it stands.  What the Pico says goes to the
 * computer as it stands.  This board's own lines begin with an asterisk.
 *
 * The line of a cut has its times in microseconds behind the mark of the lead, or "-" for
 * what did not come: the order to cut, the marks of the operation's beginning and end, and
 * the supply's passing of 2.7, 2.0, 1.0 and 0.1 V.
 */

#include <stdint.h>
#include <string.h>

#include "board_block.h"
#include "rp2.h"
#include "wire.h"

const uint64_t smlm_rp2_run_deadline_us = SMLM_RP2_RUN_DEADLINE_US;

enum {
	GONE_MV = 100,			/* at nothing: no memory keeps a state on it */
	GONE_US = 20000,
	THERE_MV = 3000,
	DEAD_MV = 1800,			/* below it the Pico says nothing that counts */
	PATIENCE_US = 5000000,

	LEVELS = 4,
};

static const uint32_t levels_mv[LEVELS] = { 2700, 2000, 1000, GONE_MV };

/* Nothing happened at this time. */
#define	NEVER	UINT64_MAX

/* What the Pico said and the computer has not taken yet. */
static uint8_t queue[8192];
static uint32_t put, got;

static bool lost;

static void
keep(uint8_t byte)
{
	if (put - got == sizeof(queue)) {
		lost = true;
		return;
	}
	queue[put++ % sizeof(queue)] = byte;
}

static void
hear(void)
{
	int32_t byte;

	while ((byte = cut_wire_take(&lost)) >= 0)
		keep((uint8_t)byte);
}

static void
forget_heard(void)
{
	while (cut_wire_take(&lost) >= 0)
		continue;
	lost = false;
}

/* Hands the computer what it takes now. */
static void
pass_on(void)
{
	const uint32_t from = got % sizeof(queue);
	uint32_t count = put - got;

	if (count > sizeof(queue) - from)
		count = sizeof(queue) - from;
	if (count > 64)
		count = 64;
	if (count > 0)
		got += (uint32_t)smlm_rp2_console_offer(
		    smlm_rp2_console_opening(), (const char *)&queue[from], count);
}

/* A line of this board's own, behind what the Pico said, which may have lost its end. */
static void
say(const char *from, const char *to)
{
	if (put != 0 && queue[(put - 1) % sizeof(queue)] != '\n')
		keep('\n');
	while (from < to)
		keep((uint8_t)*from++);
	keep('\n');
}

static char *
put_decimal(char *to, uint64_t value)
{
	char digits[20];
	uint32_t count = 0;

	do
		digits[count++] = (char)('0' + value % 10);
	while ((value /= 10) != 0);
	while (count > 0)
		*to++ = digits[--count];
	return (to);
}

static void
say_supply(const char *what, uint32_t mv)
{
	char line[64], *end;

	end = cut_put_text(line, what);
	end = put_decimal(end, mv);
	say(line, end);
}

/* Waits until the supply has been at nothing for GONE_US: false where it does not fall. */
static bool
wait_gone(void)
{
	const uint64_t from = smlm_rp2_now_us();
	uint64_t since = NEVER, now;

	while ((now = smlm_rp2_now_us()) - from < PATIENCE_US) {
		smlm_rp2_feed();
		pass_on();
		if (board_block_supply_mv() >= GONE_MV)
			since = NEVER;
		else if (since == NEVER)
			since = now;
		else if (now - since >= GONE_US)
			return (true);
	}
	return (false);
}

static void
power_off(void)
{
	bool gone;

	hear();
	board_block_cut();
	gone = wait_gone();
	/* What the line picks up from a board with no power is not the Pico's word. */
	forget_heard();
	say_supply(gone ? "* off " : "* stays ", board_block_supply_mv());
}

static void
power_on(void)
{
	const uint64_t from = smlm_rp2_now_us();

	forget_heard();
	board_block_let_go();
	while (board_block_supply_mv() < THERE_MV) {
		smlm_rp2_feed();
		if (smlm_rp2_now_us() - from >= PATIENCE_US) {
			say_supply("* no supply ", board_block_supply_mv());
			return;
		}
	}
	say_supply("* on ", board_block_supply_mv());
}

/* The times of a cut, each of the board's clock. */
typedef struct times {
	uint64_t	lead, order, begins, ended;
	uint64_t	passed[LEVELS];
} times_t;

static void
note(times_t *times, uint8_t byte)
{
	const uint64_t now = smlm_rp2_now_us();

	switch (byte) {
	case CUT_MARK_LEAD:
		times->lead = now;
		break;
	case CUT_MARK_BEGINS:
		times->begins = now;
		break;
	case CUT_MARK_ENDED:
		times->ended = now;
		break;
	default:
		keep(byte);
	}
}

static void
say_times(const times_t *times)
{
	const uint64_t all[] = { times->order, times->begins, times->ended,
	    times->passed[0], times->passed[1], times->passed[2],
	    times->passed[3] };
	char line[160], *end;

	end = cut_put_text(line, "* cut");
	for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); i++) {
		*end++ = ' ';
		if (all[i] == NEVER || times->lead == NEVER)
			*end++ = '-';
		else
			end = put_decimal(end, all[i] - times->lead);
	}
	say(line, end);
}

/* Cuts the power delay_us behind the mark of the lead, and measures how it falls. */
static void
cut_at(uint32_t delay_us)
{
	const uint64_t from = smlm_rp2_now_us();
	times_t times = { NEVER, NEVER, NEVER, NEVER,
	    { NEVER, NEVER, NEVER, NEVER } };
	uint32_t mv = BOARD_FULL_MV;

	while (times.passed[LEVELS - 1] == NEVER) {
		const uint64_t now = smlm_rp2_now_us();
		int32_t byte;

		smlm_rp2_feed();
		if (times.order == NEVER && times.lead != NEVER &&
		    now - times.lead >= delay_us) {
			board_block_cut();
			times.order = now;
		}
		while ((byte = cut_wire_take(&lost)) >= 0)
			if (mv >= DEAD_MV)
				note(&times, (uint8_t)byte);
		mv = board_block_supply_mv();
		for (uint32_t i = 0; times.order != NEVER && i < LEVELS; i++)
			if (times.passed[i] == NEVER && mv < levels_mv[i])
				times.passed[i] = now;
		if (now - from >= 2 * (uint64_t)PATIENCE_US)
			break;
	}
	say_times(&times);
	power_off();
}

/* Waits for the computer's next frame, and meanwhile carries what the Pico says. */
static void
take_frame(uint8_t frame[static CUT_FRAME_BYTES])
{
	static_assert(CUT_FRAME_BYTES == SMLM_RUN_RUNNER_LINE_BYTES,
	    "the console hands over frames of this length");

	while (!smlm_rp2_console_read(frame)) {
		smlm_rp2_feed();
		hear();
		pass_on();
		if (lost) {
			lost = false;
			say_supply("* bytes lost ", 0);
		}
	}
}

/* The sending pad is the line's only while it sends, so it feeds no board without power. */
static void
send_on(const uint8_t frame[static CUT_FRAME_BYTES])
{
	uart_block_give(CUT_SENDS);
	cut_wire_send(frame, CUT_FRAME_BYTES);
	while (uart_block_busy(CUT_UART))
		continue;
	uart_block_let_go(CUT_SENDS);
}

static void
obey(const uint8_t *frame)
{
	uint8_t next[CUT_FRAME_BYTES];
	char line[64], *end;
	uint32_t number;

	switch (frame[0]) {
	case 'v':
		end = cut_put_text(line, "* cut board ");
		end = cut_put_hex(end, SMLM_RP2_BUILD, 8);
		*end++ = ' ';
		end = put_decimal(end, board_block_supply_mv());
		say(line, end);
		break;
	case '0':
		power_off();
		break;
	case '1':
		power_on();
		break;
	case 'c':
		if (!cut_hex(frame + 2, 6, &number))
			break;
		take_frame(next);
		send_on(next);
		cut_at(number);
		break;
	case 'd':
		if (!cut_hex(frame + 2, 2, &number))
			break;
		for (uint32_t i = 0; i < number; i++) {
			take_frame(next);
			send_on(next);
		}
		break;
	default:
		send_on(frame);
	}
}

void
smlm_rp2_main(void)
{
	uint8_t frame[CUT_FRAME_BYTES];

	board_block_begin();
	cut_wire_begin();
	smlm_rp2_console_init();
	for (;;) {
		take_frame(frame);
		obey(frame);
	}
}
