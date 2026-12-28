/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The SPI bus over Nordic's SPIM, which moves a room by DMA: the controller that the
 * firmware's devicetree names in the property spi-bus of its node zephyr,user.
 *
 * The controller is on for one exchange and off otherwise, when its pads are plain pins:
 * the clock at the level where the last mode rests, and the data line out low.  Its clock
 * is 16 MHz by a divisor.  Nothing stops it: a transfer ends at its counts.
 */

#include <hal/nrf_gpio.h>
#include <hal/nrf_spim.h>
#include <zephyr/devicetree.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#ifdef CONFIG_SOC_SERIES_NRF54L
#include <nrf_sys_event.h>
#ifndef CONFIG_NRF_SYS_EVENT
#error "the bus and the radio count together who needs constant latency"
#endif
#endif

#include "smlm_zephyr.h"

#define	BUS	DT_PHANDLE(DT_PATH(zephyr_user), spi_bus)

/* A driver of Zephyr's for the same controller would take its interrupt. */
BUILD_ASSERT(DT_NODE_HAS_STATUS(BUS, reserved),
    "the bus of programs is reserved in the devicetree");

enum { CORE_MHZ = 16 };

static NRF_SPIM_Type *const spim = (NRF_SPIM_Type *)DT_REG_ADDR(BUS);

static struct {
	uint32_t	clock;		/* the pad */
	bool		sends;		/* the move on the wire is out */
	bool		first_bit;	/* the first bit needs the silicon's help */
} bus;

#if NRF_SPIM_HAS_FREQUENCY
/* The divisors are the powers of two, and the register's value one bit. */
enum { MOST_DIVISOR = 128 };
BUILD_ASSERT(1u << 31 == (uint32_t)NRF_SPIM_FREQ_8M &&
    1u << 25 == (uint32_t)NRF_SPIM_FREQ_125K, "a clock's bit in the register");

static void
set_clock(uint32_t divisor)
{
	nrf_spim_frequency_set(spim,
	    (nrf_spim_frequency_t)(1u << 31 >> (__builtin_ctz(divisor) - 1)));
}
#else
/* The divisors are the even numbers. */
enum { MOST_DIVISOR = 126 };

static void
set_clock(uint32_t divisor)
{
	nrf_spim_prescaler_set(spim, divisor);
}
#endif

uint32_t
smlm_zephyr_spi_divisor(uint32_t rate)
{
	const uint32_t core = CORE_MHZ * 1000000;
	uint32_t divisor = 2;

#ifndef SMLM_ZEPHYR_SEED_RATE_ABOVE
	while (divisor < MOST_DIVISOR && (uint64_t)rate * divisor < core)
#else
	/* Seeded fault: a clock that is above the line's. */
	while (divisor < MOST_DIVISOR && (uint64_t)rate * divisor * 2 <= core)
#endif
		divisor = NRF_SPIM_HAS_FREQUENCY ? divisor * 2 : divisor + 2;
	return (divisor);
}

uint32_t
smlm_zephyr_spi_half_us(uint32_t divisor)
{
	return (DIV_ROUND_UP(divisor, 2 * CORE_MHZ));
}

static void
spim_handler(const void *which)
{
	ARG_UNUSED(which);
	smlm_zephyr_spi_event();
}

static int
bus_ready(void)
{
	IRQ_CONNECT(DT_IRQN(BUS), DT_IRQ(BUS, priority), spim_handler, NULL, 0);
	irq_enable(DT_IRQN(BUS));
	return (0);
}

SYS_INIT(bus_ready, APPLICATION, 0);

void
smlm_zephyr_spi_claim(uint32_t clock, uint32_t out, uint32_t in)
{
	bus.clock = clock;
	nrf_spim_disable(spim);
	nrf_gpio_pin_clear(clock);
	nrf_gpio_pin_clear(out);
	nrf_gpio_cfg(clock, NRF_GPIO_PIN_DIR_OUTPUT, NRF_GPIO_PIN_INPUT_CONNECT,
	    NRF_GPIO_PIN_NOPULL, NRF_GPIO_PIN_S0S1, NRF_GPIO_PIN_NOSENSE);
	nrf_gpio_cfg(out, NRF_GPIO_PIN_DIR_OUTPUT, NRF_GPIO_PIN_INPUT_DISCONNECT,
	    NRF_GPIO_PIN_NOPULL, NRF_GPIO_PIN_S0S1, NRF_GPIO_PIN_NOSENSE);
	nrf_gpio_cfg(in, NRF_GPIO_PIN_DIR_INPUT, NRF_GPIO_PIN_INPUT_CONNECT,
	    NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_S0S1, NRF_GPIO_PIN_NOSENSE);
	nrf_spim_pins_set(spim, clock, out, in);
#ifndef SMLM_ZEPHYR_SEED_ONES_SENT
	/* Left out by a seeded fault: zeros go out while a reply comes in. */
	nrf_spim_orc_set(spim, 0);
#endif
}

