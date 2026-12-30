/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The Bangle.js 2's ready-made firmware on a host: its loop, its loader, its radio
 * driver with the glue, its slot in RAM and its feeder, over the chip's registers, a
 * fake of Zephyr's Bluetooth host, a hand on the button and a computer that links to
 * the watch.
 *
 * Every start is a process of its own, as a start of the chip has memory of its own.
 * What outlives one is in the world that the processes share: the mark and the slot.
 * What the hand and the computer do is a script that has its turn whenever the engine's
 * thread waits, and ends the start once it has what it came for.
 *
 *   test_watch [BLINK NOTHING ARENA_BYTES]
 *
 * With the images of two programs, one that blinks for good and one that ends at once,
 * what runs is seen too.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "app_image.h"
#include "banglejs2.h"
#include "board.h"
#include "console_identifier.h"
#include "fake_banglejs2.h"
#include "loader_line.h"
#include "radio_script.h"
#include "restart.h"
#include "sha256.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_ready.h"

enum {
	HZ = CONFIG_SYS_CLOCK_TICKS_PER_SEC,
	SLOT_BYTES = SMLM_SLOT_BANGLEJS2_ERASE_BYTES + SMLM_SLOT_BANGLEJS2_CAPACITY,
	UNIT = SMLM_SLOT_BANGLEJS2_ERASE_BYTES,
	MOST_ARENA_BYTES = 262144,
	LINE_BYTES = 256,
	/* The loads in which a piece grows to a whole line. */
	PIECE_LOADS = 4,
	/* Of the host's clock, for a start that never ends. */
	START_SECONDS = 15,
	/* A hold's begin and its three seconds' end are each seen at the next look. */
	LATEST_BUZZ_MS = 250 + 100,
	/* The console's characteristics in the table. */
	TO_HOST = 0,
	TO_BOARD = 1,
	/* How a start ends, after 1 for a check that failed. */
	RESTARTED = 10,
	BITTEN,			/* by the watchdog */
	SATISFIED,		/* the script */
};

/* The pads' bits. */
#define	BUTTON	(1u << SMLM_BANGLEJS2_BUTTON)
#define	MOTOR	(1u << SMLM_BANGLEJS2_MOTOR)

static struct {
	uint8_t		mark[SMLM_ZEPHYR_MARK_BYTES];
	uint8_t		slot[SLOT_BYTES];
	int64_t		ended_at;	/* in milliseconds of the last start */
	bool		fed_at_end;	/* in the very pass in which it ended */
	uint32_t	buzzes;
	uint32_t	runs;		/* of the motor, by the program */
	uint32_t	number;		/* of the last load start */
	/* What the last whole report of a program said. */
	bool		result;
	bool		none;
	bool		present;
	bool		damaged;
	bool		app;
	uint32_t	reports;
} *world;

static uint8_t blink[SMLM_SLOT_BANGLEJS2_CAPACITY];
static uint8_t nothing[SMLM_SLOT_BANGLEJS2_CAPACITY];
static uint32_t blink_bytes, nothing_bytes;
alignas(8) static uint8_t arena[MOST_ARENA_BYTES];
static size_t arena_bytes = 100000;
static bool has_programs;

/* ---- the script of a start ---------------------------------------------- */

/* Does its next step; false where it has none until script_at. */
static bool (*script)(void);
static int64_t script_at;

static int64_t
ms_now(void)
{
	return (ticks * 1000 / HZ);
}

[[noreturn]] static void
end_start(int how)
{
	memcpy(world->mark, smlm_zephyr_mark(), sizeof(world->mark));
	memcpy(world->slot, smlm_zephyr_slot().base, SLOT_BYTES);
	world->ended_at = ms_now();
	_exit(how);
}

/* ---- the chip ----------------------------------------------------------- */

static NRF_WDT_Type watchdog;
static NRF_GPIO_Type pads = { .IN = BUTTON };
static int64_t fed;
static bool motor_runs;

NRF_WDT_Type *
smlm_fake_watchdog(void)
{
	return (&watchdog);
}

NRF_GPIO_Type *
smlm_fake_pads(void)
{
	return (&pads);
}

uint32_t
__get_PRIMASK(void)
{
	return (0);
}

void
__set_PRIMASK(uint32_t masked)
{
	(void)masked;
}

