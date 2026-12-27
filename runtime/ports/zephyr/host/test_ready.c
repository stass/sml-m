/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The ready-made firmware of each board on a host, over a stand-in for its glue: the
 * chip's flash, what a reset keeps and what it loses, a watchdog, and a console with a
 * computer at its other end.  The nRF52840's flash takes a write only where it was
 * erased, and the nRF54L15's any whole block.  Every start is a process of its own, as
 * a start of the chip has memory of its own; what outlives one is in the world that
 * the processes share.
 *
 * The Bangle.js 2's slot is RAM, SMLM_ZEPHYR_SLOT_IN_RAM: the hand on its button is the
 * test's, which stores the mark, and the firmware's own program is the blink example.
 *
 *   test_ready BLINK NOTHING LAMP ARENA_BYTES
 *
 * The images of the blink example and of a program that ends at once, both on the
 * board's first plain LED, and of one that a phone can see.
 */

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef SMLM_ZEPHYR_BLUETOOTH
#include "bluetooth_port.h"
#endif
#include "board.h"
#include "glue/chip_slot.h"
#include "input.h"
#include "loader_line.h"
#include "pins.h"
#include "pwm.h"
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
#include "app_image.h"
#include "restart.h"
#endif
#include "sha256.h"
#include "slot_header.h"
#include "slot_rules.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_port.h"
#include "smlm_zephyr_ready.h"

enum {
	UNIT = CHIP_SLOT(ERASE_BYTES),
	SLOT_BYTES = UNIT + CHIP_SLOT(CAPACITY),
	MOST_IMAGE_BYTES = 65536,
	MOST_ARENA_BYTES = 262144,
	LINE_BYTES = 256,
	TICK_HZ = 32768,
	/* A process of the firmware ends so, after 1 for a check that failed. */
	RESTARTED = 10,
	STARVED,
	UNPOWERED,
	SATISFIED,
};

#if defined(CONFIG_SOC_NRF52840) || defined(CONFIG_BOARD_BANGLEJS2)
#define	LED	SMLM_ZEPHYR_LD1
#elif defined(CONFIG_SOC_NRF52833)
#define	LED	(0 * 32 + 2)	/* P0 */
#else
#define	LED	(2 * 32 + 9)	/* LED0 */
#endif

typedef enum goal { LISTEN, LOAD, STOP } goal_t;

static struct {
	/* The board: what its next start finds. */
	uint8_t			slot[SLOT_BYTES];
	uint8_t			mark[SMLM_ZEPHYR_MARK_BYTES];
	smlm_zephyr_start_t	start;
	uint32_t		starts;
	uint32_t		operations;	/* on flash, of the command */
	uint32_t		cut_at;		/* the one that loses power, or 0 */
	uint32_t		erases;
	uint32_t		changes;	/* of LED's level, in this start */
	uint32_t		radio_starts;	/* in this start */
	/* The computer: its command, and what the last whole report said. */
	goal_t			goal;
	uint32_t		number;
	const uint8_t		*image;
	uint32_t		size;
	uint32_t		sent;
	bool			asked;
	bool			begs;		/* asks while it listens */
	bool			by_watchdog;	/* the load mode said so */
	bool			result;
	bool			silent;		/* the radio has not started */
	bool			radio_started;
	bool			advertises;
	bool			none;
	bool			foreign;
	bool			present;
	bool			damaged;
	bool			app;
	bool			no_device;	/* what a need asks for */
} *world;

static uint8_t blink[MOST_IMAGE_BYTES], nothing[MOST_IMAGE_BYTES];
static uint8_t lamp[MOST_IMAGE_BYTES];
static uint32_t blink_bytes, nothing_bytes, lamp_bytes;
alignas(8) static uint8_t arena[MOST_ARENA_BYTES];
static size_t arena_bytes;

const uint32_t smlm_zephyr_tick_hz = TICK_HZ;

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	_exit(1);
}

/* ---- the computer ------------------------------------------------------- */

static uint8_t reply[SMLM_SLOT_FRAME_LINE_BYTES + 1];
static size_t reply_bytes;

static void
answer(smlm_loader_line_t line)
{
	line.number = world->number;
	reply_bytes = smlm_loader_line_write(&line, reply, sizeof(reply));
	CHECK(reply_bytes != 0);
}

static void
ask(void)
{
	world->sent = 0;
	world->asked = true;
	answer((smlm_loader_line_t){ .kind = SMLM_SLOT_LOADER_LINE_REQUEST });
}

