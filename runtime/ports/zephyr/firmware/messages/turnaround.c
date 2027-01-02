/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * How late the controller's interrupt is done behind a packet that the board listens
 * after (test_message_pad.h), beside an advertisement that a phone can connect to.
 * Messages are sent and heard without such a turn, so they alone have none.
 */

#include <soc.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/kernel.h>

#include "hal/ccm.h"
#include "hal/radio.h"
#include "util/memq.h"

#include "pdu_df.h"
#include "lll/pdu_vendor.h"
#include "pdu.h"

#include "test_message_pad.h"

static atomic_t latest, refused;

/*
 * The controller asks this in its interrupt, once it has told the radio where to
 * receive, and stops the firmware where the radio was ready before.  Its timer counts
 * from the packet's end on one chip and from the first packet's start on another, where
 * it keeps the moment of the end.
 */
uint32_t	__real_radio_is_ready(void);
uint32_t	__wrap_radio_is_ready(void);

uint32_t
__wrap_radio_is_ready(void)
{
	const uint32_t ready = __real_radio_is_ready();
	atomic_val_t us;

	radio_tmr_sample();
	us = (atomic_val_t)(radio_tmr_sample_get() - radio_tmr_tifs_base_get());
	if (us > atomic_get(&latest))
		(void)atomic_set(&latest, us);
	return (ready);
}

uint32_t
smlm_test_turn_us(void)
{
	return ((uint32_t)atomic_get(&latest));
}

/* As the controller sets the timer that starts the receiver. */
uint32_t
smlm_test_turn_most_us(void)
{
	return (EVENT_IFS_US - radio_tx_chain_delay_get(BIT(0), 0) -
	    (EVENT_CLOCK_JITTER_US << 1));
}

static void
offer(struct k_work *work)
{
	const struct bt_le_adv_param often = BT_LE_ADV_PARAM_INIT(
	    BT_LE_ADV_OPT_CONN | BT_LE_ADV_OPT_USE_IDENTITY, BT_GAP_ADV_FAST_INT_MIN_1,
	    BT_GAP_ADV_FAST_INT_MAX_1, NULL);
	static const char name[] = "SML-M hearts";
	const struct bt_data fields[] = {
		BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
		BT_DATA(BT_DATA_NAME_COMPLETE, name, sizeof(name) - 1),
	};

	ARG_UNUSED(work);
	if (bt_le_adv_stop() != 0 || bt_le_adv_start(&often, fields, ARRAY_SIZE(fields),
	    NULL, 0) != 0)
		(void)atomic_set(&refused, 1);
}

static K_WORK_DEFINE(offering, offer);

bool
smlm_test_offer_refused(void)
{
	return (atomic_clear(&refused) != 0);
}

void
smlm_test_offer(void)
{
	(void)k_work_submit(&offering);
}
