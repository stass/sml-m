/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of the kernel and of the devicetree as the glue of every chip's I2C controllers
 * calls, for its test on a host (i2c_model.h): the chip's two controllers, of which a
 * board may have the first alone, by SMLM_FAKE_ONE_BUS.
 */

#ifndef SMLM_FAKE_I2C_H
#define	SMLM_FAKE_I2C_H

#include "fake_kernel.h"

enum { FAKE_BUSES = 2 };

#ifndef SMLM_FAKE_ONE_BUS
#define	SMLM_FAKE_EACH_buses(node, each)	each(node, buses, 0) each(node, buses, 1)
#define	DT_PROP_LEN(node, property)		2
#else
#define	SMLM_FAKE_EACH_buses(node, each)	each(node, buses, 0)
#define	DT_PROP_LEN(node, property)		1
#endif
#define	DT_PHANDLE_BY_IDX(node, property, n)	n
#define	DT_NODE_HAS_STATUS(n, status)		1
#define	BUILD_ASSERT(condition, text)		static_assert(condition, text)

uint32_t	irq_lock(void);
void		irq_unlock(uint32_t before);
void		k_timer_init(struct k_timer *timer, void (*expired)(struct k_timer *),
		    void (*stopped)(struct k_timer *));

#endif /* !SMLM_FAKE_I2C_H */
