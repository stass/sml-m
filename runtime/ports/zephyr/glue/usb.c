/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The console as a USB serial device of the firmware's own, over Zephyr's USB
 * stack and its class for one.  The class calls back in a thread of the kernel's,
 * above the engine's, and lets its buffers be used in that call alone; so what
 * goes out waits in a buffer here.  The buffer belongs to one opening: what is left
 * in it when that ends is dropped, but not what the class has.
 */

#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/usb/usbd.h>

#include "smlm_zephyr_ready.h"

#define	CONSOLE		DT_NODELABEL(smlm_console)
#define	OUT_BYTES	512
#define	PIECE_BYTES	64
#define	RETRY		K_MSEC(10)

/*
 * The speed that asks for the board's loader, as on Arduino's boards, and the time
 * in which the computer gets its answer and closes the port.
 */
#define	LOADER_SPEED	1200
#define	ANSWER_TIME	K_MSEC(200)

/* The most that a computer's port gives an unconfigured device, in 2 mA. */
#define	MOST_POWER	50

/* The class numbers its devices in the devicetree's order. */
BUILD_ASSERT(DT_NUM_INST_STATUS_OKAY(zephyr_cdc_acm_uart) == 1,
    "cdc_acm_0 is the console only where no other USB serial device is");

static const struct device *const console = DEVICE_DT_GET(CONSOLE);

USBD_DEVICE_DEFINE(smlm_usb, DEVICE_DT_GET(DT_NODELABEL(zephyr_udc0)),
    CONFIG_SMLMICRO_USB_VENDOR, CONFIG_SMLMICRO_USB_PRODUCT);
USBD_DESC_LANG_DEFINE(smlm_usb_language);
USBD_DESC_MANUFACTURER_DEFINE(smlm_usb_maker, "SMLMicro");
USBD_DESC_PRODUCT_DEFINE(smlm_usb_product, "SMLMicro " CONFIG_BOARD);
USBD_DESC_CONFIG_DEFINE(smlm_usb_configuration_name, "Console");
USBD_CONFIGURATION_DEFINE(smlm_usb_configuration, 0, MOST_POWER,
    &smlm_usb_configuration_name);

BUILD_ASSERT(IS_POWER_OF_TWO(OUT_BYTES), "the counts of out may wrap");

/*
 * What the class's thread and the engine's share, under the lock.  put and got
 * count the bytes that went into out and left it.
 */
static struct k_spinlock lock;
static uint8_t out[OUT_BYTES];
static uint32_t put, got;
static uint32_t openings;
static bool is_open;

/* ---- the class's calls --------------------------------------------------- */

static void
receive(void)
{
	uint8_t bytes[PIECE_BYTES];
	int count;

	while ((count = uart_fifo_read(console, bytes, sizeof(bytes))) > 0)
		smlm_zephyr_usb_received(bytes, (size_t)count);
}

/* Sends on what waits, unless the computer sleeps: the class then takes nothing. */
static void
follow_output(void)
{
	const k_spinlock_key_t key = k_spin_lock(&lock);
	const bool waits = put != got;

	k_spin_unlock(&lock, key);
	if (waits)
		uart_irq_tx_enable(console);
}

static void
try_again(struct k_work *work)
{
	ARG_UNUSED(work);
#ifndef SMLM_ZEPHYR_SEED_ASKS_NO_MORE
	/* Seeded fault: without this, what waits is never sent. */
	follow_output();
#endif
}

static K_WORK_DELAYABLE_DEFINE(retry, try_again);

/*
 * The class says that it has room and takes nothing in two states: while the
 * bus is suspended, and while its own buffer is full and not sent, as in the
 * first moments of a connection and after a suspension.  It is not asked on in
 * either, since it would call for ever, above the engine.  The first ends in a
 * message; of the second the class is told to send, by a byte that it has no room
 * for and drops, and asked again a little later.
 */
static void
wait_for_room(void)
{
#ifndef SMLM_ZEPHYR_SEED_ASKS_ON
	/* Seeded fault: without this, it is asked on. */
	uart_irq_tx_disable(console);
#endif
	if (usbd_is_suspended(&smlm_usb))
		return;
	uart_poll_out(console, '\n');
	(void)k_work_schedule(&retry, RETRY);
}

/*
 * The class sends nothing by itself after a suspension.  What waits here takes its
 * bytes along; behind the last line an empty one does.
 */
static void
resume_output(void)
{
	const k_spinlock_key_t key = k_spin_lock(&lock);
	const bool at_end = is_open && put == got && put != 0 &&
	    out[(put - 1) % OUT_BYTES] == '\n';

	k_spin_unlock(&lock, key);
	if (at_end)
		uart_poll_out(console, '\n');
	else
		follow_output();
}

/* Hands the class a piece, outside the lock, since the class may wait. */
static void
transmit(void)
{
	uint8_t piece[PIECE_BYTES];
	k_spinlock_key_t key = k_spin_lock(&lock);
	const uint32_t of = openings;
	const uint32_t count = MIN(put - got, PIECE_BYTES);
	int taken = 0;
	bool done;

	for (uint32_t i = 0; i < count; i++)
		piece[i] = out[(got + i) % OUT_BYTES];
	k_spin_unlock(&lock, key);
	if (count != 0 && !usbd_is_suspended(&smlm_usb))
		taken = uart_fifo_fill(console, piece, (int)count);
	key = k_spin_lock(&lock);
	/* What the end of an opening dropped is not there to count. */
	if (taken > 0 && is_open && of == openings)
		got += (uint32_t)taken;
	done = put == got;
	if (done)
		uart_irq_tx_disable(console);
	k_spin_unlock(&lock, key);
	if (taken > 0)
		smlm_zephyr_doorbell_ring();
	else if (!done)
		wait_for_room();
}

