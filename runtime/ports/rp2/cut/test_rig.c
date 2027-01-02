/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The rig that cuts a Pico's power, played on a host: the firmwares of both boards as
 * they are, each on a thread of its own, over a supply that falls, a serial line and a
 * flash whose operations end half done as the supply goes.  Standard input and output
 * are the cutting board's USB console, so the computer's program runs over this one as
 * over the boards.
 *
 * One of the two threads runs at a time, and hands over to the other as it looks at the
 * hardware; each such look takes a step of the played time.  As the supply falls below
 * what the Pico needs, its thread leaves whatever it does for the start of its firmware,
 * and waits there for the supply.  As it comes back, the line to the cutting board reads
 * as a byte that nobody sent.
 *
 * With a number as its argument, one bit of that byte of the Pico's is the other.
 */

#include <poll.h>
#include <pthread.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "hardware/sync.h"

#include "flash.h"
#include "rp2.h"
#include "wire.h"

/* The two firmwares' code, each under a name of its own in this program. */
void	smlm_cut_pico_main(void);
void	smlm_cut_board_main(void);

enum {
	PICO,
	BOARD,

	STEP_US = 10,
	BYTE_US = 10,
	QUEUE = 32,			/* the bytes that a receiver keeps */

	/* The fall of the supply, and what it leaves alive. */
	FALL_MV_PER_MS = 600,
	FLASH_DIES_MV = 1500,
	PICO_DIES_MV = 1400,
	START_US = 2000,

	ERASE_US = 45000,
	PAGE_US = 400,
	FALSE_END_US = 100,		/* until a flash with no state reads as one that is ready */
};

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t handed = PTHREAD_COND_INITIALIZER;
static int running = BOARD;
static _Thread_local int me;

static uint64_t now = 1000;
static uint64_t cut_at;			/* 0 while the supply is on */
static uint64_t on_at;
static jmp_buf start;

typedef struct line {
	struct {
		uint64_t	at;
		uint8_t		byte;
	} bytes[1024];
	uint32_t	put, got;
	uint64_t	sent;		/* when the last byte is through */
	bool		is_given;	/* the sender's pad */
	bool		overrun;
} line_t;

/* The bytes on their way to each board. */
static line_t to[2];

/* The bytes that the Pico has sent, and the one that arrives damaged, or 0. */
static uint64_t sent_by_pico, damaged;

static uint8_t flash[PICO_FLASH_BYTES];
static uint32_t noise = 1;
/* The pages of a unit whose erase was cut read anew at each look. */
static bool loose[SMLM_RP2_FLASH_STORE_UNITS];

static uint32_t
chance(void)
{
	noise = noise * 1103515245u + 12345u;
	return (noise >> 16);
}

static uint32_t
supply_mv(void)
{
	uint64_t fallen;

	if (cut_at == 0)
		return (now - on_at < START_US / 2 ? 0 : 3300);
	fallen = (now - cut_at) * FALL_MV_PER_MS / 1000;
	return (fallen >= 3300 ? 0 : 3300 - (uint32_t)fallen);
}

/* Lets the other thread run up to its next look. */
static void
hand_over(void)
{
	pthread_mutex_lock(&lock);
	running = !me;
	pthread_cond_broadcast(&handed);
	while (running != me)
		pthread_cond_wait(&handed, &lock);
	pthread_mutex_unlock(&lock);
}

/* A look at the hardware: time goes on, and a Pico without supply ends here. */
static void
look(void)
{
	now += STEP_US;
	hand_over();
	if (me == PICO && supply_mv() < PICO_DIES_MV)
		longjmp(start, 1);
}

uint64_t
smlm_rp2_now_us(void)
{
	look();
	return (now);
}

void
smlm_rp2_feed(void)
{
	look();
}

/* The Pico's loader, from which nothing of this rig comes back. */
[[noreturn]] void
smlm_rp2_force_reset(void)
{
	for (;;)
		look();
}

uint32_t
save_and_disable_interrupts(void)
{
	return (0);
}

void
restore_interrupts(uint32_t)
{
}

/* The serial line. */

void
uart_block_begin(uint32_t, uint32_t)
{
	to[me].got = to[me].put;
}

void
uart_block_receive(uint32_t)
{
}

void
uart_block_transmit(uint32_t)
{
}

void
uart_block_pull_up(uint32_t)
{
}

void
uart_block_give(uint32_t pad)
{
	if (pad == CUT_SENDS)
		to[!me].is_given = true;
}

void
uart_block_let_go(uint32_t pad)
{
	if (pad == CUT_SENDS)
		to[!me].is_given = false;
}

bool
uart_block_arrived(uint32_t)
{
	line_t *const line = &to[me];

	look();
	/* What a full queue has no room for is lost, and the next byte says so. */
	while (line->put - line->got > QUEUE &&
	    line->bytes[(line->got + QUEUE) % 1024].at <= now) {
		line->got++;
		line->overrun = true;
	}
	return (line->got != line->put && line->bytes[line->got % 1024].at <= now);
}

uint32_t
uart_block_take(uint32_t)
{
	line_t *const line = &to[me];
	const uint32_t taken = line->bytes[line->got++ % 1024].byte |
	    (line->overrun ? UART_BLOCK_OVERRUN : 0);

	line->overrun = false;
	return (taken);
}

bool
uart_block_room(uint32_t)
{
	look();
	return (to[!me].sent < now + QUEUE * BYTE_US);
}

