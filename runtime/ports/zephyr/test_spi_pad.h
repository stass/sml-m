/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the SPI bus's test on a board needs of the chip beside the driver
 * (firmware/spi/spi_pad.c), under the runtime's compiler and Zephyr's both.
 */

#ifndef SMLM_ZEPHYR_TEST_SPI_PAD_H
#define	SMLM_ZEPHYR_TEST_SPI_PAD_H

#include <stdint.h>

/* The byte that the controller sends while a reply comes in, once it has the pads. */
void	smlm_test_spi_reply(uint8_t byte);

#endif /* !SMLM_ZEPHYR_TEST_SPI_PAD_H */
