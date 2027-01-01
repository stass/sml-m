/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The ESP32-S3's I2S unit and the channel of its DMA controller that brings it samples, for
 * the test of the glue of a speaker (esp32s3_i2s.c) on a host, with the amplifier's ears at
 * the pads.
 *
 * Time is counted in frames, of which 16,000 are a second, and is the port's clock too.  The
 * DMA is as quick as it can be: its queues are full whenever there is a piece to read.  What
 * the chip's manual leaves open is an argument: whether it looks at the mark of the next piece
 * as it begins one or behind it, and how much its queues and the unit's hold together.
 *
 * Whatever the chip or the amplifier may not see ends the test with a word of it.
 */

#ifndef SMLM_ESP32S3_I2S_MODEL_H
#define	SMLM_ESP32S3_I2S_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { I2S_MODEL_HEARD = 1 << 16, I2S_MODEL_LEAST_QUEUES = 128,
	I2S_MODEL_MOST_QUEUES = 424 };

typedef enum i2s_pad : uint8_t { I2S_PAD_FLOATS, I2S_PAD_LOW, I2S_PAD_SIGNAL } i2s_pad_t;

typedef struct i2s_model {
	const uint8_t	*from, *to;	/* the memory that the DMA may read */
	uint64_t	 now;
	uint32_t	 heard[I2S_MODEL_HEARD];	/* the frames that went out */
	uint32_t	 count;
	uint32_t	 begun;		/* how often the clocks began */
	uint32_t	 dropped;	/* frames that a queue lost, all of them but zeros */
	bool		 masked;	/* interrupts */
} i2s_model_t;
extern i2s_model_t	i2s_model;

/* The chip behind a reset, with the glue's start carried out, and the memory of a sound. */
void	i2s_model_reset(bool looks_ahead, uint32_t queues, const void *memory, size_t bytes);

/* A frame's time passes. */
void	i2s_model_frame(void);

/* Calls the handler if the DMA asks for it and nothing is masked, and answers whether. */
bool	i2s_model_serve(void);

/* Whether the DMA may still read memory, and whether the clocks run. */
bool	i2s_model_reads(void);
bool	i2s_model_clocks(void);

i2s_pad_t	i2s_model_pad(uint32_t pad);

[[noreturn]] void	i2s_model_fail(const char *what);

#endif /* !SMLM_ESP32S3_I2S_MODEL_H */
