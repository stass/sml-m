/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The console as a serial line to the board's debug chip, over the interface of
 * Zephyr's UART driver that moves bytes by DMA: with an interrupt for each byte the
 * line loses some at its rate beside the radio.  Nothing tells who listens at the
 * other end, so each interval of the report counts as an opening of the console.  The
 * driver calls back in the UART's handler.
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include "chip_slot.h"
#include "smlm_zephyr_ready.h"

#define	CONSOLE		DT_NODELABEL(smlm_console)
#define	OUT_BYTES	512
#define	IN_BYTES	256

/* The silence after which what has come is told, of five characters. */
#define	SILENCE_US	(5 * 10 * 1000000 / DT_PROP(CONSOLE, current_speed))

BUILD_ASSERT(DT_NUM_INST_STATUS_OKAY(nordic_nrf_uarte) == 1,
    "the console is the one serial device of the firmware");
BUILD_ASSERT(DT_PROP(CONSOLE, current_speed) == CHIP_SLOT(CONSOLE_BAUD),
    "the console's rate is the one at which a computer loads the board");
BUILD_ASSERT(DT_PROP(DT_CHILD(DT_PINCTRL_0(CONSOLE, 0), group2), bias_pull_up),
    "a line that nobody drives rests");
BUILD_ASSERT(IS_POWER_OF_TWO(OUT_BYTES), "the counts of out may wrap");

static const struct device *const console = DEVICE_DT_GET(CONSOLE);

/*
 * What the handlers and the engine's thread share, under the lock.  put and got count
 * the bytes that went into out and left it; the driver sends the first sending bytes
 * from got on.
 */
static struct k_spinlock lock;
static uint8_t out[OUT_BYTES];
static uint32_t put, got, sending;
static uint32_t openings;

/* The driver fills one while the handler reads the other. */
static uint8_t in[2][IN_BYTES];
static uint32_t next_in;

/* ---- the driver's calls -------------------------------------------------- */

/* Under the lock: hands the driver what waits, up to the buffer's end. */
static void
transmit(void)
{
	const uint32_t at = got % OUT_BYTES;
	const uint32_t count = MIN(put - got, OUT_BYTES - at);

	if (sending == 0 && count != 0 &&
	    uart_tx(console, out + at, count, SYS_FOREVER_US) == 0)
		sending = count;
}

static void
sent(void)
{
	const k_spinlock_key_t key = k_spin_lock(&lock);

	got += sending;
	sending = 0;
	transmit();
	k_spin_unlock(&lock, key);
	smlm_zephyr_doorbell_ring();
}

static bool
listen(void)
{
	next_in = 1;
	return (uart_rx_enable(console, in[0], IN_BYTES, SILENCE_US) == 0);
}

/*
 * The driver ends the reception at an error on the line, which a computer makes by
 * opening the port.  A console that stayed deaf could not be loaded.
 */
static void
serve(const struct device *device, struct uart_event *event, void *context)
{
	ARG_UNUSED(context);
	switch (event->type) {
	case UART_RX_RDY:
		smlm_zephyr_usb_received(event->data.rx.buf + event->data.rx.offset,
		    event->data.rx.len);
		break;
	case UART_RX_BUF_REQUEST:
		(void)uart_rx_buf_rsp(device, in[next_in], IN_BYTES);
		next_in ^= 1;
		break;
	case UART_RX_DISABLED:
#ifndef SMLM_ZEPHYR_SEED_DEAF
		/* Seeded fault: without this, nothing is heard after an error. */
		if (!listen())
			k_panic();
#endif
		break;
	case UART_TX_DONE:
	case UART_TX_ABORTED:
		sent();
		break;
	case UART_RX_BUF_RELEASED:
	case UART_RX_STOPPED:	/* UART_RX_DISABLED follows */
	default:
		break;
	}
}

/* ---- the console --------------------------------------------------------- */

static void
open_again(struct k_timer *timer)
{
	const k_spinlock_key_t key = k_spin_lock(&lock);

	ARG_UNUSED(timer);
	openings = openings == UINT32_MAX ? 1 : openings + 1;
	k_spin_unlock(&lock, key);
#ifndef SMLM_ZEPHYR_SEED_INTERVAL_UNRUNG
	/* Seeded fault: without this, a loop that waits for ever reports once. */
	smlm_zephyr_doorbell_ring();
#endif
}

static K_TIMER_DEFINE(interval, open_again, NULL);

void
smlm_zephyr_usb_start(void)
{
	if (!device_is_ready(console) ||
	    uart_callback_set(console, serve, NULL) != 0 || !listen())
		k_panic();
	openings = 1;
	k_timer_start(&interval, K_MSEC(SMLM_SLOT_REPORT_INTERVAL_MS),
	    K_MSEC(SMLM_SLOT_REPORT_INTERVAL_MS));
}

uint32_t
smlm_zephyr_usb_opening(void)
{
	const k_spinlock_key_t key = k_spin_lock(&lock);
	const uint32_t opening = openings;

	k_spin_unlock(&lock, key);
	return (opening);
}

/* What is left of an earlier opening goes out too: the line has one reader. */
size_t
smlm_zephyr_usb_offer(uint32_t opening, const uint8_t *bytes, size_t count)
{
	const k_spinlock_key_t key = k_spin_lock(&lock);
	const uint32_t taken = opening == openings ?
	    (uint32_t)MIN(count, (size_t)(OUT_BYTES - (put - got))) : 0;

	for (uint32_t i = 0; i < taken; i++)
		out[put++ % OUT_BYTES] = bytes[i];
	transmit();
	k_spin_unlock(&lock, key);
	return (taken);
}
