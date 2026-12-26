/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The console over USB (glue/usb.c) on a host, over a stand-in for Zephyr's
 * class.  It calls back for as long as it is asked to and says that it has room.
 * It fills one packet and sends it when it is full or a callback has filled it;
 * but it sends an empty packet first, and the next one a tenth of a second after
 * the computer read that; and nothing while the bus is suspended, nor by itself
 * once it resumes.  A computer opens the console, leaves the line held, sleeps,
 * reads late, and asks for the board's loader.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fake_usb.h"
#include "smlm_zephyr_ready.h"

enum {
	PACKET = 64, PACKETS = 15, FIRST_MS = 100, MOST_CALLS = 1000,
	MOST_WORK = 2, ANSWER_MS = 100
};

const struct device	smlm_fake_console;

/* The class. */
static uart_irq_callback_user_data_t	call;
static usbd_msg_cb_t	tell;
static struct usbd_context	*usb;
static bool		enabled, suspended, sends, receives, dtr;
static bool		can_send, can_receive;
static char		packet[PACKET];
static size_t		filled;
static uint32_t		under_way;	/* packets that the computer has not read */
static bool		begun;		/* it has read the empty one */
static bool		altered;
static int		flush_in = -1;	/* milliseconds, or never */
static struct k_work_delayable	*works[MOST_WORK];
static uint32_t		baud_set = 115200;
static uint32_t		updates;
static const char	*typed = "";

/* The computer, and the firmware. */
static char		sent[2048];
static size_t		sent_count;
static char		heard[64];
static uint32_t		rings;
static uint32_t		loader_openings;

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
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

int
k_work_submit(struct k_work *work)
{
	work->handler(work);
	return (1);
}

void
k_panic(void)
{
	check(false, "a panic", __LINE__);
	abort();
}