static void
next_frame(void)
{
	const uint32_t left = world->size - world->sent;
	const uint32_t count = left < SMLM_SLOT_DATA_BYTES ? left :
	    SMLM_SLOT_DATA_BYTES;

	if (count == 0) {
		answer((smlm_loader_line_t){ .kind = SMLM_SLOT_LOADER_LINE_END });
		return;
	}
	answer((smlm_loader_line_t){ .kind = SMLM_SLOT_LOADER_LINE_DATA,
	    .offset = world->sent,
	    .bytes = { world->image + world->sent, count } });
	world->sent += count;
}

static void
hear_loader(const smlm_loader_line_t *line)
{
	smlm_loader_line_t begin = { .kind = SMLM_SLOT_LOADER_LINE_BEGIN,
	    .length = world->size };

	if (line->kind == SMLM_SLOT_LOADER_LINE_OPENING &&
	    line->number != world->number) {
		CHECK(line->brought_by == SMLM_SLOT_BROUGHT_BY_WATCHDOG);
		world->by_watchdog = true;
		if (world->goal == LISTEN)
			_exit(SATISFIED);
		if (!world->asked)
			ask();
		return;
	}
	CHECK(line->number == world->number);
	if (line->kind != SMLM_SLOT_LOADER_LINE_OPENING) {
		CHECK(line->kind == SMLM_SLOT_LOADER_LINE_EXPECTS);
		CHECK(line->offset == world->sent);
		next_frame();
	} else if (world->goal == STOP) {
		answer((smlm_loader_line_t){
		    .kind = SMLM_SLOT_LOADER_LINE_CLEAR });
	} else {
		smlm_sha256(world->image, world->size, begin.digest);
		answer(begin);
	}
}

/* A line of the firmware's, without its newline. */
static void
hear(char *text, size_t length)
{
	uint8_t copy[LINE_BYTES];
	smlm_loader_line_t line;
	const bool result = strncmp(text, "result ", 7) == 0;

	memcpy(copy, text, length);
	if (!result && smlm_loader_line_read(copy, length,
	    SMLM_SLOT_SIDE_TO_HOST, &line)) {
		hear_loader(&line);
		return;
	}
	if (result || strncmp(text, "smlmicro ", 9) == 0) {
		world->result = result;
		world->none = world->foreign = world->present = false;
		world->damaged = world->app = world->silent = false;
		world->radio_started = world->advertises = false;
		world->no_device = false;
	}
	world->none |= strcmp(text, "none") == 0;
	world->foreign |= strcmp(text, "foreign") == 0;
	world->present |= strncmp(text, "present ", 8) == 0;
	world->damaged |= strcmp(text, "damaged") == 0;
	world->app |= strncmp(text, "app", 3) == 0;
	world->silent |= strcmp(text, "silent") == 0;
	world->no_device |= strstr(text, SMLM_SLOT_RULE_NO_SUCH_DEVICE) != NULL;
	world->radio_started |= strcmp(text, "started abcd 00000000") == 0;
	world->advertises |= strcmp(text, "advertises") == 0;
	if (strcmp(text, "end") == 0 && world->begs && !world->asked)
		ask();
	if (strcmp(text, "end") != 0 || world->goal == LISTEN)
		return;
	if (world->result)
		_exit(SATISFIED);
	if (!world->asked)
		ask();
}

/* ---- the glue ----------------------------------------------------------- */

static uint64_t now = 5, alarm_at = UINT64_MAX, fed;
static bool rung, usb_up;
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
static bool fed_in_pass;
#endif
static uint32_t opening;

