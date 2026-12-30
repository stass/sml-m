/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The serial line of the AN547 (serial.c) under QEMU, with a cable from UART1 to
 * UART2, on which the test plays the other end by polling: the cases of every
 * stream's driver, with bytes that arrive and leave by the UART's interrupts; and
 * a program that answers each line of text it is sent, on an engine whose host
 * sleeps while there is nothing to do.
 *
 * QEMU passes bytes between two UARTs of any speeds, so a speed is looked for in the
 * UART's divisor.
 *
 * A case decides when a byte leaves, and QEMU's UART sends one as soon as it is
 * written.  So while the cases run the test lets the transmitter's handler in once
 * for each byte that is to leave, and keeps its line disabled at the core else.  No
 * case plays an overrun: QEMU holds back what comes while the UART's buffer is full.
 */

#include <stdbool.h>
#include <stdint.h>

#include "an547.h"
#include "serial.h"
#include "smlm_kinds.h"
#include "stream_cases.h"
#include "test_an547.h"

/* The other end of the cable. */
#define	uart2		((smlm_an547_uart_t *)0x59305000u)

#define	ENTRY(half)	(&smlm_an547_board.devices[SMLM_AN547_SERIAL_##half])

enum {
	/* What has not come over the cable by then never does. */
	PATIENCE = 10 * SMLM_AN547_TICK_HZ,
	APP_BYTES = 32 * 1024,
	GRANT = 100000,
	/* The longest that the host sleeps at a time. */
	LOOK = SMLM_AN547_TICK_HZ / 1000,
};

/* How often the driver has its transmitter's interrupt from now on, or freely. */
enum { FREELY = -1 };
static volatile int32_t allowed = FREELY;

/* The case that runs, for the report of a wait that is in vain. */
static const char *running = "serial";

void
smlm_an547_serial_rx_irq(void)
{
	smlm_an547_serial_received();
}

/* Lets the driver's interrupt of a line in at the core, or keeps it out. */
static void
let_line_in(uint32_t line, bool enabled)
{
	volatile uint32_t *const words = enabled ? smlm_an547_nvic_iser :
	    smlm_an547_nvic_icer;

	words[line / 32] = 1u << line % 32;
	__builtin_arm_dsb(0xf);
	__builtin_arm_isb(0xf);
}

static void
transmitter_line(bool enabled)
{
	let_line_in(SMLM_AN547_IRQ_SERIAL_TX, enabled);
}

void
smlm_an547_serial_tx_irq(void)
{
	if (allowed == 0) {
		/* It stays pending in the UART. */
		transmitter_line(false);
		return;
	}
	smlm_an547_serial_transmitted();
	if (allowed != FREELY)
		allowed--;
}

/* Waits for the condition, and ends the run where it never comes to hold. */
#define	AWAIT(condition) do {						\
	const uint64_t in_time = smlm_an547_now() + PATIENCE;		\
									\
	while (!(condition))						\
		if (smlm_an547_now() > in_time)				\
			in_vain(#condition);				\
} while (0)

[[noreturn]] static void
in_vain(const char *condition)
{
	test_fail(running, condition, 0);
	smlm_an547_exit(SMLM_AN547_EXIT_FAIL);
}

static void
other_end_sends(uint8_t byte)
{
	AWAIT((uart2->state & SMLM_AN547_UART_STATE_TX_FULL) == 0);
	uart2->data = byte;
}

static bool
other_end_has(void)
{
	return ((uart2->state & SMLM_AN547_UART_STATE_RX_FULL) != 0);
}

static uint8_t
other_end_takes(void)
{
	AWAIT(other_end_has());
	return ((uint8_t)uart2->data);
}

/* ------------------------------------------- the cases of every stream */

/* A speed, and what the UART's clock is divided by to make it. */
typedef struct {
	int64_t		baud;
	uint32_t	divisor;
} test_speed_t;

/* The speed that the halves are configured with in the cases. */
static test_speed_t speed = { SMLM_KINDS_DEFAULT_Stream_reader_baud, 2604 };

/* The storage of each half's place, as an engine would reserve it. */
static struct {
	smlm_serial_reader_t	half;
	uint8_t			room[SMLM_AN547_SERIAL_ROOM];
} reader_place;
static struct {
	smlm_serial_writer_t	half;
	uint8_t			room[SMLM_AN547_SERIAL_ROOM];
} writer_place;

/* The bytes that the reader has been handed and no take has passed. */
static uint32_t
handed(void)
{
	return (reader_place.half.have + reader_place.half.lost);
}

static void
cable_arrive(void *hardware, const uint8_t *bytes, uint32_t count)
{
	const uint32_t all = handed() + count;

	(void)hardware;
	for (uint32_t i = 0; i < count; i++)
		other_end_sends(bytes[i]);
	AWAIT(handed() == all);
}