void
__disable_irq(void)
{
}

void
__DSB(void)
{
}

/* What the firmware wrote into the registers since the last look. */
static void
look_at_registers(void)
{
	if (watchdog.RR[0] == WDT_RR_RR_Reload)
		fed = ticks;
	watchdog.RR[0] = 0;
	if ((pads.OUTSET & MOTOR) != 0) {
		CHECK(!motor_runs);
		world->buzzes++;
		motor_runs = true;
	}
	if ((pads.OUTCLR & MOTOR) != 0)
		motor_runs = false;
	pads.OUTSET = pads.OUTCLR = 0;
}

static int64_t
bites_at(void)
{
	return (fed + (int64_t)SMLM_BANGLEJS2_WATCHDOG_MS * HZ / 1000);
}

void
smlm_zephyr_reset_now(void)
{
	look_at_registers();
	world->fed_at_end = fed == ticks;
	end_start(RESTARTED);
}

static uint32_t drawn = 0x1234ABCD;

uint32_t
sys_rand32_get(void)
{
	return (drawn);
}

/* ---- the kernel --------------------------------------------------------- */

const uint32_t smlm_zephyr_tick_hz = HZ;
static uint64_t alarm_at = UINT64_MAX;

uint64_t
smlm_zephyr_now(void)
{
	return ((uint64_t)ticks);
}

uint32_t
smlm_zephyr_chance(void)
{
	return (SMLM_ZEPHYR_CHANCE_STATED);
}

void
smlm_zephyr_alarm(uint64_t at)
{
	alarm_at = at;
}

bool
smlm_zephyr_alarm_set(void)
{
	return (alarm_at != UINT64_MAX);
}

void
smlm_zephyr_doorbell_clear(void)
{
	rings = 0;
}

static void	hear_all(void);

void
smlm_zephyr_idle_until(uint64_t wake)
{
	int64_t until = wake > INT64_MAX ? INT64_MAX : (int64_t)wake;

	look_at_registers();
	zephyr.calls = 0;
	hear_all();
	if (rings > 0) {
		rings = 0;
		return;
	}
	if (script())
		return;
	until = until < script_at ? until : script_at;
	if (driver.sleeps && driver.wakes_at >= 0 && driver.wakes_at < until)
		until = driver.wakes_at;
	if (until >= bites_at()) {
		ticks = bites_at();
		end_start(BITTEN);
	}
	if (until > ticks)
		pass(until - ticks);
}

void
smlm_zephyr_wait_for_good(void)
{
	check(false, "the firmware's own failure", __LINE__);
	abort();
}

smlm_zephyr_range_t
smlm_zephyr_arena(void)
{
	return ((smlm_zephyr_range_t){ .base = arena, .bytes = arena_bytes });
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	if (pin == SMLM_BANGLEJS2_MOTOR && high)
		world->runs++;
}

smlm_image_t
smlm_zephyr_app_image(void)
{
	return ((smlm_image_t){ .bytes = blink, .size = blink_bytes });
}

/* ---- the computer's ear ------------------------------------------------- */

/* What it is to load, or nothing for a stop, and how it writes. */
static struct {
	const uint8_t	*image;
	uint32_t	size;
	uint32_t	piece;		/* the bytes of one write */
	bool		grows;		/* the piece, by a byte with each frame */
	uint32_t	leaves_after;	/* so many frames, or 0 */
	bool		leaves;		/* with the next frame's first half */
	bool		goes_on;	/* on the next link, with that frame */
} work;

static struct {
	bool		heard;		/* the loader's opening line */
	uint32_t	sent;		/* of the image */
	uint32_t	frames;
	uint32_t	refusals;
	bool		stays;		/* and says nothing more */
	uint8_t		reply[SMLM_SLOT_FRAME_LINE_BYTES + 1];
	size_t		reply_bytes;
	size_t		kept_bytes;	/* the reply, for the next link */
} computer;

static void
answer(smlm_loader_line_t line)
{
	line.number = world->number;
	computer.reply_bytes = smlm_loader_line_write(&line, computer.reply,
	    sizeof(computer.reply));
	CHECK(computer.reply_bytes != 0);
	computer.frames++;
}

