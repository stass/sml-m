/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of the kernel's GPIO interface as the port's pins call, for their test
 * on a host.  The names and what they do are the kernel's own, so that the port is
 * compiled unchanged; nothing here is Zephyr's code.
 */

#ifndef SMLM_FAKE_GPIO_H
#define	SMLM_FAKE_GPIO_H

#include <errno.h>
#include <stddef.h>

#include "fake_kernel.h"

#define	BIT(n)		(1u << (n))

/*
 * The devicetree: a node that lists three ports, the last without interrupts, and one
 * strong pin, 9 of the last port.
 */
enum { SMLM_FAKE_PORTS = 3 };
extern const struct device	smlm_fake_ports[SMLM_FAKE_PORTS];
#define	SMLM_FAKE_EACH_ports(node, each)	\
	each(node, ports, 0) each(node, ports, 1) each(node, ports, 2)
#define	SMLM_FAKE_HAS_strong_gpios	1
#define	SMLM_FAKE_EACH_strong_gpios(node, each)	each(node, strong_gpios, 0)
#define	GPIO_DT_SPEC_GET_BY_IDX(node, property, n)			\
	{ .port = &smlm_fake_ports[2], .pin = 9, .dt_flags = SMLM_FAKE_STRONG }
#define	DT_PHANDLE_BY_IDX(node, property, n)	n
#define	DEVICE_DT_GET(n)	&smlm_fake_ports[n]

typedef uint32_t	gpio_flags_t;

struct gpio_dt_spec {
	const struct device	*port;
	uint8_t			 pin;
	uint16_t		 dt_flags;
};

/* A flag of the chip's, which means nothing to the kernel. */
#define	SMLM_FAKE_STRONG	(1u << 9)

#define	GPIO_DISCONNECTED	0u
#define	GPIO_PULL_UP		(1u << 4)
#define	GPIO_PULL_DOWN		(1u << 5)
#define	GPIO_INPUT		(1u << 16)
#define	GPIO_OUTPUT		(1u << 17)
#define	GPIO_OUTPUT_INIT_LOW	(1u << 18)
#define	GPIO_OUTPUT_INIT_HIGH	(1u << 19)
#define	GPIO_OUTPUT_LOW		(GPIO_OUTPUT | GPIO_OUTPUT_INIT_LOW)
#define	GPIO_OUTPUT_HIGH	(GPIO_OUTPUT | GPIO_OUTPUT_INIT_HIGH)
#define	GPIO_INT_DISABLE	(1u << 21)
#define	GPIO_INT_LEVEL_LOW	(1u << 22)
#define	GPIO_INT_LEVEL_HIGH	(1u << 23)

struct gpio_callback {
	void		(*handler)(const struct device *port,
			    struct gpio_callback *callback, uint32_t pins);
	uint32_t	pin_mask;
};

int	gpio_pin_configure(const struct device *port, uint8_t pin,
	    gpio_flags_t flags);
int	gpio_pin_interrupt_configure(const struct device *port, uint8_t pin,
	    gpio_flags_t flags);
int	gpio_pin_get_raw(const struct device *port, uint8_t pin);
int	gpio_pin_set_raw(const struct device *port, uint8_t pin, int level);
int	gpio_add_callback(const struct device *port,
	    struct gpio_callback *callback);

static inline void
gpio_init_callback(struct gpio_callback *callback,
    void (*handler)(const struct device *port, struct gpio_callback *callback,
    uint32_t pins), uint32_t pins)
{
	callback->handler = handler;
	callback->pin_mask = pins;
}

#endif /* SMLM_FAKE_GPIO_H */
