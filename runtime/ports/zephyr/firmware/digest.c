/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The digest of Zephyr's table of services, read as a phone reads it. */

#include <string.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>

#include "test_source.h"

static uint8_t
read_digest(const struct bt_gatt_attr *row, uint16_t handle, void *digest)
{
	ARG_UNUSED(handle);
	return (row->read(NULL, row, digest, 16, 0) == 16 ? BT_GATT_ITER_STOP :
	    BT_GATT_ITER_CONTINUE);
}

bool
smlm_zephyr_table_digest(uint8_t digest[16])
{
	static const struct bt_uuid_16 row =
	    BT_UUID_INIT_16(BT_UUID_GATT_DB_HASH_VAL);
	bool found = false;

	memset(digest, 0, 16);
	bt_gatt_foreach_attr_type(BT_ATT_FIRST_ATTRIBUTE_HANDLE,
	    BT_ATT_LAST_ATTRIBUTE_HANDLE, &row.uuid, NULL, 1, read_digest, digest);
	for (uint32_t i = 0; i < 16; i++)
		found = found || digest[i] != 0;
	return (found);
}
