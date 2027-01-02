/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The vendor's reader of the chip's addresses, as its host test has it. */

#ifndef FAKE_ESP_MAC_H
#define	FAKE_ESP_MAC_H

#include <stdint.h>

#define	ESP_OK		0
#define	ESP_MAC_BT	2

int	esp_read_mac(uint8_t *address, int whose);

#endif
