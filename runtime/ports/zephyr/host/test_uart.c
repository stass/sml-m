/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The console over a UART, over a driver that is not there: one that fills the two
 * buffers it is given in turn, ends its reception at an error on the line and may not
 * say so, and has the bytes it sends lie where they are until it says that they have
 * gone.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fake_uart.h"
#include "smlm_slot.h"
#include "smlm_zephyr_ready.h"

#define	CHECK(condition)	check((condition), #condition, __LINE__)

const struct device	smlm_fake_console;

static uart_callback_t serve;
static uint32_t rings;
/* The reception: the buffer that fills, how far, and the one after it. */
static uint8_t *room, *next_room;
static size_t room_bytes, filled;
static bool listening;
/* An end that the driver never told, until it tells one. */
static bool end_lost;
static char heard[2048];
/* The one timer, while it runs. */
static struct k_timer *timer;
/* The transmission: what the driver has, and what the line has had. */
static const uint8_t *out;
static size_t out_bytes;
static char line[4096];
static size_t line_bytes;

static void
check(bool condition, const char *text, int at)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", at, text);
	exit(1);
}

/* ---- the kernel ---------------------------------------------------------- */

k_spinlock_key_t
k_spin_lock(struct k_spinlock *lock)
{
	CHECK(!lock->held);
	lock->held = true;
	return ((k_spinlock_key_t){ 0 });
}

void
k_spin_unlock(struct k_spinlock *lock, k_spinlock_key_t key)
{
	(void)key;
	CHECK(lock->held);
	lock->held = false;
}

void
k_panic(void)
{
	check(false, "a panic", __LINE__);
	abort();
}

void
k_timer_start(struct k_timer *started, k_timeout_t at, k_timeout_t period)
{
	CHECK(at.ticks == 20 && period.ticks == 0);
	timer = started;
}

void
k_timer_stop(struct k_timer *stopped)
{
	CHECK(timer == NULL || timer == stopped);
	timer = NULL;
}

/* The timer's time comes, where it runs. */
static void
wait_long(void)
{
	struct k_timer *const due = timer;

	timer = NULL;
	if (due != NULL)
		due->expired(due);
}

void
smlm_zephyr_doorbell_ring(void)
{
	rings++;
}

void
smlm_zephyr_usb_received(const uint8_t *bytes, size_t count)
{
	CHECK(strlen(heard) + count < sizeof(heard));
	(void)strncat(heard, (const char *)bytes, count);
}

/* ---- the driver ---------------------------------------------------------- */

bool
device_is_ready(const struct device *device)
{
	return (device == &smlm_fake_console);
}

int
uart_callback_set(const struct device *device, uart_callback_t callback,
    void *context)
{
	(void)device;
	(void)context;
	serve = callback;
	return (0);
}

static void
tell(struct uart_event event)
{
	serve(&smlm_fake_console, &event, NULL);
}

int
uart_rx_enable(const struct device *device, uint8_t *bytes, size_t count,
    int32_t silence_us)
{
	(void)device;
	CHECK(!listening && silence_us == 50);
	listening = true;
	room = bytes;
	room_bytes = count;
	filled = 0;
	next_room = NULL;
	tell((struct uart_event){ .type = UART_RX_BUF_REQUEST });
	return (0);
}

int
uart_rx_disable(const struct device *device)
{
	(void)device;
	CHECK(listening && timer != NULL);
	listening = end_lost = false;
	tell((struct uart_event){ .type = UART_RX_DISABLED });
	return (0);
}

int
uart_rx_buf_rsp(const struct device *device, uint8_t *bytes, size_t count)
{
	(void)device;
	CHECK(count == room_bytes && bytes != room && next_room == NULL);
	next_room = bytes;
	return (0);
}

