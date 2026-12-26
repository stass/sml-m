/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of the kernel's work queues and of its sensor interface as the port's
 * temperature calls, for its test on a host.  The names and what they do are the
 * kernel's own, so that the port is compiled unchanged; nothing here is Zephyr's
 * code.
 */

#ifndef SMLM_FAKE_SENSOR_H
#define	SMLM_FAKE_SENSOR_H

#include <stddef.h>

#include "fake_kernel.h"

#define	CONFIG_SMLMICRO_TEMPERATURE_STACK_BYTES	512
#define	K_LOWEST_APPLICATION_THREAD_PRIO	14
#define	K_THREAD_STACK_DEFINE(name, bytes)	uint8_t name[bytes]
#define	K_THREAD_STACK_SIZEOF(name)		sizeof(name)

/* The time that a thread counts itself, in microseconds. */
void	k_busy_wait(uint32_t us);

struct k_work {
	void	(*handler)(struct k_work *work);
};

struct k_work_q {
	int	priority;
};

struct k_work_queue_config {
	const char	*name;
};

static inline void
k_work_init(struct k_work *work, void (*handler)(struct k_work *work))
{
	work->handler = handler;
}

void	k_work_queue_start(struct k_work_q *queue, uint8_t *stack, size_t bytes,
	    int priority, const struct k_work_queue_config *config);
int	k_work_submit_to_queue(struct k_work_q *queue, struct k_work *work);
int	k_work_busy_get(const struct k_work *work);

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
