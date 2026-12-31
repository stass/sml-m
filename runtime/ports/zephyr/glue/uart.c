/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The console as a serial line on which nothing tells who listens at the other end, so
 * it is open from the start on and its reports repeat.  The driver calls back in the
 * UART's handler.
 *
 * On the line to a debug chip a computer loads the board too, over the interface of
 * Zephyr's UART driver that moves bytes by DMA: with an interrupt for each byte the line
 * loses some at its rate beside the radio.  With SMLM_ZEPHYR_ROM_LOADER the board is
 * loaded by its chip, so nothing is received, and bytes leave from the handler.
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#ifndef SMLM_ZEPHYR_ROM_LOADER
#include "chip_slot.h"
#endif
#include "smlm_slot.h"
#include "smlm_zephyr_ready.h"

#define	CONSOLE		DT_NODELABEL(smlm_console)
#define	OUT_BYTES	512
#define	IN_BYTES	256

/* The silence after which what has come is told, of five characters. */
#define	SILENCE_US	(5 * 10 * 1000000 / DT_PROP(CONSOLE, current_speed))

/* The driver ends a reception within a few characters' time, and has said so long before. */
#define	END_MS		20

#ifndef SMLM_ZEPHYR_ROM_LOADER
BUILD_ASSERT(DT_NUM_INST_STATUS_OKAY(nordic_nrf_uarte) == 1,
    "the console is the one serial device of the firmware");
BUILD_ASSERT(DT_PROP(CONSOLE, current_speed) == CHIP_SLOT(CONSOLE_BAUD),
    "the console's rate is the one at which a computer loads the board");
BUILD_ASSERT(DT_PROP(DT_CHILD(DT_PINCTRL_0(CONSOLE, 0), group2), bias_pull_up),
    "a line that nobody drives rests");
#endif
BUILD_ASSERT(IS_POWER_OF_TWO(OUT_BYTES), "the counts of out may wrap");

static const struct device *const console = DEVICE_DT_GET(CONSOLE);

/*
 * What the handlers and the engine's thread share, under the lock.  put and got count
 * the bytes that went into out and left it.
 */
static struct k_spinlock lock;
static uint8_t out[OUT_BYTES];
static uint32_t put, got;

/* ---- the driver's calls -------------------------------------------------- */

#ifdef SMLM_ZEPHYR_ROM_LOADER
/*
 * Has serve called once the driver has room.  Not under the lock: the driver of the
 * ESP32-S3's USB port calls serve from within this.  That driver reads and writes one word
 * for its interrupts here, as its handler does, so the handler is kept out.
 */
static void
begin_sending(void)
{
	const unsigned int key = irq_lock();

	uart_irq_tx_enable(console);
	irq_unlock(key);
}

/*
 * With nothing left to send the driver is asked for no bytes and then left alone.  On USB
 * that is an empty packet: a computer hands nobody the bytes of a full one before the next.
 * The doorbell rings for bytes that left alone, since the engine's thread comes here by
 * itself as it offers more, and would else never rest while nobody reads the port.
 */
static void
serve(const struct device *device, void *context)
{
	const k_spinlock_key_t key = k_spin_lock(&lock);
	uint32_t at, waiting;
	int count = 0;

	ARG_UNUSED(context);
	uart_irq_update(device);
	if (uart_irq_tx_ready(device)) {
		at = got % OUT_BYTES;
		waiting = MIN(put - got, OUT_BYTES - at);
		count = uart_fifo_fill(device, out + at, (int)waiting);
		got += count > 0 ? (uint32_t)count : 0;
		if (waiting == 0)
			uart_irq_tx_disable(device);
	}
	k_spin_unlock(&lock, key);
	if (count > 0)
		smlm_zephyr_doorbell_ring();
}

static bool
connect(void)
{
	return (uart_irq_callback_user_data_set(console, serve, NULL) == 0);
}
#else
/* The driver sends so many bytes from got on; under the lock. */
static uint32_t sending;

/* The driver fills one while the handler reads the other. */
static uint8_t in[2][IN_BYTES];
static uint32_t next_in;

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
begin_sending(void)
{
	const k_spinlock_key_t key = k_spin_lock(&lock);

	transmit();
	k_spin_unlock(&lock, key);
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

static void	end_untold(struct k_timer *timer);

static K_TIMER_DEFINE(untold, end_untold, NULL);

static void
await_end(void)
{
	k_timer_start(&untold, K_MSEC(END_MS), K_NO_WAIT);
}

/*
 * The reception is over, and the driver never said so: behind some errors it waits for the
 * end of a receiver that is at rest already.  It lets a new one begin, and that one is ended
 * at once: only an end that the driver tells leaves nothing of the lost one behind.  Where
 * that is lost too the driver takes no other, and the watchdog's reset has to help.
 */
static void
end_untold(struct k_timer *timer)
{
	ARG_UNUSED(timer);
	if (!listen())
		k_panic();
	await_end();
	if (uart_rx_disable(console) != 0)
		k_panic();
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
	case UART_RX_STOPPED:
#ifndef SMLM_ZEPHYR_SEED_UNTOLD_END
		/* Seeded fault: without this, an end that is not told is for good. */
		await_end();
#endif
		break;
	case UART_RX_DISABLED:
		k_timer_stop(&untold);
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
	default:
		break;
	}
}

static bool
connect(void)
{
	return (uart_callback_set(console, serve, NULL) == 0 && listen());
}
#endif

/* ---- the console --------------------------------------------------------- */

/* The one opening, which no computer has made. */
#define	OPENING		1

const uint32_t smlm_zephyr_usb_repeat_ms = SMLM_SLOT_REPORT_INTERVAL_MS;

void
smlm_zephyr_usb_start(void)
{
	if (!device_is_ready(console) || !connect())
		k_panic();
}

uint32_t
smlm_zephyr_usb_opening(void)
{
	return (OPENING);
}

size_t
smlm_zephyr_usb_offer(uint32_t opening, const uint8_t *bytes, size_t count)
{
	const k_spinlock_key_t key = k_spin_lock(&lock);
	const uint32_t taken = opening == OPENING ?
	    (uint32_t)MIN(count, (size_t)(OUT_BYTES - (put - got))) : 0;

	for (uint32_t i = 0; i < taken; i++)
		out[put++ % OUT_BYTES] = bytes[i];
	k_spin_unlock(&lock, key);
	begin_sending();
	return (taken);
}
