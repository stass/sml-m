/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The plain pins, over Zephyr's GPIO interface: the ports that the firmware's
 * devicetree lists in the property ports of its node zephyr,user, in the order of
 * the pins' numbers, 32 to a port.
 *
 * A report is for a level and not for an edge: a pin that has the level when it is
 * asked for is reported at once.  The interrupt stays until the asking is taken
 * back, which the callback does.  A port without interrupts refuses both, and its
 * pins are read alone.
 *
 * A pin that has to feed more than the chip's ordinary strength gives stands in the
 * property strong-gpios of the same node, with the chip's flags for it.
 *
 * Zephyr's driver keeps nothing else out while it configures a pin, so what the
 * firmware uses itself of these ports it configures before the engine runs.  An SPI bus
 * configures its parts' selects in its handler, over the engine's own pins: the driver
 * writes registers and state of the one pin alone, and its record of the pins that are low
 * when active stays as it is, since no pin here is one.
 */

#include <zephyr/drivers/gpio.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>

#include "smlm_zephyr.h"

#define	PINS_A_PORT	32
#define	PORT(node, property, n)	\
	DEVICE_DT_GET(DT_PHANDLE_BY_IDX(node, property, n)),

static const struct device *const ports[] = {
	DT_FOREACH_PROP_ELEM(DT_PATH(zephyr_user), ports, PORT)
};

#if DT_NODE_HAS_PROP(DT_PATH(zephyr_user), strong_gpios)
#define	STRONG(node, property, n)	GPIO_DT_SPEC_GET_BY_IDX(node, property, n),

static const struct gpio_dt_spec strong[] = {
	DT_FOREACH_PROP_ELEM(DT_PATH(zephyr_user), strong_gpios, STRONG)
};
#endif

/* What the driver calls for a port's pins, those alone that were claimed. */
static struct gpio_callback reports[ARRAY_SIZE(ports)];

/* The flags of a pin that is strong, or none. */
static gpio_flags_t
strength(uint32_t pin)
{
#if DT_NODE_HAS_PROP(DT_PATH(zephyr_user), strong_gpios)
	for (size_t i = 0; i < ARRAY_SIZE(strong); i++) {
		if (strong[i].port == ports[pin / PINS_A_PORT] &&
		    strong[i].pin == pin % PINS_A_PORT)
			return (strong[i].dt_flags);
	}
#else
	ARG_UNUSED(pin);
#endif
	return (0);
}

/*
 * The driver refuses flags that it does not know, and is given none.  It does not
 * see whether its port has the pin, which is the board's table's to get right.
 */
static void
configure_pin(uint32_t pin, gpio_flags_t flags)
{
	if (gpio_pin_configure(ports[pin / PINS_A_PORT], pin % PINS_A_PORT,
	    flags) != 0)
		k_panic();
}

static void
configure_interrupt(uint32_t pin, gpio_flags_t flags)
{
	const int err = gpio_pin_interrupt_configure(ports[pin / PINS_A_PORT],
	    pin % PINS_A_PORT, flags);

	if (err != 0 && err != -ENOTSUP)
		k_panic();
}

static void
report(const struct device *port, struct gpio_callback *callback, uint32_t pins)
{
	const uint32_t first = (uint32_t)(callback - reports) * PINS_A_PORT;

	ARG_UNUSED(port);
	for (uint32_t pin = first; pins != 0; pin++, pins >>= 1)
		if ((pins & 1) != 0) {
			smlm_zephyr_pin_forget(pin);
			smlm_zephyr_pin_changed(pin);
		}
}

static int
pins_ready(void)
{
	for (size_t i = 0; i < ARRAY_SIZE(ports); i++) {
		gpio_init_callback(&reports[i], report, 0);
		(void)gpio_add_callback(ports[i], &reports[i]);
	}
	return (0);
}

SYS_INIT(pins_ready, APPLICATION, 0);

/* A driver may leave a pin alone that it never had, so it has it first. */
void
smlm_zephyr_pin_release(uint32_t pin)
{
	configure_pin(pin, GPIO_INPUT);
	configure_pin(pin, GPIO_DISCONNECTED);
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
#if defined(CONFIG_SOC_ESP32S3) && !defined(SMLM_ZEPHYR_SEED_LEVEL_BEHIND)
	/*
	 * This chip's driver turns the output on and sets the level behind that.  Left out by
	 * a seeded fault, a pad that is driven high is low for a moment first.
	 */
	if (gpio_pin_set_raw(ports[pin / PINS_A_PORT], pin % PINS_A_PORT, high) != 0)
		k_panic();
#endif
	configure_pin(pin, GPIO_INPUT | strength(pin) |
	    (high ? GPIO_OUTPUT_HIGH : GPIO_OUTPUT_LOW));
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	smlm_zephyr_pin_forget(pin);
	configure_pin(pin, GPIO_INPUT | (up ? GPIO_PULL_UP : 0) |
	    (down ? GPIO_PULL_DOWN : 0));
	/* One word, which the driver's handler reads. */
	reports[pin / PINS_A_PORT].pin_mask |= BIT(pin % PINS_A_PORT);
}

bool
smlm_zephyr_pin_high(uint32_t pin)
{
	const int level = gpio_pin_get_raw(ports[pin / PINS_A_PORT],
	    pin % PINS_A_PORT);

	if (level < 0)
		k_panic();
	return (level != 0);
}

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
{
	configure_interrupt(pin, high ? GPIO_INT_LEVEL_HIGH : GPIO_INT_LEVEL_LOW);
}

void
smlm_zephyr_pin_forget(uint32_t pin)
{
	configure_interrupt(pin, GPIO_INT_DISABLE);
}