static void
next_frame(void)
{
	const uint32_t left = work.size - computer.sent;
	const uint32_t count = left < SMLM_SLOT_DATA_BYTES ? left :
	    SMLM_SLOT_DATA_BYTES;

	if (count == 0) {
		answer((smlm_loader_line_t){ .kind = SMLM_SLOT_LOADER_LINE_END });
		return;
	}
	answer((smlm_loader_line_t){ .kind = SMLM_SLOT_LOADER_LINE_DATA,
	    .offset = computer.sent,
	    .bytes = { work.image + computer.sent, count } });
	computer.sent += count;
}

static void
begin(void)
{
	smlm_loader_line_t line = { .kind = SMLM_SLOT_LOADER_LINE_BEGIN,
	    .length = work.size };

	computer.sent = 0;
	if (work.image == NULL) {
		answer((smlm_loader_line_t){ .kind = SMLM_SLOT_LOADER_LINE_CLEAR });
		return;
	}
	smlm_sha256(work.image, work.size, line.digest);
	answer(line);
}

static void
hear_loader(const smlm_loader_line_t *line)
{
	if (line->kind == SMLM_SLOT_LOADER_LINE_OPENING) {
		/* It says the number, and that a hand brought it. */
		CHECK(line->brought_by == SMLM_SLOT_BROUGHT_BY_BUTTON);
		CHECK(line->number == world->number);
		if (computer.heard || computer.stays)
			return;
		computer.heard = true;
		if (computer.kept_bytes != 0)
			computer.reply_bytes = computer.kept_bytes;
		else
			begin();
		return;
	}
	CHECK(line->number == world->number);
	if (line->kind == SMLM_SLOT_LOADER_LINE_REFUSES) {
		CHECK(line->rule == SMLM_SLOT_REFUSAL_NO_BEGIN);
		computer.refusals++;
		begin();
		return;
	}
	CHECK(line->kind == SMLM_SLOT_LOADER_LINE_EXPECTS);
	CHECK(line->offset == computer.sent);
	next_frame();
}

/* A line of the board's, without its newline. */
static void
hear(char *text, size_t length)
{
	uint8_t copy[LINE_BYTES];
	smlm_loader_line_t line;
	const bool result = strncmp(text, "result ", 7) == 0;

	memcpy(copy, text, length);
	if (!result && smlm_loader_line_read(copy, length, SMLM_SLOT_SIDE_TO_HOST,
	    &line)) {
		hear_loader(&line);
		return;
	}
	if (result) {
		memcpy(copy, text, length);
		CHECK(smlm_loader_line_read(copy, length, SMLM_SLOT_SIDE_TO_HOST,
		    &line) && line.number == world->number);
	}
	if (result || strncmp(text, "smlmicro ", 9) == 0) {
		world->result = result;
		world->none = world->present = world->damaged = world->app = false;
	}
	world->none |= strcmp(text, "none") == 0;
	world->present |= strncmp(text, "present ", 8) == 0;
	world->damaged |= strcmp(text, "damaged") == 0;
	world->app |= strncmp(text, "app", 3) == 0;
	world->reports += strcmp(text, "end") == 0;
}

static void
hear_all(void)
{
	static char line[LINE_BYTES];
	static size_t length;
	static uint32_t phone;

	for (uint32_t i = 0; i < zephyr.told_count; i++) {
		CHECK(zephyr.told[i].characteristic == TO_HOST);
		/* What an ended link left of a line is not heard on the next. */
		if (zephyr.told[i].phone != phone)
			length = 0;
		phone = zephyr.told[i].phone;
		for (uint32_t at = 0; at < zephyr.told[i].count; at++) {
			CHECK(length < sizeof(line));
			line[length++] = (char)zephyr.told[i].bytes[at];
			if (line[length - 1] != '\n')
				continue;
			line[length - 1] = '\0';
			hear(line, length - 1);
			length = 0;
		}
	}
	zephyr.told_count = 0;
}

/* ---- starts and their scripts ------------------------------------------- */

