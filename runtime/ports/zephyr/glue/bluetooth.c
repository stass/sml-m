/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio driver's thread and its calls of Zephyr's Bluetooth host, each of which
 * can wait for the controller: no other thread makes one.
 */

#include <errno.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/kernel.h>

#include "bluetooth_port.h"
#include "smlm_zephyr.h"

/* The fields of a packet, each of two bytes at least. */
#define	FIELDS_MOST	(BT_GAP_ADV_MAX_ADV_DATA_LEN / 2)

static K_SEM_DEFINE(work, 0, 1);

static void
bluetooth_thread(void *a, void *b, void *c)
{
	ARG_UNUSED(a);
	ARG_UNUSED(b);
	ARG_UNUSED(c);
	smlm_zephyr_bluetooth_main();
}

K_THREAD_DEFINE(smlmicro_bluetooth, CONFIG_SMLMICRO_BLUETOOTH_STACK_BYTES,
    bluetooth_thread, NULL, NULL, NULL, K_LOWEST_APPLICATION_THREAD_PRIO - 1, 0,
    SYS_FOREVER_MS);

void
smlm_zephyr_bluetooth_start(void)
{
#ifdef SMLM_ZEPHYR_SEED_ENGINE_ENABLES
	/* Seeded fault: the engine thread waits for Zephyr's host. */
	(void)bt_enable(NULL);
#endif
	k_thread_start(smlmicro_bluetooth);
}

/*
 * The engine's thread, those in which Zephyr's host calls back and the driver's are
 * all threads of one core, so holding the scheduler keeps each from the others.
 */
void
smlm_bluetooth_lock(void)
{
	k_sched_lock();
}

void
smlm_bluetooth_unlock(void)
{
	k_sched_unlock();
}

void
smlm_bluetooth_wake(void)
{
	k_sem_give(&work);
}

uint64_t
smlm_zephyr_uptime_ms(void)
{
	return ((uint64_t)k_uptime_get());
}

void
smlm_zephyr_bluetooth_wait(uint64_t until_ms)
{
	(void)k_sem_take(&work, until_ms == UINT64_MAX ? K_FOREVER :
	    K_TIMEOUT_ABS_MS((int64_t)until_ms));
}

/* Zephyr keeps an address with its last byte first. */
bool
smlm_zephyr_bluetooth_enable(uint8_t address_end[2])
{
	bt_addr_le_t address;
	size_t count = 1;

	if (bt_enable(NULL) != 0)
		return (false);
	bt_id_get(&address, &count);
	if (count == 0)
		return (false);
	address_end[0] = address.a.val[1];
	address_end[1] = address.a.val[0];
	return (true);
}

/* The fields of a packet, which Zephyr puts together again. */
static size_t
fields_of(const uint8_t *packet, uint32_t bytes, struct bt_data *fields)
{
	size_t count = 0;

	for (uint32_t at = 0; at < bytes; at += 1u + packet[at]) {
		fields[count].type = packet[at + 1];
		fields[count].data_len = packet[at] - 1;
		fields[count].data = &packet[at + 2];
		count++;
	}
	return (count);
}

/*
 * Without the identity option an advertisement to which nobody can connect goes out
 * under an address drawn anew at each start.
 */
#ifndef SMLM_ZEPHYR_SEED_DRAWN_ADDRESS
#define	OPTIONS	BT_LE_ADV_OPT_USE_IDENTITY
#else
#define	OPTIONS	0
#endif

/*
 * Zephyr itself tells whether the board advertises: a call for the data of one that
 * does not is refused with EAGAIN and with nothing changed.
 */
bool
smlm_zephyr_bluetooth_advertise(const smlm_zephyr_advertising_t *update)
{
	const struct bt_le_adv_param advertising = BT_LE_ADV_PARAM_INIT(
	    OPTIONS | (update->connectable ? BT_LE_ADV_OPT_CONN :
	    BT_LE_ADV_OPT_SCANNABLE), update->interval_least,
	    update->interval_most, NULL);
	struct bt_data packet[FIELDS_MOST], answer[FIELDS_MOST];
	size_t packet_fields = fields_of(update->advertisement,
	    update->advertisement_bytes, packet);
	size_t answer_fields = fields_of(update->scan_answer,
	    update->scan_answer_bytes, answer);
	int error;

#ifdef SMLM_ZEPHYR_SEED_HOLDS
	/* Seeded fault: every other thread is kept out while Zephyr waits. */
	k_sched_lock();
#endif
	error = bt_le_adv_update_data(packet, packet_fields, answer,
	    answer_fields);
	if (error == -EAGAIN)
		error = bt_le_adv_start(&advertising, packet, packet_fields,
		    answer, answer_fields);
	return (error == 0);
}
