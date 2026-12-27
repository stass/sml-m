/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A panel on the chip's block, for a board's table (hub75.h, hub75_block.c). */

#ifndef SMLM_RP2350_PANEL_H
#define	SMLM_RP2350_PANEL_H

#include "hub75.h"
#include "panel_lines.h"
#include "rp2.h"

/*
 * Declares the panel name, a firmware's only one, with what the port calls for it: the
 * handler of its DMA, and its stop when an engine is given up.  A panel declared without
 * them forces the reset at its first show, since its interrupt is then a stray one.
 */
#define	SMLM_RP2350_OWN_PANEL(name)					\
	SMLM_HUB75_PANEL(name);						\
	void								\
	smlm_rp2350_panel(void)						\
	{								\
		smlm_hub75_interrupted(&name##_panel);			\
	}								\
	void								\
	smlm_rp2_panel_stop(void)					\
	{								\
		smlm_hub75_quiesce(&name##_panel);			\
	}								\
	static_assert(true, "a semicolon follows")

#endif /* !SMLM_RP2350_PANEL_H */