/* One start of the board with a script, and how it ended. */
static int
start_board(bool (*of)(void))
{
	int status;
	const pid_t pid = fork();

	CHECK(pid >= 0);
	if (pid == 0) {
		(void)alarm(START_SECONDS);
		script = of;
		script_at = 0;
		pads.PIN_CNF[SMLM_BANGLEJS2_BUTTON] =
		    GPIO_PIN_CNF_PULL_Pullup << GPIO_PIN_CNF_PULL_Pos;
		memcpy(smlm_zephyr_mark(), world->mark, sizeof(world->mark));
		CHECK(smlm_zephyr_slot_write(0, world->slot, SLOT_BYTES));
		world->buzzes = world->runs = world->reports = 0;
		world->none = world->present = world->result = false;
		smlm_zephyr_main();
	}
	CHECK(waitpid(pid, &status, 0) == pid);
	CHECK(WIFEXITED(status));
	if (WEXITSTATUS(status) == 1)
		exit(1);
	return (WEXITSTATUS(status));
}

/* The hand: down and up at two times, in milliseconds. */
static struct {
	int64_t	down;
	int64_t	up;
	int64_t	until;		/* the script's end */
} hand;

static bool
is_due(int64_t ms)
{
	script_at = (ms * HZ + 999) / 1000;
	return (ticks >= script_at);
}

static bool
press_and_look(void)
{
	if (!is_due(hand.down))
		return (false);
	pads.IN &= ~BUTTON;
	if (!is_due(hand.up))
		return (false);
	pads.IN |= BUTTON;
	if (!is_due(hand.until))
		return (false);
	end_start(SATISFIED);
}

/* What the mark in the world says, as the next start reads it; it stays. */
static smlm_start_choice_t
choice_of_mark(void)
{
	uint8_t copy[SMLM_ZEPHYR_MARK_BYTES];
	const smlm_restart_t restart = { .mark = copy };

	memcpy(copy, world->mark, sizeof(copy));
	return (smlm_restart_choose(&restart,
	    (smlm_reset_record_t){ .software = true }));
}

static bool
is_marked(void)
{
	return (choice_of_mark().number != SMLM_SLOT_NO_NUMBER);
}

/* Holds the button from a second into a normal start; how that start ended. */
static int
hold(int64_t ms)
{
	hand.down = 1000;
	hand.up = 1000 + ms;
	hand.until = hand.up + 2000;
	return (start_board(press_and_look));
}

/*
 * The start ended for a hold, and the maker's loader has the whole period for its
 * pass.
 */
static bool
is_let_go(int end)
{
	return (end == RESTARTED && world->fed_at_end && is_marked());
}

static void
open_load_start(void)
{
	memset(world->mark, 0, sizeof(world->mark));
	CHECK(is_let_go(hold(SMLM_SLOT_HOLD_MS + LATEST_BUZZ_MS)));
	CHECK(choice_of_mark().mode == SMLM_SLOT_START_MODE_LOAD);
	world->number = choice_of_mark().number;
}

/* ---- the hold ----------------------------------------------------------- */

static void
test_hold(uint32_t variant)
{
	(void)variant;
	/* Below three seconds a press is the program's. */
	for (int64_t ms = 50; ms < SMLM_SLOT_HOLD_MS; ms += 250) {
		CHECK(hold(ms) == SATISFIED);
		CHECK(world->buzzes == 0 && !is_marked());
	}
	/* Let go behind the buzz, which comes a quarter of a second later at most. */
	CHECK(is_let_go(hold(SMLM_SLOT_HOLD_MS + LATEST_BUZZ_MS)));
	CHECK(world->buzzes == 1);
	CHECK(world->ended_at < 1000 + SMLM_SLOT_HOLD_MS + LATEST_BUZZ_MS + 100);
	CHECK(choice_of_mark().mode == SMLM_SLOT_START_MODE_LOAD);
	CHECK(choice_of_mark().number == drawn);
	/* Held on, the watchdog comes, and the start behind it is a normal one. */
	memset(world->mark, 0, sizeof(world->mark));
	CHECK(hold(20000) == BITTEN);
	CHECK(world->buzzes == 1 && !is_marked());
	CHECK(world->ended_at <= 1000 + SMLM_BANGLEJS2_WATCHDOG_MS);
	/* A number is never none. */
	drawn = SMLM_SLOT_NO_NUMBER;
	open_load_start();
	CHECK(world->number != SMLM_SLOT_NO_NUMBER);
}