static void
serve(const struct device *device, void *context)
{
	ARG_UNUSED(context);
	for (;;) {
		uart_irq_update(device);
		if (uart_irq_is_pending(device) <= 0)
			return;
		if (uart_irq_rx_ready(device) > 0)
			receive();
		if (uart_irq_tx_ready(device) > 0)
			transmit();
	}
}

/*
 * The console is open while a program on the computer holds DTR.  Each message
 * that says so is an opening: a system may leave DTR held when a program closes the
 * port, and then says it again for the next.
 */
static void
follow_line(void)
{
	uint32_t held = 0;
	k_spinlock_key_t key;

	(void)uart_line_ctrl_get(console, UART_LINE_CTRL_DTR, &held);
	key = k_spin_lock(&lock);
#ifdef SMLM_ZEPHYR_SEED_HELD_LINE
	/* Seeded fault: a line that stayed held opens the console once. */
	if (held != 0 && !is_open)
#else
	if (held != 0)
#endif
		openings = openings == UINT32_MAX ? 1 : openings + 1;
	got = put;
	is_open = held != 0;
	k_spin_unlock(&lock, key);
	smlm_zephyr_doorbell_ring();
}

static void
close_line(void)
{
	const k_spinlock_key_t key = k_spin_lock(&lock);

	is_open = false;
	got = put;
	k_spin_unlock(&lock, key);
	smlm_zephyr_doorbell_ring();
}

static void
open_loader(struct k_work *work)
{
	ARG_UNUSED(work);
	smlm_zephyr_open_loader();
}

static K_WORK_DELAYABLE_DEFINE(loader_opening, open_loader);

/*
 * The port's closing is not waited for, since a system may leave DTR held, and a
 * speed that is set after this one takes nothing back.
 */
static void
follow_speed(void)
{
	uint32_t speed = 0;

	(void)uart_line_ctrl_get(console, UART_LINE_CTRL_BAUD_RATE, &speed);
#ifndef SMLM_ZEPHYR_SEED_ANY_SPEED
	/* Seeded fault: without this, any speed asks for the loader. */
	if (speed != LOADER_SPEED)
		return;
#endif
	(void)k_work_schedule(&loader_opening, ANSWER_TIME);
}

static void
hear(struct usbd_context *const usb, const struct usbd_msg *const message)
{
	switch (message->type) {
	case USBD_MSG_VBUS_READY:
		(void)usbd_enable(usb);
		break;
	case USBD_MSG_VBUS_REMOVED:
		(void)usbd_disable(usb);
		close_line();
		break;
	case USBD_MSG_RESET:
		close_line();
		break;
	case USBD_MSG_RESUME:
		resume_output();
		break;
	case USBD_MSG_CDC_ACM_LINE_CODING:
		follow_speed();
		break;
	case USBD_MSG_CDC_ACM_CONTROL_LINE_STATE:
		follow_line();
		break;
	case USBD_MSG_SUSPEND:	/* transmit() asks when it matters */
	default:
		break;
	}
}

/* ---- the console --------------------------------------------------------- */

static bool
bring_up(void)
{
	if (!device_is_ready(console) ||
	    uart_irq_callback_user_data_set(console, serve, NULL) != 0)
		return (false);
	uart_irq_rx_enable(console);
	return (usbd_add_descriptor(&smlm_usb, &smlm_usb_language) == 0 &&
	    usbd_add_descriptor(&smlm_usb, &smlm_usb_maker) == 0 &&
	    usbd_add_descriptor(&smlm_usb, &smlm_usb_product) == 0 &&
	    usbd_add_configuration(&smlm_usb, USBD_SPEED_FS,
	    &smlm_usb_configuration) == 0 &&
	    usbd_register_class(&smlm_usb, "cdc_acm_0", USBD_SPEED_FS, 1) == 0 &&
	    usbd_device_set_code_triple(&smlm_usb, USBD_SPEED_FS,
	    USB_BCC_MISCELLANEOUS, 0x02, 0x01) == 0 &&
	    usbd_msg_register_cb(&smlm_usb, hear) == 0 &&
	    usbd_init(&smlm_usb) == 0 &&
	    (usbd_can_detect_vbus(&smlm_usb) || usbd_enable(&smlm_usb) == 0));
}

/*
 * The stack is built on the kernel's own thread, for what it takes of a thread's
 * stack.  Without it nobody can load a program, so the board starts anew.
 */
static void
start(struct k_work *work)
{
	ARG_UNUSED(work);
	if (!bring_up())
		k_panic();
}

static K_WORK_DEFINE(starting, start);

const uint32_t smlm_zephyr_usb_repeat_ms = 0;

void
smlm_zephyr_usb_start(void)
{
	(void)k_work_submit(&starting);
}

uint32_t
smlm_zephyr_usb_opening(void)
{
	const k_spinlock_key_t key = k_spin_lock(&lock);
	const uint32_t opening = is_open ? openings : 0;

	k_spin_unlock(&lock, key);
	return (opening);
}

size_t
smlm_zephyr_usb_offer(uint32_t opening, const uint8_t *bytes, size_t count)
{
	const k_spinlock_key_t key = k_spin_lock(&lock);
	const uint32_t taken = is_open && opening == openings ?
	    (uint32_t)MIN(count, (size_t)(OUT_BYTES - (put - got))) : 0;

	for (uint32_t i = 0; i < taken; i++)
		out[put++ % OUT_BYTES] = bytes[i];
	k_spin_unlock(&lock, key);
	if (taken != 0)
		uart_irq_tx_enable(console);
	return (taken);
}
