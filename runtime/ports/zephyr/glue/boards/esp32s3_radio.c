/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The ESP32-S3's radio: the board's address.  The chip's eFuses hold one of those that are
 * given out to makers, and Zephyr's host would take that for its own.  A set of advertising
 * under such an address cannot have another for each message, so the host is given one before
 * it starts: the same bytes, marked as an address that a board drew for itself.
 */

#include <errno.h>
#include <esp_mac.h>
#include <zephyr/bluetooth/bluetooth.h>

#include "smlm_zephyr.h"

bool
smlm_zephyr_bluetooth_identity(void)
{
	bt_addr_le_t own = { .type = BT_ADDR_LE_RANDOM };
	uint8_t given[BT_ADDR_SIZE];
	int created;

	if (esp_read_mac(given, ESP_MAC_BT) != ESP_OK)
		return (false);
	/* Zephyr keeps an address with its last byte first. */
	for (uint32_t i = 0; i < sizeof(given); i++)
		own.a.val[i] = given[sizeof(given) - 1 - i];
	BT_ADDR_SET_STATIC(&own.a);
	created = bt_id_create(&own, NULL);
#ifdef SMLM_ZEPHYR_SEED_IDENTITY_ONCE
	/* Seeded fault: behind a start of the controller that failed there is no other. */
	return (created == BT_ID_DEFAULT);
#else
	/* The host forgets it at its end, and keeps it where the controller did not start. */
	return (created == BT_ID_DEFAULT || created == -EALREADY);
#endif
}
