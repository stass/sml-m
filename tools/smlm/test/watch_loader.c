/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The loader's source, with each function it exports under a name of the watch's. */

#include "smlm_slot.h"

#ifndef SMLM_SLOT_HOLD_MS
#error	"these are not the tables of the board whose loader a button opens"
#endif

#define	smlm_loader_begin	smlm_watch_loader_begin
#define	smlm_loader_link_ended	smlm_watch_loader_link_ended
#define	smlm_loader_pass	smlm_watch_loader_pass
#define	smlm_loader_result_line	smlm_watch_loader_result_line

#include "watch_loader.h"

#include "loader.c"
