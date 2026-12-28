/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */


/* The radio beside a test that has no runner. */

#include <zephyr/kernel.h>

#ifdef CONFIG_BT
#include <zephyr/bluetooth/bluetooth.h>
#endif

#include "test_beacon.h"

void
smlm_test_beacon(void)
{
#ifdef CONFIG_BT
	static const struct bt_data advertisement[] = {
		BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME,
		    sizeof(CONFIG_BT_DEVICE_NAME) - 1),
	};
	const struct bt_le_adv_param every_20_ms = BT_LE_ADV_PARAM_INIT(
	    BT_LE_ADV_OPT_USE_IDENTITY, 32, 32, NULL);

	if (bt_enable(NULL) != 0 || bt_le_adv_start(&every_20_ms, advertisement,
	    ARRAY_SIZE(advertisement), NULL, 0) != 0)
		k_panic();
#endif
}