/*
 * The clock's pad takes the mode's level before the controller does.  In the modes that
 * take a bit at the first edge the nRF54L15 can send the first one wrong at a divisor
 * above 2, unless the first clock waits for more than half of its period.
 */
void
smlm_zephyr_spi_open(uint32_t divisor, uint32_t mode)
{
	static const nrf_spim_mode_t modes[] = { NRF_SPIM_MODE_0, NRF_SPIM_MODE_1,
		NRF_SPIM_MODE_2, NRF_SPIM_MODE_3 };

#ifdef CONFIG_SOC_SERIES_NRF54L
	/* The pads are another power domain's than the controller. */
	(void)nrf_sys_event_request_global_constlat();
#ifndef SMLM_ZEPHYR_SEED_FIRST_BIT
	/* Left out by a seeded fault: the help of the first bit. */
	bus.first_bit = divisor > 2 && mode % 2 == 0;
#endif
#ifndef SMLM_ZEPHYR_SEED_SAMPLED_LATE
	/*
	 * Left out by a seeded fault: the data in is sampled one period of 16 MHz behind the
	 * clock's edge.  That is the half of the fastest clock's period, up to which a part
	 * holds its bit; the controller's own two would be the whole of it.
	 */
	nrf_spim_iftiming_set(spim, 1);
#endif
	nrf_spim_csn_configure(spim, NRF_SPIM_PIN_NOT_CONNECTED,
	    NRF_SPIM_CSN_POL_LOW, divisor / 2 + 1);
#endif
	if (mode >= 2)
		nrf_gpio_pin_set(bus.clock);
	else
		nrf_gpio_pin_clear(bus.clock);
	set_clock(divisor);
	nrf_spim_configure(spim, modes[mode], NRF_SPIM_BIT_ORDER_MSB_FIRST);
	nrf_spim_event_clear(spim, NRF_SPIM_EVENT_END);
	nrf_spim_int_enable(spim, NRF_SPIM_INT_END_MASK);
	nrf_spim_enable(spim);
}

void
smlm_zephyr_spi_close(void)
{
	nrf_spim_int_disable(spim, NRF_SPIM_INT_END_MASK);
	nrf_spim_disable(spim);
#ifdef CONFIG_SOC_SERIES_NRF54L
	(void)nrf_sys_event_release_global_constlat();
#endif
}

#ifdef CONFIG_SOC_SERIES_NRF54L
/* A register without a name, by its place and what it takes, as the erratum has them. */
static void
help_first_bit(uint32_t value)
{
	enum { PLACE = 0xc84 };

	*(volatile uint32_t *)((uintptr_t)spim + PLACE) = value;
}
#endif

/* The room is in RAM, which the DMA reaches; a way that is not wanted has count 0. */
static void
move(const uint8_t *sent, uint32_t count, uint8_t *received, uint32_t wanted)
{
	bus.sends = count > 0;
	nrf_spim_tx_buffer_set(spim, sent, count);
	nrf_spim_rx_buffer_set(spim, received, wanted);
#ifdef CONFIG_SOC_SERIES_NRF54L
	if (bus.first_bit) {
		enum { HELP = 0x82, STARTED_US = 16 };

		help_first_bit(HELP);
#ifndef SMLM_ZEPHYR_SEED_STARTED_BEFORE
		/* Left out by a seeded fault: the event of the move before. */
		nrf_spim_event_clear(spim, NRF_SPIM_EVENT_STARTED);
#endif
		nrf_spim_task_trigger(spim, NRF_SPIM_TASK_START);
		/* It comes within a microsecond or so, and is waited for no longer than this. */
		for (uint32_t us = 0; us < STARTED_US &&
		    !nrf_spim_event_check(spim, NRF_SPIM_EVENT_STARTED); us++)
			k_busy_wait(1);
		help_first_bit(0);
		return;
	}
#endif
	nrf_spim_task_trigger(spim, NRF_SPIM_TASK_START);
}

void
smlm_zephyr_spi_send(const uint8_t *bytes, uint32_t count)
{
	move(bytes, count, NULL, 0);
}

void
smlm_zephyr_spi_receive(uint8_t *bytes, uint32_t wanted)
{
	move(NULL, 0, bytes, wanted);
}

bool
smlm_zephyr_spi_moved(uint32_t *count)
{
	if (!nrf_spim_event_check(spim, NRF_SPIM_EVENT_END))
		return (false);
	nrf_spim_event_clear(spim, NRF_SPIM_EVENT_END);
	*count = bus.sends ? nrf_spim_tx_amount_get(spim) :
	    nrf_spim_rx_amount_get(spim);
	return (true);
}

void
smlm_zephyr_spi_pend(void)
{
	NVIC_SetPendingIRQ((IRQn_Type)DT_IRQN(BUS));
}

void
smlm_zephyr_spi_pause(uint32_t us)
{
	k_busy_wait(us);
}

uint32_t
smlm_zephyr_spi_lock(void)
{
	return (irq_lock());
}

void
smlm_zephyr_spi_unlock(uint32_t before)
{
	irq_unlock(before);
}