uint64_t
smlm_zephyr_now(void)
{
	return (now);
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
smlm_zephyr_doorbell_ring(void)
{
	rung = true;
}

void
smlm_zephyr_doorbell_clear(void)
{
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	fed_in_pass = false;
#endif
	rung = false;
}

/*
 * While the engine thread waits, the console is opened a second after the start,
 * the computer's line arrives, and otherwise the time comes.
 */
void
smlm_zephyr_idle_until(uint64_t wake)
{
	const size_t count = reply_bytes;

	CHECK(wake < fed + (uint64_t)SMLM_ZEPHYR_WATCHDOG_MS * TICK_HZ / 1000);
	check(now < 600 * TICK_HZ, "a command without an end", __LINE__);
	if (usb_up && opening == 0 && now > TICK_HZ) {
		opening = 1;
		return;
	}
	if (count != 0) {
		reply_bytes = 0;
		now += 10;
		smlm_zephyr_usb_received(reply, count);
		return;
	}
	if (!rung && wake > now)
		now = wake;
	rung = false;
	if (world->goal == LISTEN && now > 4 * TICK_HZ)
		_exit(SATISFIED);
}

void
smlm_zephyr_wait_for_good(void)
{
	world->start = (smlm_zephyr_start_t){ .watchdog = true };
	_exit(STARVED);
}

smlm_zephyr_range_t
smlm_zephyr_arena(void)
{
	return ((smlm_zephyr_range_t){ .base = arena, .bytes = arena_bytes });
}

smlm_zephyr_start_t
smlm_zephyr_board_start(void)
{
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	return ((smlm_zephyr_start_t){ .software = true });
#else
	return (world->start);
#endif
}

void
smlm_zephyr_restart(void)
{
	world->start = (smlm_zephyr_start_t){ .software = true };
#ifdef SMLM_ZEPHYR_SEED_NO_WORD
	/* Seeded fault: a reset of the firmware's own that leaves no word. */
	world->start.installed = true;
#endif
	_exit(RESTARTED);
}

uint8_t *
smlm_zephyr_mark(void)
{
	return (world->mark);
}

smlm_zephyr_slot_t
smlm_zephyr_slot(void)
{
	return ((smlm_zephyr_slot_t){ .base = world->slot, .unit_bytes = UNIT,
	    .block_bytes = CHIP_SLOT(WRITE_BYTES),
	    .capacity = CHIP_SLOT(CAPACITY), .erase_first = CHIP_ERASES_FIRST });
}

/* Of the operation that loses power, half takes hold, and memory is lost. */
static size_t
part_of(size_t count)
{
	return (++world->operations == world->cut_at ? count / 2 : count);
}

static void
lose_power(void)
{
	CHECK(world->radio_starts == 0);
	if (world->operations != world->cut_at)
		return;
	memset(world->mark, 0xA5, sizeof(world->mark));
	world->start = (smlm_zephyr_start_t){ .power = true };
	_exit(UNPOWERED);
}

bool
smlm_zephyr_slot_erase(uint32_t offset)
{
	CHECK(offset % UNIT == 0 && offset < SLOT_BYTES);
	world->erases++;
	memset(world->slot + offset, SMLM_SLOT_ERASED_BYTE, part_of(UNIT));
	lose_power();
	return (true);
}

bool
smlm_zephyr_slot_write(uint32_t offset, const uint8_t *bytes, size_t count)
{
	CHECK(offset % CHIP_SLOT(WRITE_BYTES) == 0 &&
	    count % CHIP_SLOT(WRITE_BYTES) == 0 &&
	    offset < SLOT_BYTES && count <= SLOT_BYTES - offset);
	for (size_t i = 0; CHIP_ERASES_FIRST && i < count; i++)
		CHECK(world->slot[offset + i] == SMLM_SLOT_ERASED_BYTE);
	memcpy(world->slot + offset, bytes, part_of(count));
	lose_power();
	return (true);
}

bool
smlm_zephyr_watchdog_start(void)
{
	fed = now;
	return (true);
}

void
smlm_zephyr_watchdog_feed(void)
{
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	/* One before the loop would be followed by the first pass's. */
	CHECK(!fed_in_pass);
	fed_in_pass = true;
#endif
	fed = now;
}

void
smlm_zephyr_usb_start(void)
{
	usb_up = true;
}

uint32_t
smlm_zephyr_usb_opening(void)
{
	return (opening);
}

/* Takes less than is offered, now and then nothing. */
size_t
smlm_zephyr_usb_offer(uint32_t of, const uint8_t *bytes, size_t count)
{
	static char line[LINE_BYTES];
	static size_t length;
	static uint32_t calls;
	const size_t taken = ++calls % 5 == 0 ? 0 : count < 40 ? count : 40;

	CHECK(of == opening && of != 0);
	for (size_t i = 0; i < taken; i++) {
		CHECK(length < sizeof(line));
		line[length++] = (char)bytes[i];
		if (bytes[i] != '\n')
			continue;
		line[length - 1] = '\0';
		hear(line, length - 1);
		length = 0;
	}
	rung |= taken < count;
	return (taken);
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	(void)high;
	if (pin == LED)
		world->changes++;
}

void
smlm_zephyr_pin_release(uint32_t pin)
{
	(void)pin;
}

void
smlm_zephyr_pwm_later(uint32_t output, uint64_t at)
{
	(void)output;
	(void)at;
}

void
smlm_zephyr_pwm_set(uint32_t output, uint32_t period, uint32_t pulse,
    bool inverted)
{
	(void)output;
	(void)period;
	(void)pulse;
	(void)inverted;
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	(void)pin;
	(void)up;
	(void)down;
}

bool
smlm_zephyr_pin_high(uint32_t pin)
{
	(void)pin;
	return (true);
}

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
}