void
uart_block_send(uint32_t, uint8_t byte)
{
	line_t *const line = &to[!me];

	line->sent = (line->sent > now ? line->sent : now) + BYTE_US;
	if (!line->is_given || (me == BOARD && supply_mv() < PICO_DIES_MV))
		return;
	if (me == PICO && ++sent_by_pico == damaged)
		byte ^= 1;
	line->bytes[line->put % 1024].at = line->sent;
	line->bytes[line->put++ % 1024].byte = byte;
}

bool
uart_block_busy(uint32_t)
{
	look();
	return (to[!me].sent > now);
}

/* The flash. */

void
flash_block_fetch(flash_block_t *)
{
}

uint32_t
flash_block_now_us(void)
{
	return ((uint32_t)now);
}

void
flash_block_leave(const flash_block_t *)
{
}

/*
 * What of an operation of us is done, in 1024ths, once it has ended or the supply has
 * ended it.  The chip that asks then sees the flash as ready either way.
 */
static uint32_t
done_of(uint32_t us)
{
	const uint64_t began = now;

	while (now - began < us) {
		if (supply_mv() < FLASH_DIES_MV) {
			const uint64_t done = (now - began) * 1024 / us;

			for (uint32_t i = 0; i < FALSE_END_US / STEP_US; i++)
				now += STEP_US;
			return ((uint32_t)done);
		}
		now += STEP_US;
		hand_over();
	}
	return (1024);
}

void
flash_block_erase(const flash_block_t *, uint32_t offset, uint32_t bytes)
{
	const uint32_t done = done_of(ERASE_US);

	if (done == 0)
		return;
	loose[(offset - FLASH_BLOCK_STORE) / bytes] = done < 1024;
	for (uint32_t i = 0; i < bytes; i++)
		flash[offset + i] |= done == 1024 ? 0xff : (uint8_t)chance();
}

void
flash_block_write(const flash_block_t *, uint32_t offset, const uint8_t *from,
    uint32_t bytes)
{
	const uint32_t done = done_of(PAGE_US * bytes / SMLM_RP2_FLASH_PAGE_BYTES);

	for (uint32_t i = 0; i < bytes * done / 1024; i++)
		flash[offset + i] &= from[i];
}

void
flash_block_flush(const flash_block_t *)
{
}

void
flash_block_enter(const flash_block_t *)
{
}

const void *
flash_block_uncached(uint32_t offset)
{
	const uint32_t unit = (offset - FLASH_BLOCK_STORE) / 4096;

	look();
	if (loose[unit])
		flash[FLASH_BLOCK_STORE + unit * 4096 + chance() % 4096] =
		    (uint8_t)chance();
	return (flash + offset);
}

bool
flash_block_lasts(const void *)
{
	return (true);
}

bool
flash_block_is_read_by_dma(void)
{
	return (false);
}

const volatile void *
pico_block_past_cache(uint32_t offset)
{
	return (flash + offset);
}

bool
pico_block_had_power_on(void)
{
	return (true);
}

/* The cutting board's hands on the supply. */

void
board_block_begin(void)
{
	on_at = now;
}

void
board_block_cut(void)
{
	if (cut_at == 0)
		cut_at = now;
}

void
board_block_let_go(void)
{
	if (cut_at != 0)
		on_at = now;
	cut_at = 0;
}

uint32_t
board_block_supply_mv(void)
{
	look();
	return (supply_mv());
}

/* The console. */

uint32_t
smlm_rp2_console_opening(void)
{
	return (1);
}

void
smlm_rp2_console_init(void)
{
}

size_t
smlm_rp2_console_offer(uint32_t, const char *bytes, size_t length)
{
	const ssize_t taken = write(STDOUT_FILENO, bytes, length);

	if (taken < 0)
		exit(1);
	return ((size_t)taken);
}

bool
smlm_rp2_console_read(uint8_t frame[static SMLM_RUN_RUNNER_LINE_BYTES])
{
	static uint8_t held[SMLM_RUN_RUNNER_LINE_BYTES];
	static size_t have;
	static uint32_t idle;
	struct pollfd input = { .fd = STDIN_FILENO, .events = POLLIN };
	ssize_t taken;

	look();
	/* A rig that has waited long for the computer stops spending the host's time on it. */
	if (poll(&input, 1, ++idle > 20000 ? 1 : 0) <= 0)
		return (false);
	idle = 0;
	taken = read(STDIN_FILENO, held + have, sizeof(held) - have);
	if (taken <= 0)
		exit(0);
	have += (size_t)taken;
	if (have < sizeof(held))
		return (false);
	memcpy(frame, held, sizeof(held));
	have = 0;
	return (true);
}

static void *
pico(void *)
{
	me = PICO;
	pthread_mutex_lock(&lock);
	while (running != me)
		pthread_cond_wait(&handed, &lock);
	pthread_mutex_unlock(&lock);
	(void)setjmp(start);
	to[BOARD].is_given = false;
	while (supply_mv() < PICO_DIES_MV || now - on_at < START_US)
		hand_over();
	to[BOARD].bytes[to[BOARD].put % 1024].at = now;
	to[BOARD].bytes[to[BOARD].put++ % 1024].byte = 0;
	smlm_cut_pico_main();
	return (nullptr);
}

int
main(int argc, char **argv)
{
	pthread_t thread;

	if (argc > 1)
		damaged = strtoull(argv[1], nullptr, 10);
	me = BOARD;
	for (uint32_t i = 0; i < sizeof(flash); i++)
		flash[i] = (uint8_t)chance();
	if (pthread_create(&thread, nullptr, pico, nullptr) != 0)
		return (1);
	smlm_cut_board_main();
	return (0);
}
