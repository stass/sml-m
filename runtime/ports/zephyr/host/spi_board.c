/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */


/*
 * The board's own test of the SPI bus (test_spi_board.c) over the model of its
 * controller, with nothing wired, or with an argument over a wire from the bus's data out
 * to its data in.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fake_spim.h"
#include "smlm_zephyr.h"
#include "spi_bus.h"
#include "spi_model.h"
#include "test_beacon.h"
#include "test_spi_pad.h"

void
smlm_zephyr_put(char byte)
{
	static char said[256];
	static size_t count;

	putchar(byte);
	said[count++] = byte;
	if (byte != '\n' && count < sizeof(said) - 1)
		return;
	said[count] = '\0';
	count = 0;
	if (strstr(said, "SPI bus: PASSED") != NULL)
		exit(EXIT_SUCCESS);
	if (strstr(said, "SPI bus: FAILED") != NULL)
		exit(EXIT_FAILURE);
}

void
smlm_test_spi_reply(uint8_t byte)
{
	nrf_spim_orc_set(&fake_spim, byte);
}

void
smlm_test_beacon(void)
{
}

int
main(int argc, char *argv[])
{
	static const uint32_t selects[SPI_PARTS] = { SMLM_ZEPHYR_SPI_FIRST_SELECT,
		SMLM_ZEPHYR_SPI_SECOND_SELECT };
	static smlm_spi_wire_t wire;

	(void)argv;
	wire.ready = smlm_zephyr_spi_ready;
	memset(wire.answers, 0xff, sizeof(wire.answers));
	spi_model_reset(&wire, selects);
	spi_model_runs(argc > 1);
	smlm_zephyr_main();
}
