/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of the kernel's sensor interface, and of a thread's stack, as the port's
 * temperature calls, for its test on a host.  The names and what they do are the
 * kernel's own, so that the port is compiled unchanged; nothing here is Zephyr's
 * code.
 */

#ifndef SMLM_FAKE_SENSOR_H
#define	SMLM_FAKE_SENSOR_H

#include <stddef.h>

#include "fake_kernel.h"

#define	CONFIG_SMLMICRO_TEMPERATURE_STACK_BYTES	512

/* The time that a thread counts itself, in microseconds. */
void	k_busy_wait(uint32_t us);

#define	ROUND_UP(x, align)	(((x) + (align) - 1) / (align) * (align))
/* What is asserted are sizes of the kernel's own structs, which are not these. */
#define	BUILD_ASSERT(condition, text)	static_assert(true, text)

/* A stack in a struct, aligned to more than a place is, as the kernel's may be. */
#define	K_KERNEL_STACK_MEMBER(name, bytes)	\
	alignas(32) k_thread_stack_t name[bytes]
#define	K_KERNEL_STACK_SIZEOF(name)	sizeof(name)

int	k_sem_init(struct k_sem *sem, unsigned int initial, unsigned int limit);

/* The devicetree's sensor. */
extern const struct device	smlm_fake_sensor;
#define	DT_ALIAS(alias)		alias
#define	DEVICE_DT_GET(node)	(&smlm_fake_sensor)

static inline bool
device_is_ready(const struct device *dev)
{
	return (dev == &smlm_fake_sensor);
}

enum sensor_channel { SENSOR_CHAN_DIE_TEMP = 12 };

/* Whole units and millionths of one, both of the value's sign. */
struct sensor_value {
	int32_t	val1;
	int32_t	val2;
};

int	sensor_sample_fetch_chan(const struct device *dev,
	    enum sensor_channel channel);
int	sensor_channel_get(const struct device *dev, enum sensor_channel channel,
	    struct sensor_value *value);

static inline int64_t
sensor_value_to_milli(const struct sensor_value *value)
{
	return ((int64_t)value->val1 * 1000 + value->val2 / 1000);
}

#endif /* !SMLM_FAKE_SENSOR_H */
