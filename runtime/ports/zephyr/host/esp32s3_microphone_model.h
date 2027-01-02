/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The T-Deck's microphones on a host: the chip's receiver and the channel of its DMA behind
 * fake_esp32s3_microphone.h, the converter's registers behind the two lines of the bus inside
 * the board, and the pads between them.  Time is counted in frames, of which the converter
 * sends one for each call of the model's hear, where it has its clocks.
 *
 * The DMA writes only a piece that is marked as its own, takes the mark off behind the last
 * byte, and halts at any other.  It looks at the mark of the next piece as it comes to it, or,
 * where it looks ahead, as it begins the one before.  Each use of the chip that its manual does
 * not have, and each byte that is written where no run is, is a fault.
 */

#ifndef SMLM_ESP32S3_MICROPHONE_MODEL_H
#define	SMLM_ESP32S3_MICROPHONE_MODEL_H

#include <stdbool.h>
#include <stdint.h>

void	microphone_model_begin(bool looks_ahead);

/* One frame: level in the place that is heard, and another in every other.  No handler runs. */
void	microphone_model_hear(int16_t level);

/* Whether the chip asks for the handler, and the handler's run. */
bool	microphone_model_asks(void);
void	microphone_model_interrupt(void);

bool	microphone_model_has_clocks(void);	/* the three pads show their signals */
bool	microphone_model_is_still(void);	/* and they stand low */
bool	microphone_model_has_halted(void);

/* The converter: whether it answers, and a part that pulls the data down for so many clocks. */
void	microphone_model_silence(bool is_silent);
void	microphone_model_hold(uint32_t clocks);
uint8_t	microphone_model_register(uint8_t address);
uint32_t	microphone_model_writes(void);
bool	microphone_model_lines_are_the_bus(void);

/* What was wrong so far, or null. */
const char	*microphone_model_fault(void);

#endif /* !SMLM_ESP32S3_MICROPHONE_MODEL_H */