void
smlm_zephyr_pin_forget(uint32_t pin)
{
	(void)pin;
}

#ifdef CONFIG_SOC_NRF54L15
uint32_t
smlm_zephyr_analog_count(uint32_t input)
{
	(void)input;
	return (0);
}
#endif

bool
smlm_zephyr_temperature(int32_t *temperature)
{
	(void)temperature;
	return (false);
}

#ifdef SMLM_ZEPHYR_BLUETOOTH
/*
 * The radio's glue: Zephyr takes all that the driver has for it, whose thread runs
 * once, up to its first wait.
 */
static jmp_buf driver_waits;

void
smlm_zephyr_bluetooth_start(void)
{
	CHECK(world->radio_starts == 0);
	world->radio_starts++;
	if (setjmp(driver_waits) == 0)
		smlm_zephyr_bluetooth_main();
}

void
smlm_zephyr_bluetooth_wait(uint64_t until_ms)
{
	(void)until_ms;
	longjmp(driver_waits, 1);
}

void
smlm_bluetooth_lock(void)
{
}

void
smlm_bluetooth_unlock(void)
{
}

void
smlm_bluetooth_wake(void)
{
}

void
smlm_bluetooth_ring(void)
{
	rung = true;
}

uint64_t
smlm_zephyr_uptime_ms(void)
{
	return (0);
}

/* What only that thread calls. */
void
smlm_zephyr_bluetooth_add(const smlm_zephyr_characteristic_t *characteristic)
{
	CHECK(characteristic->begins);
}

bool
smlm_zephyr_bluetooth_register(void)
{
	return (true);
}

bool
smlm_zephyr_bluetooth_enable(uint8_t address_end[2])
{
	address_end[0] = 0xAB;
	address_end[1] = 0xCD;
	return (true);
}

bool
smlm_zephyr_bluetooth_disable(void)
{
	return (false);
}

bool
smlm_zephyr_bluetooth_name(const uint8_t *name, uint32_t bytes)
{
	(void)name;
	return (bytes > 0);
}

bool
smlm_zephyr_bluetooth_advertise(const smlm_zephyr_advertising_t *update)
{
	return (update->connectable);
}

bool
smlm_zephyr_bluetooth_tell(uint32_t link, uint32_t characteristic,
    const uint8_t *bytes, uint32_t count)
{
	(void)link;
	(void)characteristic;
	(void)bytes;
	(void)count;
	return (false);
}
#endif

/* ---- the cases ---------------------------------------------------------- */

/* One start of the board, and how it ended. */
static int
start_board(void)
{
	int status;
	const pid_t pid = fork();

	if (pid == 0) {
		world->changes = world->radio_starts = 0;
		smlm_zephyr_main();
	}
	CHECK(pid > 0);
	CHECK(waitpid(pid, &status, 0) == pid);
	CHECK(WIFEXITED(status));
	if (WEXITSTATUS(status) == 1)
		exit(1);
	world->starts++;
	return (WEXITSTATUS(status));
}

#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
static void
stay(void *context)
{
	(void)context;
}

/* The mark as the start before leaves it. */
static void
leave_mark(smlm_slot_mark_kind_t kind, uint32_t number)
{
	const smlm_restart_t restart = { .mark = world->mark, .reset = stay };

	smlm_restart_with_mark(&restart, kind, number);
}
#endif

/* Starts the board until the computer is satisfied, or loses power. */
static int
command(goal_t goal, const uint8_t *image, uint32_t size, uint32_t cut_at)
{
	static uint32_t number;
	int ended;

	world->goal = goal;
	world->number = ++number;
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	if (goal != LISTEN)
		leave_mark(SMLM_SLOT_MARK_KIND_LOAD, number);
#endif
	world->image = image;
	world->size = size;
	world->cut_at = cut_at;
	world->asked = world->by_watchdog = false;
	world->starts = world->operations = 0;
	do
		ended = start_board();
	while (ended != SATISFIED && ended != UNPOWERED && world->starts < 10);
	return (ended);
}

