/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of the interface of Zephyr's Bluetooth host as the radio driver calls,
 * for its test on a host.  The names and what they do are Zephyr's own, so that the
 * driver is compiled unchanged; nothing here is Zephyr's code.
 */

#ifndef SMLM_FAKE_BLUETOOTH_H
#define	SMLM_FAKE_BLUETOOTH_H

#include <stddef.h>
#include <stdint.h>

#include "fake_kernel.h"

#define	CONFIG_SMLMICRO_BLUETOOTH_STACK_BYTES	2048
#define	BT_GAP_ADV_MAX_ADV_DATA_LEN		31

/* An address, its last byte first. */
typedef struct {
	uint8_t	val[6];
} bt_addr_t;

typedef struct {
	uint8_t		type;
	bt_addr_t	a;
} bt_addr_le_t;

/* A field of a packet. */
struct bt_data {
	uint8_t		 type;
	uint8_t		 data_len;
	const uint8_t	*data;
};

enum {
	BT_LE_ADV_OPT_CONN = 1 << 0 | 1 << 1,
	BT_LE_ADV_OPT_USE_IDENTITY = 1 << 2,
	BT_LE_ADV_OPT_SCANNABLE = 1 << 9,
};

struct bt_le_adv_param {
	uint32_t		 options;
	uint32_t		 interval_min;
	uint32_t		 interval_max;
	const bt_addr_le_t	*peer;
};

#define	BT_LE_ADV_PARAM_INIT(what, least, most, whom)			\
	{ .options = (what), .interval_min = (least),			\
	    .interval_max = (most), .peer = (whom) }

typedef void	(*bt_ready_cb_t)(int error);

/* Each but bt_id_get waits for the controller. */
int	bt_enable(bt_ready_cb_t ready);
void	bt_id_get(bt_addr_le_t *addresses, size_t *count);
int	bt_le_adv_start(const struct bt_le_adv_param *param,
	    const struct bt_data *ad, size_t ad_len, const struct bt_data *sd,
	    size_t sd_len);
int	bt_le_adv_update_data(const struct bt_data *ad, size_t ad_len,
	    const struct bt_data *sd, size_t sd_len);

#endif /* SMLM_FAKE_BLUETOOTH_H */
