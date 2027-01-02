/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Messages between boards over Zephyr's Bluetooth host: a second set of advertising,
 * whose longer packet has the message and is started once for each repeat, and the
 * receiver, which asks nobody anything.  The driver's thread makes every call; Zephyr
 * tells of a start's end and of what it heard in a thread of its own.
 */

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/kernel.h>
#include <zephyr/random/random.h>

#include "smlm_zephyr.h"

/*
 * Where Zephyr's own controller reserves the radio for a receiver that is on all the time,
 * a start finds no turn before the driver gives it up, and no message goes out.
 */
BUILD_ASSERT(!IS_ENABLED(CONFIG_BT_LL_SW_SPLIT) ||
    IS_ENABLED(CONFIG_BT_CTLR_SCAN_UNRESERVED), "a board that listens could send nothing");

static struct bt_le_ext_adv *set;

static void
sent(struct bt_le_ext_adv *which, struct bt_le_ext_adv_sent_info *info)
{
	ARG_UNUSED(which);
	smlm_zephyr_messages_sent(info->num_sent);
}

/*
 * One packet of 1 Mbit a second, which every Bluetooth of this form hears.  Zephyr is asked
 * for the board's own address, which each message then replaces: left to itself it would
 * draw another for each start, at the price of an order to the controller.  The interval is
 * between the starts of one that goes on, which none does.
 */
bool
smlm_zephyr_messages_begin(void)
{
	static const struct bt_le_ext_adv_cb calls = { .sent = sent };
	const struct bt_le_adv_param advertising = BT_LE_ADV_PARAM_INIT(
	    BT_LE_ADV_OPT_EXT_ADV | BT_LE_ADV_OPT_NO_2M | BT_LE_ADV_OPT_USE_IDENTITY,
	    BT_GAP_ADV_FAST_INT_MIN_1, BT_GAP_ADV_FAST_INT_MAX_1, NULL);

	bt_addr_le_t own;
	size_t count = 1;

	/* To a board with an address for everybody a set's own would be refused in silence. */
	bt_id_get(&own, &count);
	if (count == 0 || own.type != BT_ADDR_LE_RANDOM)
		return (false);
	smlm_zephyr_messages_begin_counting();
	return (bt_le_ext_adv_create(&advertising, &calls, &set) == 0);
}

/* Zephyr has no call for a set's address but the order itself. */
bool
smlm_zephyr_messages_hide(void)
{
	struct bt_hci_cp_le_set_adv_set_random_addr *order;
	struct net_buf *buffer;
	bt_addr_le_t drawn;
	uint8_t handle;

	if (bt_hci_get_adv_handle(set, &handle) != 0 || bt_addr_le_create_nrpa(&drawn) != 0)
		return (false);
	buffer = bt_hci_cmd_alloc(K_FOREVER);
	if (buffer == NULL)
		return (false);
	order = net_buf_add(buffer, sizeof(*order));
	order->handle = handle;
	bt_addr_copy(&order->bdaddr, &drawn.a);
	return (bt_hci_cmd_send_sync(BT_HCI_OP_LE_SET_ADV_SET_RANDOM_ADDR, buffer, NULL) == 0);
}

/* The data is one field, which Zephyr puts together again. */
bool
smlm_zephyr_messages_lay(const uint8_t *data, uint32_t bytes)
{
	const struct bt_data field = {
		.type = data[1],
		.data_len = (uint8_t)(bytes - 2),
		.data = &data[2],
	};

	return (bt_le_ext_adv_set_data(set, &field, 1, NULL, 0) == 0);
}

bool
smlm_zephyr_messages_start(void)
{
	static const struct bt_le_ext_adv_start_param once = { .num_events = 1 };

	return (bt_le_ext_adv_start(set, &once) == 0);
}

void
smlm_zephyr_messages_stop(void)
{
	(void)bt_le_ext_adv_stop(set);
}

/* A whole packet of the longer form, or one of the older, which has no message. */
static void
heard(const bt_addr_le_t *address, int8_t strength, uint8_t type,
    struct net_buf_simple *data)
{
	ARG_UNUSED(address);
	ARG_UNUSED(strength);
	if (type == BT_GAP_ADV_TYPE_EXT_ADV)
		smlm_zephyr_messages_heard(data->data, data->len);
	else
		smlm_zephyr_messages_heard_older();
}

bool
smlm_zephyr_messages_listen(uint16_t interval, uint16_t window)
{
	const struct bt_le_scan_param receiver = {
		.type = BT_LE_SCAN_TYPE_PASSIVE,
		.options = BT_LE_SCAN_OPT_NONE,
		.interval = interval,
		.window = window,
	};

	if (bt_le_scan_start(&receiver, heard) != 0)
		return (false);
	smlm_zephyr_messages_begin_turn();
	return (true);
}

bool
smlm_zephyr_messages_deaf(void)
{
	return (bt_le_scan_stop() == 0);
}

uint32_t
smlm_zephyr_messages_chance(void)
{
	return (sys_rand32_get());
}
