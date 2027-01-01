/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the page's port asks of the chip of a board that it draws, here the nRF52833, under
 * the names of the RP2040's header (ports/rp2/rp2040/chip.h).
 */

#ifndef SMLM_CHIP_H
#define	SMLM_CHIP_H

enum {
	/* The pads: 32 of the port 0, and ten of the port 1 behind them. */
	SMLM_CHIP_PADS = 42,
	/*
	 * The pad of the converter's input 0, P0.02; its inputs 1 to 3 are above it, and
	 * the others elsewhere.  No entry of the board's table reads one.
	 */
	SMLM_CHIP_FIRST_ANALOG = 2,
	/*
	 * The clock of the waves that the page's port makes, the RP2040's.  No entry of
	 * the board's table makes one.
	 */
	SMLM_CHIP_CLOCK_HZ = 125000000,
};

/* A figure of the app slot of the chip, by its name in the slot's header. */
#define	SMLM_CHIP_SLOT(figure)	SMLM_SLOT_NRF52833_##figure

#endif /* !SMLM_CHIP_H */