int
uart_tx(const struct device *device, const uint8_t *bytes, size_t count,
    int32_t timeout_us)
{
	(void)device;
	CHECK(timeout_us == SYS_FOREVER_US && count != 0);
	CHECK(out_bytes == 0);
	out = bytes;
	out_bytes = count;
	return (0);
}

/* The driver has sent what it has, whose bytes nobody may have changed. */
static void
send_it(void)
{
	CHECK(line_bytes + out_bytes <= sizeof(line));
	memcpy(line + line_bytes, out, out_bytes);
	line_bytes += out_bytes;
	out_bytes = 0;
	tell((struct uart_event){ .type = UART_TX_DONE });
}

static void
send_all(void)
{
	while (out_bytes != 0)
		send_it();
}

/* The computer writes: told where a buffer is full, and at the silence after it. */
static void
write_line(const char *text)
{
	size_t told = filled;

	CHECK(listening);
	for (; *text != '\0'; text++) {
		room[filled++] = (uint8_t)*text;
		if (filled < room_bytes)
			continue;
		tell((struct uart_event){ .type = UART_RX_RDY,
		    .data.rx = { room, told, filled - told } });
		CHECK(next_room != NULL);
		room = next_room;
		next_room = NULL;
		told = filled = 0;
		tell((struct uart_event){ .type = UART_RX_BUF_REQUEST });
	}
	if (filled != told)
		tell((struct uart_event){ .type = UART_RX_RDY,
		    .data.rx = { room, told, filled - told } });
}

/* The driver ends its reception at an error, and says that it has, or never does. */
static void
fail_line(bool says_so)
{
	tell((struct uart_event){ .type = UART_RX_STOPPED });
	listening = false;
	end_lost = !says_so;
	if (says_so)
		tell((struct uart_event){ .type = UART_RX_DISABLED });
}

/* ---- the cases ----------------------------------------------------------- */

static size_t
offer(const char *text)
{
	return (smlm_zephyr_usb_offer(smlm_zephyr_usb_opening(),
	    (const uint8_t *)text, strlen(text)));
}

int
main(void)
{
	static char long_line[701], whole[1401];

	for (size_t i = 0; i < sizeof(long_line) - 1; i++)
		long_line[i] = (char)('a' + i % 26);

	smlm_zephyr_usb_start();
	CHECK(smlm_zephyr_usb_opening() == 1);
	write_line("request\n");
	write_line(long_line);
	CHECK(strncmp(heard, "request\n", 8) == 0);
	CHECK(strcmp(heard + 8, long_line) == 0);
	puts("lines that come in pieces");

	fail_line(true);
	CHECK(timer == NULL);
	heard[0] = '\0';
	write_line("after\n");
	CHECK(strcmp(heard, "after\n") == 0);
	puts("an error on the line, and a line after it");

	fail_line(false);
	wait_long();
	CHECK(!end_lost && timer == NULL);
	heard[0] = '\0';
	write_line("later\n");
	CHECK(strcmp(heard, "later\n") == 0);
	puts("an error whose end the driver never tells, and a line after it");

	/* The buffer takes what it has room for, and rings when it has more. */
	CHECK(offer("one\n") == 4 && offer("two\n") == 4);
	CHECK(offer(long_line) == 504 && offer("three\n") == 0);
	rings = 0;
	send_it();
	CHECK(rings == 1 && memcmp(line, "one\n", 4) == 0);
	CHECK(offer("four\n") == 4);
	send_all();
	(void)snprintf(whole, sizeof(whole), "one\ntwo\n%.504sfour", long_line);
	CHECK(line_bytes == strlen(whole) &&
	    memcmp(line, whole, line_bytes) == 0);
	puts("more than there is room for");

	/* It is open once and for all, and says its report again. */
	CHECK(smlm_zephyr_usb_opening() == 1);
	CHECK(smlm_zephyr_usb_repeat_ms == SMLM_SLOT_REPORT_INTERVAL_MS);
	puts("one opening, whose reports repeat");
	return (0);
}