bool
device_is_ready(const struct device *device)
{
	return (device == &smlm_fake_console);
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

void
smlm_zephyr_open_loader(void)
{
	loader_openings++;
}

/* Work that waits already keeps its time. */
int
k_work_schedule(struct k_work_delayable *work, int ms)
{
	size_t i = 0;

	if (work->waits)
		return (0);
	while (i < MOST_WORK && works[i] != NULL && works[i] != work)
		i++;
	CHECK(i < MOST_WORK);
	works[i] = work;
	work->ms = ms;
	work->waits = true;
	return (1);
}

/* ---- the class ----------------------------------------------------------- */

/* The room that it says it has, whether or not its packet is full. */
static size_t
room_told(void)
{
	return (begun ? PACKET * (size_t)(PACKETS - under_way) :
	    PACKET - filled);
}

/* Sends the packet as it is, or first of all an empty one. */
static void
flush(void)
{
	if (!enabled || suspended)
		return;
	if (!begun) {
		under_way = 1;
		return;
	}
	if (filled == 0 || under_way == PACKETS)
		return;
	CHECK(sent_count + filled < sizeof(sent));
	memcpy(sent + sent_count, packet, filled);
	sent_count += filled;
	filled = 0;
	under_way++;
}

int
uart_irq_callback_user_data_set(const struct device *device,
    uart_irq_callback_user_data_t callback, void *context)
{
	(void)device;
	(void)context;
	call = callback;
	return (0);
}

void
uart_irq_rx_enable(const struct device *device)
{
	(void)device;
	receives = true;
}

void
uart_irq_tx_enable(const struct device *device)
{
	(void)device;
	sends = true;
}

void
uart_irq_tx_disable(const struct device *device)
{
	(void)device;
	sends = false;
	can_send = false;
}

void
uart_irq_update(const struct device *device)
{
	(void)device;
	check(++updates < MOST_CALLS, "a callback without end", __LINE__);
	can_send = sends && room_told() != 0;
	can_receive = receives && typed[0] != '\0';
}

int
uart_irq_is_pending(const struct device *device)
{
	(void)device;
	return (can_send || can_receive);
}

int
uart_irq_rx_ready(const struct device *device)
{
	(void)device;
	return (can_receive);
}

int
uart_irq_tx_ready(const struct device *device)
{
	(void)device;
	return (can_send ? (int)room_told() : 0);
}

int
uart_fifo_read(const struct device *device, uint8_t *bytes, int room)
{
	const size_t count = strlen(typed) < (size_t)room ? strlen(typed) :
	    (size_t)room;

	(void)device;
	memcpy(bytes, typed, count);
	typed += count;
	return ((int)count);
}

int
uart_fifo_fill(const struct device *device, const uint8_t *bytes, int count)
{
	int taken = 0;

	(void)device;
	while (taken < count && filled < PACKET) {
		packet[filled++] = (char)bytes[taken++];
		if (begun && filled == PACKET)
			flush();
	}
	altered |= taken != 0;
	return (taken);
}

void
uart_poll_out(const struct device *device, unsigned char byte)
{
	(void)device;
	if (filled < PACKET)
		packet[filled++] = (char)byte;
	if (begun)
		flush_in = 1;
}

int
uart_line_ctrl_get(const struct device *device, uint32_t what, uint32_t *value)
{
	(void)device;
	CHECK(what == UART_LINE_CTRL_DTR || what == UART_LINE_CTRL_BAUD_RATE);
	*value = what == UART_LINE_CTRL_DTR ? dtr : baud_set;
	return (0);
}

int
usbd_add_descriptor(struct usbd_context *of, struct usbd_part *part)
{
	(void)part;
	usb = of;
	return (0);
}

int
usbd_add_configuration(struct usbd_context *of, int speed,
    struct usbd_part *part)
{
	(void)of;
	(void)part;
	return (speed);
}

int
usbd_register_class(struct usbd_context *of, const char *name, int speed,
    int configuration)
{
	(void)of;
	(void)name;
	return (speed != USBD_SPEED_FS || configuration != 1);
}

int
usbd_device_set_code_triple(struct usbd_context *of, int speed, int class,
    int subclass, int protocol)
{
	(void)of;
	(void)subclass;
	(void)protocol;
	return (speed != USBD_SPEED_FS || class != USB_BCC_MISCELLANEOUS);
}

int
usbd_msg_register_cb(struct usbd_context *of, usbd_msg_cb_t callback)
{
	(void)of;
	tell = callback;
	return (0);
}

int
usbd_init(struct usbd_context *of)
{
	(void)of;
	return (tell == NULL);
}

int
usbd_enable(struct usbd_context *of)
{
	(void)of;
	enabled = true;
	return (0);
}

int
usbd_disable(struct usbd_context *of)
{
	(void)of;
	enabled = false;
	return (0);
}

bool
usbd_can_detect_vbus(struct usbd_context *of)
{
	(void)of;
	return (true);
}

bool
usbd_is_suspended(struct usbd_context *of)
{
	(void)of;
	return (suspended);
}

/* The class's thread runs until it has nothing to call for. */
static void
run(void)
{
	updates = 0;
	do {
		altered = false;
		if (sends || receives)
			call(&smlm_fake_console, NULL);
		if (altered && under_way == 0)
			flush();
	} while ((sends && room_told() != 0) || typed[0] != '\0');
}

static void
pass(int ms)
{
	for (; ms > 0; ms--) {
		if (flush_in >= 0 && flush_in-- == 0)
			flush();
		for (size_t i = 0; i < MOST_WORK && works[i] != NULL; i++) {
			if (!works[i]->waits || works[i]->ms-- != 0)
				continue;
			works[i]->waits = false;
			works[i]->work.handler(&works[i]->work);
			run();
		}
	}
}

static void
message(enum usbd_msg_type type)
{
	const struct usbd_msg told = { .type = type };

	tell(usb, &told);
	run();
}

static void
line_state(bool now)
{
	dtr = now;
	message(USBD_MSG_CDC_ACM_CONTROL_LINE_STATE);
}

static void
set_speed(uint32_t baud)
{
	baud_set = baud;
	message(USBD_MSG_CDC_ACM_LINE_CODING);
}

/* The computer reads for a second. */
static void
read_all(void)
{
	for (int i = 0; i < 1000; i++) {
		if (under_way != 0 && !suspended) {
			under_way = 0;
			if (!begun)
				flush_in = FIRST_MS;
			else
				flush();
			begun = true;
			run();
		}
		pass(1);
	}
}

static bool
got_only(const char *text)
{
	const bool same = sent_count == strlen(text) &&
	    memcmp(sent, text, sent_count) == 0;

	sent_count = 0;
	return (same);
}

static size_t
offer(uint32_t opening, const char *text)
{
	return (smlm_zephyr_usb_offer(opening, (const uint8_t *)text,
	    strlen(text)));
}

/* ---- the cases ----------------------------------------------------------- */

int
main(void)
{
	char much[401], twice[803];
	size_t taken;

	memset(much, 'm', sizeof(much) - 1);
	much[sizeof(much) - 2] = '\n';
	much[sizeof(much) - 1] = '\0';

	smlm_zephyr_usb_start();
	CHECK(!enabled);
	message(USBD_MSG_VBUS_READY);
	flush();
	CHECK(enabled && smlm_zephyr_usb_opening() == 0);
	CHECK(offer(0, "nobody") == 0 && offer(1, "nobody") == 0);

	/* More than a packet before the computer reads for the first time. */
	rings = 0;
	line_state(true);
	CHECK(smlm_zephyr_usb_opening() == 1 && rings != 0);
	CHECK(offer(1, much) == strlen(much));
	run();
	CHECK(sent_count == 0);
	read_all();
	CHECK(got_only(much));
	typed = "a line for the board\n";
	run();
	CHECK(strcmp(heard, "a line for the board\n") == 0);
	puts("a console that is opened, read and written");

	/* A system that leaves the line held says it again for the next program. */
	CHECK(offer(1, "never read\n") == 11);
	line_state(true);
	CHECK(smlm_zephyr_usb_opening() == 2);
	CHECK(offer(1, "late") == 0 && offer(2, "two\n") == 4);
	run();
	read_all();
	CHECK(got_only("two\n"));
	puts("a console that is opened again");

	/* The computer sleeps, and then output comes. */
	message(USBD_MSG_SUSPEND);
	suspended = true;
	taken = offer(2, much);
	CHECK(taken == strlen(much));
	run();
	pass(1000);
	CHECK(sent_count == 0);
	suspended = false;
	message(USBD_MSG_RESUME);
	read_all();
	CHECK(got_only(much));

	/* It sleeps while the class has a packet, full or in part, to send. */
	suspended = true;
	CHECK(uart_fifo_fill(&smlm_fake_console, (const uint8_t *)much,
	    PACKET) == PACKET);
	CHECK(offer(2, much + PACKET) == strlen(much) - PACKET);
	run();
	suspended = false;
	message(USBD_MSG_RESUME);
	read_all();
	CHECK(got_only(much));
	suspended = true;
	CHECK(uart_fifo_fill(&smlm_fake_console, (const uint8_t *)"end\n",
	    4) == 4);
	suspended = false;
	message(USBD_MSG_RESUME);
	read_all();
	CHECK(got_only("end\n\n"));
	(void)snprintf(twice, sizeof(twice), "%s%s", much, "awake\n");
	CHECK(offer(2, twice) == strlen(twice));
	run();
	read_all();
	CHECK(got_only(twice));
	puts("a computer that sleeps");

	rings = 0;
	CHECK(offer(2, "for nobody\n") == 11);
	line_state(false);
	CHECK(smlm_zephyr_usb_opening() == 0 && rings != 0);
	read_all();
	line_state(true);
	CHECK(smlm_zephyr_usb_opening() == 3 && sent_count == 0);
	message(USBD_MSG_RESET);
	CHECK(smlm_zephyr_usb_opening() == 0);
	line_state(true);
	message(USBD_MSG_VBUS_REMOVED);
	CHECK(!enabled && smlm_zephyr_usb_opening() == 0);
	puts("a console that is closed, and a bus that goes");

	/* The speeds of terminal programs, and a neighbor of the one that asks. */
	message(USBD_MSG_VBUS_READY);
	line_state(true);
	set_speed(115200);
	set_speed(9600);
	set_speed(1201);
	pass(1000);
	CHECK(loader_openings == 0);

	/* It has its answers first, and the line may stay held. */
	set_speed(1200);
	pass(ANSWER_MS);
	CHECK(loader_openings == 0);
	pass(1000);
	CHECK(loader_openings == 1);
	puts("a computer that asks for the board's loader");
	return (0);
}