/* The bytes that the driver has once the receiver's interrupt is let in again. */
static uint32_t awaited;

/* The byte stays in the UART, whose interrupt the core keeps out. */
static void
cable_reach(void *hardware, uint8_t byte)
{
	(void)hardware;
	awaited = handed() + 1;
	let_line_in(SMLM_AN547_IRQ_SERIAL_RX, false);
	other_end_sends(byte);
	AWAIT((smlm_an547_uart1->state & SMLM_AN547_UART_STATE_RX_FULL) != 0);
}

static void
cable_hand_over(void *hardware)
{
	(void)hardware;
	if (awaited == 0)
		return;
	let_line_in(SMLM_AN547_IRQ_SERIAL_RX, true);
	AWAIT(handed() == awaited);
	awaited = 0;
}

static uint32_t
cable_send(void *hardware, uint8_t *bytes, uint32_t most)
{
	uint32_t count = 0;

	(void)hardware;
	while (count < most && !smlm_an547_serial_quiet()) {
		bytes[count++] = other_end_takes();
		allowed = 1;
		transmitter_line(true);
		AWAIT(allowed == 0);
	}
	return (count);
}

static void
cable_renew_reader(void *hardware, uint32_t end)
{
	const smlm_device_t *entry = ENTRY(READER);

	(void)hardware;
	reader_place = (typeof(reader_place)){ 0 };
	entry->configure(entry->state, entry->ready, &reader_place,
	    &speed.baud, NULL, end);
}

/* The byte that the UART had of a transfer has left already. */
static void
cable_renew_writer(void *hardware, uint32_t end)
{
	const smlm_device_t *entry = ENTRY(WRITER);

	(void)hardware;
	if (!smlm_an547_serial_quiet())
		(void)other_end_takes();
	writer_place = (typeof(writer_place)){ 0 };
	entry->configure(entry->state, entry->ready, &writer_place,
	    &speed.baud, NULL, end);
}

/* What a reset leaves, the UART does as its bytes go out. */
static void
cable_settle(void *hardware)
{
	(void)hardware;
}

static bool
run_cases(const smlm_stream_t *stream, const smlm_stream_case_t *cases,
    uint32_t count)
{
	for (uint32_t c = 0; c < count; c++) {
		uint32_t line;

		running = cases[c].name;
		line = cases[c].run(stream, 1);
		if (line != 0)
			return (test_fail(running, "stream_cases.c", line));
		(void)test_report(running, true);
	}
	return (true);
}

static bool
run_line_cases(const smlm_stream_t *reader, const smlm_stream_t *writer)
{
	for (uint32_t c = 0; c < SMLM_LINE_CASES; c++) {
		uint32_t line;

		running = smlm_line_cases[c].name;
		line = smlm_line_cases[c].run(reader, writer);
		if (line != 0)
			return (test_fail(running, "stream_cases.c", line));
		(void)test_report(running, true);
	}
	return (true);
}

static bool
test_cases(void)
{
	const smlm_stream_t reader = { .device = ENTRY(READER),
	    .state = &reader_place,
	    .room = SMLM_AN547_SERIAL_ROOM, .renew = cable_renew_reader,
	    .settle = cable_hand_over, .arrive = cable_arrive,
	    .reach = cable_reach };
	const smlm_stream_t writer = { .device = ENTRY(WRITER),
	    .state = &writer_place,
	    .room = SMLM_AN547_SERIAL_ROOM, .renew = cable_renew_writer,
	    .settle = cable_settle, .send = cable_send };

	allowed = 0;
	if (!run_cases(&reader, smlm_reader_cases, SMLM_READER_CASES) ||
	    !run_cases(&writer, smlm_writer_cases, SMLM_WRITER_CASES) ||
	    !run_line_cases(&reader, &writer))
		return (false);
	cable_renew_writer(NULL, SMLM_KINDS_END_Stream_writer_drain);
	allowed = FREELY;
	return (true);
}

/* Each half by itself is configured at its speed, whatever the one before it was. */
static bool
test_speeds(void)
{
	static const test_speed_t speeds[] = { { 57600, 434 }, { 300, 83333 },
	    { SMLM_AN547_SERIAL_BAUD_MAX, 50 }, { 9600, 2604 } };
	const test_speed_t before = speed;

	running = "speeds";
	for (uint32_t i = 0; i < sizeof(speeds) / sizeof(speeds[0]); i++) {
		speed = speeds[i];
		smlm_an547_uart1->bauddiv = SMLM_AN547_UART_BAUDDIV_MIN;
		cable_renew_reader(NULL, SMLM_KINDS_END_Stream_reader_drop);
		if (smlm_an547_uart1->bauddiv != speed.divisor)
			return (test_fail(running, "another divisor of a reader", i));
		smlm_an547_uart1->bauddiv = SMLM_AN547_UART_BAUDDIV_MIN;
		cable_renew_writer(NULL, SMLM_KINDS_END_Stream_writer_drain);
		if (smlm_an547_uart1->bauddiv != speed.divisor)
			return (test_fail(running, "another divisor of a writer", i));
	}
	speed = before;
	return (test_report(running, true));
}