/* Whenever the press comes, there is more than a second to let go behind the buzz. */
static void
test_time_to_let_go(uint32_t variant)
{
	const int64_t buzz = SMLM_SLOT_HOLD_MS + LATEST_BUZZ_MS;

	hand.down = 1000 + 17 * (int64_t)variant;
	for (int64_t later = 0; later <= 1200; later += 300) {
		memset(world->mark, 0, sizeof(world->mark));
		hand.up = hand.down + buzz + later;
		hand.until = 60000;
		CHECK(is_let_go(start_board(press_and_look)));
	}
}

/* ---- a load ------------------------------------------------------------- */

/* The rows that a phone finds of the console, and that no other takes bytes. */
static void
look_at_table(uint32_t characteristics)
{
	uint32_t found = 0, takers = 0;

	for (uint32_t i = 0; i < zephyr.row_count; i++) {
		const uint32_t kind = short_identifier(zephyr.rows[i]->uuid);

		found += kind == BT_UUID_GATT_CHRC_VAL;
		takers += (zephyr.rows[i]->perm & BT_GATT_PERM_WRITE) != 0 &&
		    kind != BT_UUID_GATT_CCC_VAL;
	}
	check(found == characteristics, "the characteristics of the table", __LINE__);
	check(takers == characteristics - 1, "a row that takes bytes", __LINE__);
}

static bool
is_identifier(const struct bt_uuid *uuid, smlm_bluetooth_console_identifier_t which)
{
	uint8_t bytes[SMLM_BLUETOOTH_IDENTIFIER_BYTES];
	const struct bt_uuid_128 *whole = (const void *)uuid;

	smlm_bluetooth_console_identifier(which, bytes);
	if (uuid->type != BT_UUID_TYPE_128)
		return (false);
	for (uint32_t i = 0; i < sizeof(bytes); i++)
		if (whole->val[i] != bytes[sizeof(bytes) - 1 - i])
			return (false);
	return (true);
}

/* The flags, and the console's service in a list that is whole. */
static bool
advertises_console(void)
{
	uint8_t bytes[SMLM_BLUETOOTH_IDENTIFIER_BYTES];
	const uint8_t *at = zephyr.air.advertisement.bytes;

	smlm_bluetooth_console_identifier(SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_SERVICE,
	    bytes);
	if (zephyr.air.advertisement.count != 21 || at[0] != 2 || at[1] != 1 ||
	    at[2] != 6 || at[3] != 17 || at[4] != 7)
		return (false);
	for (uint32_t i = 0; i < sizeof(bytes); i++)
		if (at[5 + i] != bytes[sizeof(bytes) - 1 - i])
			return (false);
	return (true);
}

static bool
link_up(void)
{
	if (phone_connected() != 0)
		return (false);
	CHECK(zephyr.advertises);
	phone_comes();
	phone_subscribes(TO_HOST, true);
	return (true);
}

/* Writes bytes in the pieces that the work says. */
static void
write_out(const uint8_t *bytes, size_t count)
{
	const struct bt_gatt_attr *row = row_of(TO_BOARD, 0);

	for (size_t at = 0; at < count; at += work.piece) {
		const size_t left = count - at;

		CHECK(phone_writes(row, bytes + at, (uint32_t)(left < work.piece ?
		    left : work.piece), 0, 0) == 0);
	}
	work.piece += work.grows;
}

/* The computer's side of a load start. */
static bool
load(void)
{
	size_t count = computer.reply_bytes;

	if (link_up()) {
		look_at_table(2);
		CHECK(is_identifier(row_of(TO_HOST, 0)->uuid,
		    SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_TO_HOST));
		CHECK(is_identifier(row_of(TO_BOARD, 0)->uuid,
		    SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_TO_BOARD));
		CHECK(advertises_console());
		return (true);
	}
	script_at = INT64_MAX;
	if (count == 0)
		return (false);
	computer.reply_bytes = 0;
	if (work.leaves_after != 0 && computer.frames == work.leaves_after) {
		/* It leaves, and another link begins. */
		work.leaves_after = 0;
		if (work.goes_on)
			computer.kept_bytes = count;
		else
			write_out(computer.reply, work.leaves ? count / 2 : count);
		phone_leaves();
		computer.heard = false;
		return (true);
	}
	write_out(computer.reply, count);
	return (true);
}

/* The computer at the start behind, which hears a report. */
static bool
listen(void)
{
	if (link_up()) {
		look_at_table(1);
		CHECK(!advertises_console());
		return (true);
	}
	if (!is_due(3000))
		return (false);
	CHECK(world->reports > 0);
	end_start(SATISFIED);
}

