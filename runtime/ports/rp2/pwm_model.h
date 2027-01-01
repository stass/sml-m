/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A model of the PWM slices for tests on a host: the functions of pwm_block.h, in
 * whose place it stands.  A test makes a slice wrap, and the interrupt comes then or
 * not as the driver asked for it.
 */

#ifndef SMLM_RP2_PWM_BLOCK_H
#define	SMLM_RP2_PWM_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "pwm_wave.h"

void		pwm_block_give_pad(uint32_t pad, bool to_slice);
bool		pwm_block_given(uint32_t pad);
void		pwm_block_level(uint32_t number, uint32_t pad, uint32_t level);
void		pwm_block_load(uint32_t number, uint32_t pad,
		    const smlm_rp2_wave_t *wave);
uint32_t	pwm_block_come(void);
void		pwm_block_forget_wrap(uint32_t number);
bool		pwm_block_asked(uint32_t number);
void		pwm_block_ask(uint32_t number);
void		pwm_block_withdraw(uint32_t number);
void		pwm_block_listen(void);

#endif /* !SMLM_RP2_PWM_BLOCK_H */