/* Whether the last byte that the reader has been handed is this one. */
static bool
heard(uint8_t byte)
{
	const smlm_serial_reader_t *reader = &reader_place.half;

	return (reader->have > 0 && reader->bytes[reader->have - 1] == byte);
}

/*
 * A reader that is configured behind an engine that was given up, while the other end
 * sends, hears what follows, at whatever moment a byte comes.
 */
static bool
test_configured_amid_bytes(void)
{
	enum { ROUNDS = 2000 };

	running = "configured_amid_bytes";
	for (uint32_t round = 0; round < ROUNDS; round++) {
		const uint8_t last = (uint8_t)('0' + round % 10);

		for (uint32_t i = 0; i < 1 + round % 16; i++)
			other_end_sends('-');
		smlm_an547_quiesce();
		cable_renew_reader(NULL, SMLM_KINDS_END_Stream_reader_drop);
		other_end_sends(last);
		AWAIT(heard(last));
	}
	return (test_report(running, true));
}

/* ---------------------------------------------- a program on the line */

/* Sends each line back in brackets, and tells a loss by '?' and its count. */
alignas(8) static const uint8_t echo[] = {
#embed "serial_echo.img"
};

/*
 * One turn of the host's loop, which sleeps until a handler wakes it, or until it
 * is time to look at the other end, which wakes nobody.
 */
static bool
host_turn(smlm_engine_t *engine)
{
	smlm_result_t run;
	uint64_t wake;

	smlm_an547_doorbell_clear();
	run = smlm_run(engine, GRANT, SMLM_NEVER);
	if (run.reason != SMLM_RUN_IDLE && run.reason != SMLM_RUN_GRANT)
		return (test_fail(running, "the run stopped", run.reason));
	if (run.wake == 0)
		return (true);
	wake = smlm_an547_now() + LOOK;
	smlm_an547_idle_until(run.wake < wake ? run.wake : wake);
	return (true);
}

/* The program's next bytes on the cable are these. */
static bool
answers(smlm_engine_t *engine, const uint8_t *bytes, uint32_t count)
{
	uint64_t until = smlm_an547_now() + PATIENCE;
	uint8_t byte;

	for (uint32_t i = 0; i < count; i++) {
		while (!other_end_has()) {
			if (smlm_an547_now() > until)
				return (test_fail(running, "no answer", i));
			if (!host_turn(engine))
				return (false);
		}
		byte = other_end_takes();
		if (byte != bytes[i])
			return (test_fail(running, "another answer", byte));
	}
	return (true);
}

static bool
talks(smlm_engine_t *engine)
{
	static const uint8_t lines[] = "one\ntwo, in two parts\n\n";
	static const uint8_t in_brackets[] = "[one]\n[two, in two parts]\n[]\n";
	static const uint8_t lost[] = { '?', 0, 0, 0, SMLM_AN547_SERIAL_ROOM + 1 };

	for (uint32_t i = 0; i < sizeof(lines) - 1; i++) {
		other_end_sends(lines[i]);
		if (i == 10 && !answers(engine, in_brackets, 6))
			return (false);
	}
	if (!answers(engine, in_brackets + 6, sizeof(in_brackets) - 1 - 6))
		return (false);
	/* A line with no end in its room, and the first byte that finds none. */
	for (uint32_t i = 0; i < SMLM_AN547_SERIAL_ROOM + 1; i++)
		other_end_sends('x');
	return (answers(engine, lost, sizeof(lost)));
}

/* The host sleeps, and reads the quiet again behind each ring alone. */
static bool
hears_of_quiet(uint64_t until)
{
	while (!smlm_an547_serial_quiet()) {
		smlm_an547_idle_until(until);
		if (smlm_an547_now() > until)
			return (test_fail(running, "a host that sleeps on", 0));
		smlm_an547_doorbell_clear();
	}
	return (true);
}

/*
 * The engine is given up while the program's last answer goes out, at whose first
 * byte the transmitter was held: the rest leaves behind the port's quiescing.
 */
