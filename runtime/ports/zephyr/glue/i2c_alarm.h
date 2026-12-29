/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The alarms of the I2C buses (i2c_alarm.c), for the glue of a chip's controllers: a
 * board has one such, whose start calls this before any bus is claimed.
 */

#ifndef SMLM_ZEPHYR_I2C_ALARM_H
#define	SMLM_ZEPHYR_I2C_ALARM_H

void	smlm_zephyr_i2c_alarms_ready(void);

#endif /* !SMLM_ZEPHYR_I2C_ALARM_H */
