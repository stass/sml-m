/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The bench: the devices that a program holds, each with the part that is on its
 * contact.  It follows the program: whoever loads one fills it, and nobody wires
 * anything.
 */

#ifndef SMLM_PAGE_BENCH_H
#define	SMLM_PAGE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "smlm_page.h"
#include "smlmicro.h"

/* A device: the name of its field, which is the image's and nobody checked. */
typedef struct smlm_page_device {
	smlm_name_t		 field;
	const char		*contact;	/* as the board prints it */
	uint32_t		 pin;		/* the first of its contacts, a GPIO, or none */
	smlm_page_part_t	 part;
	uint8_t			 address;	/* on its bus, or 0 */
	uint32_t		 leds;		/* that it tells the colors of */
} smlm_page_device_t;

/* A bench of null bytes is empty. */
typedef struct smlm_page_bench {
	smlm_page_device_t	devices[SMLM_PAGE_BENCH_DEVICES];
	uint32_t		count;
} smlm_page_bench_t;

/*
 * Lays the bench for the program that app is of the engine, on the board, whose
 * project file names libraries (place.h).  What is past the bench's last place is left
 * out.
 */
void	smlm_page_bench_lay(smlm_page_bench_t *bench, const smlm_engine_t *engine,
	    smlm_app_id_t app, const smlm_board_t *board, uint32_t libraries);

/* The device of that number, from 0, or null. */
const smlm_page_device_t	*smlm_page_bench_device(
				    const smlm_page_bench_t *bench, uint32_t device);

/* What a part has of what, a member of smlm_page_takes_t, before a hand moves it. */
int32_t	smlm_page_takes_at_first(smlm_page_takes_t what);

/*
 * Whether the part of the device takes value for what, a member of
 * smlm_page_takes_t: in its range and on one of its steps.
 */
bool	smlm_page_device_takes(const smlm_page_device_t *device, uint32_t what,
	    int32_t value);

#endif /* !SMLM_PAGE_BENCH_H */
