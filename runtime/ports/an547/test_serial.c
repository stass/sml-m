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

static void
transmitter_line(bool enabled)
{
	const uint32_t bit = 1u << SMLM_AN547_IRQ_SERIAL_TX % 32;
	volatile uint32_t *const words = enabled ? smlm_an547_nvic_iser :
	    smlm_an547_nvic_icer;

	words[SMLM_AN547_IRQ_SERIAL_TX / 32] = bit;
	__builtin_arm_dsb(0xf);
	__builtin_arm_isb(0xf);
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

/* The bytes that the reader has been handed and no take has passed. */
static uint32_t
handed(void)
{
	const smlm_serial_reader_t *reader = ENTRY(READER)->state;

	return (reader->have + reader->lost);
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
	entry->configure(entry->state, NULL, NULL, NULL, NULL, end);
}

/* The byte that the UART had of a transfer has left already. */
static void
cable_renew_writer(void *hardware, uint32_t end)
{
	const smlm_device_t *entry = ENTRY(WRITER);

	(void)hardware;
	if (!smlm_an547_serial_quiet())
		(void)other_end_takes();
	entry->configure(entry->state, NULL, NULL, NULL, NULL, end);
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
test_cases(void)
{
	const smlm_stream_t reader = { .device = ENTRY(READER),
	    .room = SMLM_AN547_SERIAL_ROOM, .renew = cable_renew_reader,
	    .settle = cable_settle, .arrive = cable_arrive };
	const smlm_stream_t writer = { .device = ENTRY(WRITER),
	    .room = SMLM_AN547_SERIAL_ROOM, .renew = cable_renew_writer,
	    .settle = cable_settle, .send = cable_send };

	allowed = 0;
	if (!run_cases(&reader, smlm_reader_cases, SMLM_READER_CASES) ||
	    !run_cases(&writer, smlm_writer_cases, SMLM_WRITER_CASES))
		return (false);
	cable_renew_writer(NULL, SMLM_KINDS_END_Stream_writer_drain);
	allowed = FREELY;
	return (true);
}

/* Whether the last byte that the reader has been handed is this one. */
static bool
heard(uint8_t byte)
{
	const smlm_serial_reader_t *reader = ENTRY(READER)->state;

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
	if (smlm_an547_serial_quiet())
		return (test_fail(running, "quiet with a transfer", 0));
	allowed = FREELY;
	transmitter_line(true);
	for (uint32_t i = 0; i < sizeof(in_brackets) - 1; i++)
		if (other_end_takes() != in_brackets[i])
			return (test_fail(running, "another last answer", i));
	AWAIT(smlm_an547_serial_quiet());
	return (true);
}

static bool
test_program(void)
{
	const smlm_config_t config = { .apps = 1, .normal_bytes = APP_BYTES,
	    .kinds = smlm_kinds_table, .kind_count = SMLM_KINDS_COUNT,
	    .board = &smlm_an547_board };
	const smlm_policy_t policy = { .entry_count = SMLM_EVERY_ENTRY };
	smlm_engine_t *engine;
	smlm_err err;

	running = "program";
	smlm_an547_quiesce();
	engine = test_engine(&config);
	if (engine == NULL)
		return (false);
	err = smlm_load(engine, &(smlm_image_t){ .bytes = echo,
	    .size = sizeof(echo) }, &policy, NULL);
	if (err != SMLM_OK)
		return (test_fail(running, "smlm_load", (uint32_t)err));
	err = smlm_start(engine);
	if (err != SMLM_OK)
		return (test_fail(running, "smlm_start", (uint32_t)err));
	if (!talks(engine) || !given_up(engine))
		return (false);
	/* The machine is as quiet as another engine asks. */
	return (test_engine(&config) != NULL && test_report(running, true));
}

int
smlm_an547_main(void)
{
	uart2->bauddiv = smlm_an547_uart0->bauddiv;
	uart2->ctrl = SMLM_AN547_UART_CTRL_TX_EN | SMLM_AN547_UART_CTRL_RX_EN;
	return (test_cases() && test_configured_amid_bytes() && test_program() ?
	    SMLM_AN547_EXIT_PASS : SMLM_AN547_EXIT_FAIL);
}
