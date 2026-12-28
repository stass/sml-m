/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The radio beside the test of timed pulses (test_pulse_pad.h). */

#include <zephyr/kernel.h>

#ifdef CONFIG_BT
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#endif

#include "test_pulse_pad.h"

#ifdef CONFIG_BT
static volatile uint32_t interval, ends;

static const struct bt_data advertisement[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
	BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME,
	    sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

static void
advertise(struct k_work *work)
{
	const struct bt_le_adv_param every_20_ms = BT_LE_ADV_PARAM_INIT(
	    BT_LE_ADV_OPT_CONN | BT_LE_ADV_OPT_USE_IDENTITY, 32, 32, NULL);

	ARG_UNUSED(work);
	if (bt_le_adv_start(&every_20_ms, advertisement, ARRAY_SIZE(advertisement), NULL,
	    0) != 0)
		k_panic();
}

static K_WORK_DEFINE(advertising, advertise);

static void
note_interval(struct bt_conn *connection)
{
	struct bt_conn_info info;

	if (bt_conn_get_info(connection, &info) == 0)
		interval = info.le.interval_us;
}

static void
connected(struct bt_conn *connection, uint8_t error)
{
	if (error == 0)
		note_interval(connection);
}

static void
updated(struct bt_conn *connection, uint16_t units, uint16_t latency, uint16_t timeout)
{
	ARG_UNUSED(units);
	ARG_UNUSED(latency);
	ARG_UNUSED(timeout);
	note_interval(connection);
}

static void
disconnected(struct bt_conn *connection, uint8_t reason)
{
	ARG_UNUSED(connection);
	ARG_UNUSED(reason);
	interval = 0;
	ends = ends + 1;
}

/* The connection's memory is free again, and with it the place for the next. */
static void
recycled(void)
{
	(void)k_work_submit(&advertising);
}

BT_CONN_CB_DEFINE(callbacks) = {
	.connected = connected,
	.disconnected = disconnected,
	.le_param_updated = updated,
	.recycled = recycled,
};
#endif

bool
smlm_test_radio_on(void)
{
#ifdef CONFIG_BT
	if (bt_enable(NULL) != 0)
		k_panic();
	(void)k_work_submit(&advertising);
	return (true);
#else
	return (false);
#endif
}

smlm_test_radio_t
smlm_test_radio_now(void)
{
#ifdef CONFIG_BT
	return ((smlm_test_radio_t){ .interval = interval, .ends = ends });
#else
	return ((smlm_test_radio_t){ 0 });
#endif
}
