/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */


/* What the SPI bus's test (test_spi_board.c) needs of the chip beside the driver. */

#include <hal/nrf_spim.h>
#include <zephyr/devicetree.h>

#include "test_spi_pad.h"

/* The controller is off between two exchanges, and keeps the byte. */
void
smlm_test_spi_reply(uint8_t byte)
{
	nrf_spim_orc_set((NRF_SPIM_Type *)DT_REG_ADDR(DT_PHANDLE(DT_PATH(zephyr_user),
	    spi_bus)), byte);
}