static void
power_up(void)
{
	world->start = (smlm_zephyr_start_t){ .power = true };
	CHECK(command(LISTEN, NULL, 0, 0) == SATISFIED);
}

static bool
holds(const uint8_t *image, uint32_t size)
{
	return (memcmp(world->slot + UNIT, image, size) == 0);
}

#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
smlm_image_t
smlm_zephyr_app_image(void)
{
	return ((smlm_image_t){ .bytes = blink, .size = blink_bytes });
}

/* Whether a start, with whatever mark there is, runs the firmware's own program. */
static bool
runs_its_own(void)
{
	CHECK(command(LISTEN, NULL, 0, 0) == SATISFIED && world->starts == 1);
	return (world->none && !world->present && world->changes >= 8);
}

/* A loaded program is there for one start, and every other runs the firmware's own. */
static void
test_slot_in_ram(void)
{
	memset(world->slot, SMLM_SLOT_ERASED_BYTE, sizeof(world->slot));
	memset(world->mark, 0xA5, sizeof(world->mark));
	CHECK(runs_its_own() && "a first start");
	CHECK(command(LOAD, nothing, nothing_bytes, 0) == SATISFIED);
	/* The load start, and the one that its end brought. */
	CHECK(world->starts == 2 && world->app && world->changes < 8);
	CHECK(holds(nothing, nothing_bytes));
	CHECK(runs_its_own() && "a whole program without the mark");

	/* A program that is not whole is this start's all the same, and does not run. */
	leave_mark(SMLM_SLOT_MARK_KIND_DONE, 1);
	world->slot[UNIT] ^= 1;
	CHECK(command(LISTEN, NULL, 0, 0) == SATISFIED);
	CHECK(world->present && world->damaged && world->changes == 0);

	/* What asks for a load mode in words gets none. */
	world->begs = true;
	CHECK(runs_its_own() && world->asked && "a request");
	world->begs = false;

	CHECK(command(STOP, NULL, 0, 0) == SATISFIED && world->none);
	leave_mark(SMLM_SLOT_MARK_KIND_DONE, 1);
	CHECK(runs_its_own() && "a slot without a program");

	CHECK(command(LOAD, nothing, nothing_bytes, 3) == UNPOWERED);
	CHECK(runs_its_own() && "power lost in a load");
	puts("a slot in RAM, and the firmware's own program");
}
#endif

static void
test_commands(void)
{
	memset(world->slot, SMLM_SLOT_ERASED_BYTE, sizeof(world->slot));
	power_up();
	CHECK(world->none && world->starts == 1 && world->changes == 0);
	CHECK(command(LOAD, blink, blink_bytes, 0) == SATISFIED);
	/* The request's reset, and the loader's. */
	CHECK(world->starts == 3 && world->present && !world->damaged);
	CHECK(holds(blink, blink_bytes));
	power_up();
	CHECK(world->app && world->starts == 1 && world->changes >= 8);
	CHECK(command(LOAD, nothing, nothing_bytes, 0) == SATISFIED);
	CHECK(world->present && !world->damaged && holds(nothing, nothing_bytes));
	CHECK(command(STOP, NULL, 0, 0) == SATISFIED);
	CHECK(world->none);
	power_up();
	CHECK(world->none && world->changes == 0);
	puts("a load, another and a stop");
}

#ifdef SMLM_ZEPHYR_BLUETOOTH
/* A program that a phone can see has the radio started, and no other start has. */
static void
test_radio(void)
{
	CHECK(command(LOAD, lamp, lamp_bytes, 0) == SATISFIED);
	power_up();
	CHECK(world->app && world->radio_starts == 1);
	CHECK(world->radio_started && world->advertises && !world->silent);
	CHECK(command(LOAD, nothing, nothing_bytes, 0) == SATISFIED);
	power_up();
	CHECK(world->app && world->silent && world->radio_starts == 0);
	CHECK(command(STOP, NULL, 0, 0) == SATISFIED);
	CHECK(world->none && world->silent && world->radio_starts == 0);
	puts("a program with the radio, and one without");
}
#else
/* A program that a phone would see is refused, and the report has no radio's line. */
static void
test_no_radio(void)
{
	CHECK(command(LOAD, lamp, lamp_bytes, 0) == SATISFIED);
	power_up();
	CHECK(world->present && !world->app && world->no_device);
	CHECK(world->changes == 0);
	CHECK(!world->silent && !world->radio_started);
	CHECK(command(LOAD, nothing, nothing_bytes, 0) == SATISFIED);
	CHECK(world->app && !world->silent);
	puts("no radio, and a program that asks for one");
}
#endif