static void
end_load(void)
{
	CHECK(start_board(load) == RESTARTED);
	CHECK(world->buzzes == 2);
	CHECK(choice_of_mark().mode == SMLM_SLOT_START_MODE_NORMAL);
	CHECK(choice_of_mark().number == world->number);
}

static void
do_load(const uint8_t *image, uint32_t size, uint32_t piece)
{
	open_load_start();
	work.image = image;
	work.size = size;
	work.piece = piece;
	end_load();
	CHECK(memcmp(world->slot + UNIT, image, size) == 0);
}

/* Bytes that are no program: whole all the same, by their digest. */
static uint8_t scrap[SMLM_SLOT_BANGLEJS2_CAPACITY];

static void
fill_scrap(void)
{
	uint32_t next = 1;

	for (uint32_t i = 0; i < sizeof(scrap); i++) {
		next = next * 1103515245 + 12345;
		scrap[i] = (uint8_t)(next >> 16);
	}
}

/* A stand-in for a start that runs the firmware's own program, for two seconds. */
static bool
runs_its_own(void)
{
	CHECK(hold(0) == SATISFIED);
	return (!has_programs || world->runs >= 2);
}

static bool
nobody_comes(void)
{
	CHECK(!zephyr.advertises);
	if (!is_due(3000))
		return (false);
	end_start(SATISFIED);
}

/* The start behind a load, and those behind that one. */
static void
test_starts(uint32_t variant)
{
	(void)variant;
	do_load(has_programs ? nothing : scrap,
	    has_programs ? nothing_bytes : 1000, 20);
	CHECK(start_board(listen) == SATISFIED);
	/* The report is the slot's, also of a program that was refused. */
	CHECK(world->result && world->present && !world->none);
	CHECK(world->runs == 0 || has_programs);
	CHECK(!has_programs || world->app);
	CHECK(!is_marked());
	/* No console, and no radio that the program did not ask for. */
	CHECK(start_board(nobody_comes) == SATISFIED);
	CHECK(runs_its_own() && "a whole program without the mark");

	open_load_start();
	work.image = NULL;
	work.piece = 20;
	end_load();
	CHECK(start_board(listen) == SATISFIED);
	CHECK(world->result && world->none && !world->present);
	CHECK(runs_its_own());

	/* A program that is not whole is this start's all the same, and does not run. */
	do_load(scrap, 1000, 20);
	world->slot[UNIT] ^= 1;
	CHECK(start_board(listen) == SATISFIED);
	CHECK(world->present && world->damaged && world->runs == 0);
}

/* Pieces of every size, from a byte to more than a line of the most bytes has. */
static void
test_pieces(uint32_t variant)
{
	enum { FRAMES = SMLM_SLOT_BANGLEJS2_CAPACITY / SMLM_SLOT_DATA_BYTES };

	static_assert(FRAMES * PIECE_LOADS > SMLM_SLOT_FRAME_LINE_BYTES);
	work.grows = true;
	do_load(scrap, SMLM_SLOT_BANGLEJS2_CAPACITY, FRAMES * variant + 1);
}

static void
test_whole_slot(uint32_t variant)
{
	zephyr.packet = 247;
	do_load(scrap + variant, SMLM_SLOT_BANGLEJS2_CAPACITY - variant, 244);
	/* The deadline has no part in it. */
	CHECK(world->ended_at < SMLM_SLOT_LOAD_DEADLINE_MS / 2);
}

/* ---- a link that ends --------------------------------------------------- */

/* Behind each frame of a load, and in each. */
static void
test_link_ends(uint32_t variant)
{
	open_load_start();
	work.image = scrap;
	work.size = 1000;
	work.piece = 20;
	work.leaves_after = variant / 2 + 1;
	work.leaves = variant % 2 == 1;
	end_load();
	CHECK(memcmp(world->slot + UNIT, scrap, work.size) == 0);
}

/* The rest of a transfer from another link is refused, and the load begins anew. */
static bool
load_and_count(void)
{
	const bool did = load();

	if (computer.refusals == 1)
		end_start(SATISFIED);
	CHECK(computer.refusals == 0);
	return (did);
}

