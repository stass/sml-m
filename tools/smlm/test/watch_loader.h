/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#ifndef SMLM_TEST_WATCH_LOADER_H
#define	SMLM_TEST_WATCH_LOADER_H

/*
 * The watch's loader beside the one of the boards on a port (loader.h), which
 * port_loader.c has: a firmware is built with one of the two, and the desk has boards
 * of both kinds.
 */

#include <stdbool.h>
#include <stdint.h>

#include "loader.h"

bool	smlm_watch_loader_begin(smlm_loader_t *loader,
	    const smlm_loader_port_t *port, smlm_start_choice_t choice);
void	smlm_watch_loader_link_ended(smlm_loader_t *loader);
uint64_t	smlm_watch_loader_pass(smlm_loader_t *loader);

#endif