static void
test_watchdog(void)
{
	CHECK(command(LOAD, blink, blink_bytes, 0) == SATISFIED);
	world->start = (smlm_zephyr_start_t){ .watchdog = true };
	CHECK(command(LISTEN, NULL, 0, 0) == SATISFIED);
	CHECK(world->by_watchdog && world->starts == 1);
	CHECK(command(LOAD, nothing, nothing_bytes, 0) == SATISFIED);
	CHECK(world->by_watchdog && holds(nothing, nothing_bytes));
	puts("a failure, and a load after it");
}

#ifdef CONFIG_SOC_NRF52840
/* The delivered loader's start of a firmware that it has just written. */
static void
test_installation(void)
{
	CHECK(command(LOAD, blink, blink_bytes, 0) == SATISFIED);
	world->start = (smlm_zephyr_start_t){ .software = true,
	    .installed = true };
	world->erases = 0;
	CHECK(command(LISTEN, NULL, 0, 0) == SATISFIED);
	CHECK(world->none && world->changes == 0);
	CHECK(world->starts == 2 && world->erases == 1);
	world->start = (smlm_zephyr_start_t){ .software = true,
	    .installed = true };
	CHECK(command(LISTEN, NULL, 0, 0) == SATISFIED);
	CHECK(world->none && world->starts == 1 && world->erases == 1);
	/* Other starts leave the program: by the pin, and by power. */
	CHECK(command(LOAD, blink, blink_bytes, 0) == SATISFIED);
	world->start = (smlm_zephyr_start_t){ .pin = true, .software = true };
	CHECK(command(LISTEN, NULL, 0, 0) == SATISFIED && world->app);
	puts("an installation over a program");
}
#endif

/* Power lost in each operation on flash: a program runs whole or not at all. */
static void
test_cuts(void)
{
	uint32_t cut = 0, earlier = 0, later = 0;
	int ended;

	do {
		CHECK(command(LOAD, nothing, nothing_bytes, 0) == SATISFIED);
		ended = command(LOAD, blink, blink_bytes, ++cut);
		if (ended == SATISFIED)
			break;
		CHECK(ended == UNPOWERED);
		CHECK(command(LISTEN, NULL, 0, 0) == SATISFIED);
		/* A header that is written in part names a digest of none. */
		CHECK(world->none || world->foreign || world->damaged ||
		    world->app);
		CHECK(world->app || world->changes == 0);
		CHECK(!world->app || holds(nothing, nothing_bytes) ||
		    holds(blink, blink_bytes));
		earlier += world->app && holds(nothing, nothing_bytes);
		later += world->app && holds(blink, blink_bytes);
	} while (cut < 1000);
	/* The old header goes, the image comes, and its header. */
	CHECK(ended == SATISFIED && cut > 3);
	printf("power lost in each of %u operations: %u earlier, %u later\n",
	    (unsigned)(cut - 1), (unsigned)earlier, (unsigned)later);
}

static uint32_t
read_image(const char *path, uint8_t *image)
{
	FILE *file = fopen(path, "rb");
	size_t count;

	CHECK(file != NULL);
	count = fread(image, 1, MOST_IMAGE_BYTES, file);
	CHECK(count != 0 && count < MOST_IMAGE_BYTES && !ferror(file));
	(void)fclose(file);
	return ((uint32_t)count);
}

int
main(int argc, char *argv[])
{
	CHECK(argc == 5);
	(void)setvbuf(stdout, NULL, _IONBF, 0);
	blink_bytes = read_image(argv[1], blink);
	nothing_bytes = read_image(argv[2], nothing);
	lamp_bytes = read_image(argv[3], lamp);
	arena_bytes = strtoul(argv[4], NULL, 10);
	CHECK(arena_bytes != 0 && arena_bytes <= sizeof(arena));
	world = mmap(NULL, sizeof(*world), PROT_READ | PROT_WRITE,
	    MAP_SHARED | MAP_ANON, -1, 0);
	CHECK(world != MAP_FAILED);
#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
	test_slot_in_ram();
	return (0);
#endif
	test_commands();
#ifdef SMLM_ZEPHYR_BLUETOOTH
	test_radio();
#else
	test_no_radio();
#endif
	test_watchdog();
#ifdef CONFIG_SOC_NRF52840
	test_installation();
#endif
	test_cuts();
	return (0);
}
