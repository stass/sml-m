/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The console that only sends, over a driver that is not there and does as that of the
 * ESP32-S3's USB port: it calls back from within the call that asks it to send, takes a
 * packet of at most 64 bytes, and has room again once the computer fetched it.  A computer
 * hands the bytes on at a packet that is not full.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fake_uart.h"
#include "smlm_zephyr_ready.h"

#define	CHECK(condition)	check((condition), #condition, __LINE__)

enum { PACKET = 64, BUFFER = 512 };

const struct device	smlm_fake_console;

static uart_irq_callback_user_data_t serve;
static bool spinning, masked, asked;
static uint32_t rings;
/* The packet that waits for the computer, if one does. */
static bool waits;
static char packet[PACKET];
static size_t packet_bytes;
/* What the computer fetched, and how much of it a program there has. */
static char fetched[4096];
static size_t fetched_bytes, handed_on;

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
	lock->held = spinning = true;
	return ((k_spinlock_key_t){ 0 });
}

void
k_spin_unlock(struct k_spinlock *lock, k_spinlock_key_t key)
{
	(void)key;
	CHECK(lock->held);
	lock->held = spinning = false;
}

unsigned int
irq_lock(void)
{
	const unsigned int before = masked;

	masked = true;
	return (before);
}

void
irq_unlock(unsigned int key)
{
	masked = key != 0;
}

void
k_panic(void)
{
	check(false, "a panic", __LINE__);
	abort();
}

void
smlm_zephyr_doorbell_ring(void)
{
	rings++;
}

/* ---- the driver ---------------------------------------------------------- */

bool
device_is_ready(const struct device *device)
{
	return (device == &smlm_fake_console);
}

int
uart_irq_callback_user_data_set(const struct device *device,
    uart_irq_callback_user_data_t callback, void *context)
{
	(void)device;
	(void)context;
	serve = callback;
	return (0);
}

void
uart_irq_tx_enable(const struct device *device)
{
	CHECK(!spinning && masked);
	asked = true;
	serve(device, NULL);
}

void
uart_irq_tx_disable(const struct device *device)
{
	(void)device;
	asked = false;
}

int
uart_irq_tx_ready(const struct device *device)
{
	(void)device;
	return (asked && !waits);
}

int
uart_irq_update(const struct device *device)
{
	(void)device;
	return (1);
}

int
uart_fifo_fill(const struct device *device, const uint8_t *bytes, int count)
{
	const size_t taken = MIN((size_t)count, (size_t)PACKET);

	(void)device;
	CHECK(!waits);
	memcpy(packet, bytes, taken);
	packet_bytes = taken;
	waits = true;
	return ((int)taken);
}

/* The computer fetches what waits, until nothing does. */
static void
fetch(void)
{
	while (waits) {
		CHECK(fetched_bytes + packet_bytes <= sizeof(fetched));
		memcpy(fetched + fetched_bytes, packet, packet_bytes);
		fetched_bytes += packet_bytes;
		if (packet_bytes < PACKET)
			handed_on = fetched_bytes;
		waits = false;
		if (asked)
			serve(&smlm_fake_console, NULL);
	}
}

/* ---- the cases ------------------------------------------------------------ */

static char said[4096];
static size_t said_bytes;

/* Offers count bytes, no two near ones alike, and gives how many were taken. */
static size_t
say(size_t count)
{
	size_t taken;

	for (size_t i = 0; i < count; i++)
		said[said_bytes + i] = (char)((said_bytes + i) % 251);
	taken = smlm_zephyr_usb_offer(1, (const uint8_t *)said + said_bytes, count);
	said_bytes += taken;
	return (taken);
}

static void
everything_arrives(void)
{
	fetch();
	CHECK(handed_on == said_bytes);
	CHECK(memcmp(fetched, said, said_bytes) == 0);
}

/* Nobody reads the port: the console fills up, and then the doorbell stays silent. */
static void
nobody_reads(void)
{
	const size_t before = said_bytes;

	while (say(100) == 100)
		;
	(void)say(BUFFER);
	CHECK(said_bytes == before + PACKET + BUFFER);
	rings = 0;
	for (int i = 0; i < 10; i++)
		CHECK(say(100) == 0);
	CHECK(rings == 0);
	fetch();
	CHECK(rings != 0);
	everything_arrives();
}

/* Of each length, a full packet and the end of the buffer among them. */
static void
each_length_arrives(void)
{
	static const size_t lengths[] = { 1, 63, 64, 65, 128, 300, 512, 192, 7 };

	for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); i++) {
		CHECK(say(lengths[i]) == lengths[i]);
		everything_arrives();
	}
}

int
main(void)
{
	smlm_zephyr_usb_start();
	CHECK(smlm_zephyr_usb_offer(2, (const uint8_t *)"x", 1) == 0);
	each_length_arrives();
	nobody_reads();
	each_length_arrives();
	return (0);
}
