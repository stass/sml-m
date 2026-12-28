/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * An SPI bus on which nothing is ever asked, for a test that links a board's table: no
 * program of the test has a part on it.
 */

#include <stdlib.h>

#include "no_buses.h"
#include "smlm_zephyr.h"
#include "spi_bus.h"

bool no_spi_at_work;
smlm_bus_t smlm_zephyr_spi_unit;
smlm_ready_t smlm_zephyr_spi_ready[SMLM_ZEPHYR_SPI_PARTS];

bool
smlm_zephyr_spi_quiet(void)
{
	return (!no_spi_at_work);
}

void
smlm_zephyr_spi_attach(smlm_spi_part_t *part)
{
	(void)part;
	abort();
}

uint32_t
smlm_zephyr_spi_check(const smlm_unit_bindings_t *bindings, uint32_t *index)
{
	(void)bindings;
	(void)index;
	abort();
}