static void
test_other_link_goes_on(uint32_t variant)
{
	open_load_start();
	work.image = scrap;
	work.size = 1000;
	work.piece = 20;
	/* A begin was answered, then each frame of data; the next one is another link's. */
	work.leaves_after = 2 + variant;
	work.goes_on = true;
	check(start_board(load_and_count) == SATISFIED,
	    "a transfer that another link went on with", __LINE__);
	/* And with nobody there any more, the deadline ends the start. */
	CHECK(!is_marked());
}

/* ---- the deadline ------------------------------------------------------- */

/* Says something for good, each time something else. */
static bool
pester(void)
{
	static const char *const says[] = { "\n", "load 1 1\n", "\n\n\n",
	    "0123456789", "\xFF\x00\n" };
	static uint32_t next;

	if (link_up()) {
		computer.stays = true;
		return (true);
	}
	if (!is_due(500 * (int64_t)next))
		return (false);
	work.piece = 20;
	next++;
	if (next % 50 == 0)
		phone_leaves();
	else
		write_out((const uint8_t *)says[next % COUNT(says)], 2);
	return (true);
}

static bool
nobody(void)
{
	script_at = INT64_MAX;
	return (false);
}

/* A request and a hold open nothing in a load start; held on, it is the watchdog's. */
static bool
ask_and_hold(void)
{
	static bool asked;

	if (link_up()) {
		computer.stays = true;
		return (true);
	}
	work.piece = 20;
	if (!asked) {
		smlm_loader_line_t line = { .kind = SMLM_SLOT_LOADER_LINE_REQUEST };
		const uint32_t mine = world->number;

		asked = true;
		world->number = mine + 1;
		answer(line);
		world->number = mine;
		write_out(computer.reply, computer.reply_bytes);
		computer.reply_bytes = 0;
		return (true);
	}
	return (press_and_look());
}

static void
test_deadline(uint32_t variant)
{
	open_load_start();
	if (variant < 2) {
		CHECK(start_board(variant == 0 ? nobody : pester) == RESTARTED);
		CHECK(world->ended_at >= SMLM_SLOT_LOAD_DEADLINE_MS &&
		    world->ended_at < SMLM_SLOT_LOAD_DEADLINE_MS + 1500);
	} else {
		hand.down = 1000;
		hand.up = variant == 2 ? 4400 : 60000;
		hand.until = 8000;
		CHECK(start_board(ask_and_hold) == (variant == 2 ? SATISFIED :
		    BITTEN));
		CHECK(world->buzzes == 2);
	}
	CHECK(!is_marked());
}

/* ---- the cases ---------------------------------------------------------- */

static uint32_t
read_image(const char *path, uint8_t *image)
{
	FILE *file = fopen(path, "rb");
	size_t count;

	CHECK(file != NULL);
	count = fread(image, 1, SMLM_SLOT_BANGLEJS2_CAPACITY, file);
	CHECK(count != 0 && !ferror(file));
	(void)fclose(file);
	return ((uint32_t)count);
}

int
main(int argc, char *argv[])
{
	static const case_t cases[] = {
		{ "test_hold", test_hold, 1 },
		{ "test_time_to_let_go", test_time_to_let_go, 26 },
		{ "test_starts", test_starts, 1 },
		{ "test_pieces", test_pieces, PIECE_LOADS },
		{ "test_whole_slot", test_whole_slot, 2 },
		{ "test_link_ends", test_link_ends, 10 },
		{ "test_other_link_goes_on", test_other_link_goes_on, 3 },
		{ "test_deadline", test_deadline, 4 },
	};

	world = mmap(NULL, sizeof(*world), PROT_READ | PROT_WRITE,
	    MAP_SHARED | MAP_ANON, -1, 0);
	CHECK(world != MAP_FAILED);
	fill_scrap();
	if (argc == 4) {
		has_programs = true;
		blink_bytes = read_image(argv[1], blink);
		nothing_bytes = read_image(argv[2], nothing);
		arena_bytes = strtoul(argv[3], NULL, 10);
		CHECK(arena_bytes != 0 && arena_bytes <= sizeof(arena));
		argc = 1;
	} else {
		/* The firmware's own program is then one that is refused. */
		blink_bytes = 64;
	}
	return (run_cases(cases, COUNT(cases), argc, argv));
}
