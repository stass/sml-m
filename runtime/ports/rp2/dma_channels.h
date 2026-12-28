/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Who has which channel of the DMA, on every chip of the port and in every firmware,
 * whether it has that driver or not: each name is the channel behind the one before, so
 * no two drivers have one between them.  That the chip has as many, priorities.c asserts:
 * a host's tests take this header, with none of the chip's.
 */

#ifndef SMLM_RP2_DMA_CHANNELS_H
#define	SMLM_RP2_DMA_CHANNELS_H

enum {
	SMLM_RP2_CHANNEL_GENERATOR_0,	/* the color LEDs' (color_led.c) */
	SMLM_RP2_CHANNEL_GENERATOR_1,
	SMLM_RP2_CHANNEL_PANEL_SENDS,	/* a panel's */
	SMLM_RP2_CHANNEL_PANEL_READS,
	SMLM_RP2_CHANNEL_RECORDER,	/* the timed pulses' (recorder.c) */
	SMLM_RP2_CHANNEL_SPI_SENDS,	/* the SPI bus's (spi.c) */
	SMLM_RP2_CHANNEL_SPI_RECEIVES,
	SMLM_RP2_CHANNELS		/* the first that no driver has */
};

#endif /* !SMLM_RP2_DMA_CHANNELS_H */
