/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What every driver of an Spi.device does, as cases that a test runs over two
 * parts of one bus whose controller it plays.  They reach the driver as the
 * engine does, through the functions of its device, and look at its ready flags
 * and at the wire.
 */

#ifndef SMLM_SPI_CASES_H
#define SMLM_SPI_CASES_H

#include <stdbool.h>
#include <stdint.h>

#include "smlmicro.h"
#include "spi_wire.h"

/* The room of a part under test, in bytes: enough for a case's exchanges. */
enum { SPI_ROOM_LEAST = 4, SPI_ROOM_MOST = SPI_BYTES_MOST / 2 };

/*
 * A bus under test.  What the controller does is done, and published to the
 * driver's functions, when the function that plays it returns, and it does
 * nothing else by itself.
 */
typedef struct {
	const smlm_device_t	*device;
	/* What the device's functions are handed for its first two places. */
	void			*parts[SPI_PARTS];
	uint32_t		 room;		/* of each part */
	/* The lines, and what makes the bus new, its parts configured. */
	smlm_spi_wire_t		*wire;
	void	(*renew)(void);
	/* Whether a start was made whose report has not come. */
	bool	(*at_work)(void);
	/*
	 * Clocks at most count bytes more of the exchange, and answers how
	 * many: fewer where it has no more.  It comes to no report.
	 */
	uint32_t	(*clock)(uint32_t count);
	/* The exchange runs to its end and is reported. */
	void	(*finish)(void);
	/*
	 * The controller finds an error of its own where the exchange is, and
	 * reports it.  Null for one that finds none.  An exchange without bytes,
	 * which moves nothing, has none.
	 */
	void	(*fail)(void);
} smlm_spi_t;

/*
 * A case answers 0, or the line of the check that the driver failed.  seed is
 * the one of a random run, for the case that has one.
 */
typedef struct {
	const char	*name;
	uint32_t	(*run)(const smlm_spi_t *bus, uint32_t seed);
} smlm_spi_case_t;

enum { SMLM_SPI_CASES = 12 };

extern const smlm_spi_case_t smlm_spi_cases[SMLM_SPI_CASES];

#endif /* !SMLM_SPI_CASES_H */