static bool
given_up(smlm_engine_t *engine)
{
	static const uint8_t in_brackets[] = "[bye]\n";
	const uint64_t until = smlm_an547_now() + PATIENCE;

	allowed = 0;
	for (const char *byte = "bye\n"; *byte != '\0'; byte++)
		other_end_sends((uint8_t)*byte);
	while (smlm_an547_serial_quiet())
		if (smlm_an547_now() > until || !host_turn(engine))
			return (test_fail(running, "no last answer", 0));
	smlm_reset_devices(engine);
	smlm_an547_quiesce();
	smlm_an547_doorbell_clear();
	if (smlm_an547_serial_quiet())
		return (test_fail(running, "quiet with a transfer", 0));
	allowed = FREELY;
	transmitter_line(true);
	for (uint32_t i = 0; i < sizeof(in_brackets) - 1; i++)
		if (other_end_takes() != in_brackets[i])
			return (test_fail(running, "another last answer", i));
	return (hears_of_quiet(smlm_an547_now() + PATIENCE));
}

/* What the arenas of an engine that was given up are overwritten with. */
enum { LEFT = 0xa5 };

/*
 * An engine of the program, in arenas of its own beside those of the other, which
 * talks and is given up; behind that its arenas are overwritten.  The first has the
 * devices that the program asks for, at the speed of a project file that states none;
 * the second has them by policy, at another speed.
 */
static bool
engine_in_turn(uint32_t turn, smlm_arena_t arenas[2])
{
	static const int64_t faster[] = { 57600 };
	static const smlm_binding_t bindings[] = {
	    { .field = "rx", .device = SMLM_AN547_SERIAL_READER,
	    .parameters = faster, .parameter_count = 1,
	    .end = SMLM_KINDS_END_Stream_reader_drop },
	    { .field = "tx", .device = SMLM_AN547_SERIAL_WRITER,
	    .parameters = faster, .parameter_count = 1,
	    .end = SMLM_KINDS_END_Stream_writer_drain } };
	static const smlm_policy_t policies[] = {
	    { .entry_count = SMLM_EVERY_ENTRY },
	    { .bindings = bindings, .binding_count = 2 } };
	static const uint32_t divisors[] = { 2604, 434 };
	const smlm_config_t config = { .apps = 1, .normal_bytes = APP_BYTES,
	    .kinds = smlm_kinds_table, .kind_count = SMLM_KINDS_COUNT,
	    .board = &smlm_an547_board };
	const size_t fast = smlm_required(&config, SMLM_MEMORY_FAST);
	const size_t normal = smlm_required(&config, SMLM_MEMORY_NORMAL);
	const smlm_an547_arena_t place = smlm_an547_arenas();
	smlm_engine_t *engine;
	smlm_err err;

	arenas[0] = (smlm_arena_t){ (uint8_t *)place.fast + turn * fast, fast,
	    SMLM_MEMORY_FAST };
	arenas[1] = (smlm_arena_t){ (uint8_t *)place.normal + turn * normal,
	    normal, SMLM_MEMORY_NORMAL };
	if ((turn + 1) * fast > place.fast_bytes ||
	    (turn + 1) * normal > place.normal_bytes)
		return (test_fail(running, "no arenas for the turn", turn));
	err = smlm_an547_init(&engine, arenas, 2, &config);
	if (err != SMLM_OK)
		return (test_fail(running, "smlm_an547_init", (uint32_t)err));
	err = smlm_load(engine, &(smlm_image_t){ .bytes = echo,
	    .size = sizeof(echo) }, &policies[turn], NULL);
	if (err != SMLM_OK)
		return (test_fail(running, "smlm_load", (uint32_t)err));
	err = smlm_start(engine);
	if (err != SMLM_OK)
		return (test_fail(running, "smlm_start", (uint32_t)err));
	if (smlm_an547_uart1->bauddiv != divisors[turn])
		return (test_fail(running, "another speed in turn", turn));
	uart2->bauddiv = divisors[turn];
	if (!talks(engine) || !given_up(engine))
		return (false);
	for (uint32_t i = 0; i < 2; i++)
		__builtin_memset(arenas[i].base, LEFT, arenas[i].bytes);
	return (true);
}

/* Nothing of an engine that was given up writes its arenas while the next runs. */
static bool
test_program(void)
{
	smlm_arena_t arenas[2][2];

	running = "program";
	smlm_an547_quiesce();
	for (uint32_t turn = 0; turn < 2; turn++)
		if (!engine_in_turn(turn, arenas[turn]))
			return (false);
	for (uint32_t i = 0; i < 2; i++) {
		const uint8_t *const left = arenas[0][i].base;

		for (size_t at = 0; at < arenas[0][i].bytes; at++)
			if (left[at] != LEFT)
				return (test_fail(running, "an arena written at", at));
	}
	return (test_report(running, true));
}

int
smlm_an547_main(void)
{
	uart2->bauddiv = smlm_an547_uart0->bauddiv;
	uart2->ctrl = SMLM_AN547_UART_CTRL_TX_EN | SMLM_AN547_UART_CTRL_RX_EN;
	return (test_cases() && test_speeds() && test_configured_amid_bytes() && test_program() ?
	    SMLM_AN547_EXIT_PASS : SMLM_AN547_EXIT_FAIL);
}
