/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The I2C buses over Nordic's TWIM, which moves a transfer by DMA: the controllers that
 * the firmware's devicetree lists in the property buses of its node zephyr,user, by
 * their places there.
 *
 * A controller is on for one transfer and off otherwise, when its two pads are plain
 * pins that nobody drives: so each transfer begins from the controller's reset state,
 * whatever became of the one before, and the levels of the lines can be read.  Its
 * shortcuts lead from the last byte sent to the repeated start and from the last byte
 * of all to the stop.  At an error it goes on holding the bus until it is asked to stop.
 */

#include <hal/nrf_gpio.h>
#include <hal/nrf_twim.h>
#include <zephyr/devicetree.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>

#include "smlm_zephyr.h"

/*
 * The fast clock.  The register's value for 400 kHz has the clock low for 1.25 us where
 * the bus asks for 1.3, on the nRF52833 as on the nRF52840: their maker's anomaly 219,
 * which gives this value, for 390 kHz, in its place.
 */
#define	FREQUENCY_390K	((nrf_twim_frequency_t)0x06200000)

typedef struct controller {
	NRF_TWIM_Type	*twim;
	uint32_t	 irq;
} controller_t;

#define	CONTROLLER(node, property, n)	{				\
	(NRF_TWIM_Type *)DT_REG_ADDR(DT_PHANDLE_BY_IDX(node, property, n)), \
	DT_IRQN(DT_PHANDLE_BY_IDX(node, property, n)) },

static const controller_t controllers[] = {
	DT_FOREACH_PROP_ELEM(DT_PATH(zephyr_user), buses, CONTROLLER)
};

/* A driver of Zephyr's for the same controller would take its interrupt. */
#define	IS_LEFT_ALONE(node, property, n)				\
	BUILD_ASSERT(DT_NODE_HAS_STATUS(				\
	    DT_PHANDLE_BY_IDX(node, property, n), reserved),		\
	    "a bus of programs is reserved in the devicetree");
DT_FOREACH_PROP_ELEM(DT_PATH(zephyr_user), buses, IS_LEFT_ALONE)

/*
 * The clock's handler, in which the alarm runs, and a controller's share their driver's
 * state, so neither may interrupt the other.
 */
#define	IS_OF_THE_CLOCKS_PRIORITY(node, property, n)			\
	BUILD_ASSERT(DT_IRQ(DT_PHANDLE_BY_IDX(node, property, n), priority) == \
	    DT_IRQ(DT_NODELABEL(rtc1), priority),			\
	    "a bus and the kernel's clock have one priority");
DT_FOREACH_PROP_ELEM(DT_PATH(zephyr_user), buses, IS_OF_THE_CLOCKS_PRIORITY)

/* The pads of each bus, and what its transfer has to move. */
static struct {
	uint32_t	data;
	uint32_t	clock;
	uint32_t	count;
	uint32_t	wanted;
} buses[ARRAY_SIZE(controllers)];

static struct k_timer alarms[ARRAY_SIZE(controllers)];

static void
alarm_expired(struct k_timer *timer)
{
	smlm_zephyr_i2c_due((uint32_t)(timer - alarms));
}

static void
twim_handler(const void *which)
{
	const uint32_t bus = (uint32_t)(uintptr_t)which;
	NRF_TWIM_Type *const twim = controllers[bus].twim;
	smlm_zephyr_i2c_seen_t seen = { 0 };

	/*
	 * Asked first: what came before a stop is there to be seen behind it.  The amount
	 * of a way that the transfer has not is the last one's.
	 */
	if (nrf_twim_event_check(twim, NRF_TWIM_EVENT_STOPPED)) {
		const uint32_t count = buses[bus].count, wanted = buses[bus].wanted;

		nrf_twim_event_clear(twim, NRF_TWIM_EVENT_STOPPED);
		seen.stopped = true;
#ifndef SMLM_ZEPHYR_SEED_STALE_AMOUNT
		seen.whole = (count == 0 ||
		    nrf_twim_txd_amount_get(twim) == count) &&
		    (wanted == 0 || nrf_twim_rxd_amount_get(twim) == wanted);
#else
		/* Seeded fault: the last transfer's amount is taken for this one's. */
		seen.whole = nrf_twim_txd_amount_get(twim) == count &&
		    nrf_twim_rxd_amount_get(twim) == wanted;
#endif
	}
	if (nrf_twim_event_check(twim, NRF_TWIM_EVENT_ERROR)) {
		const uint32_t why = nrf_twim_errorsrc_get_and_clear(twim);

		nrf_twim_event_clear(twim, NRF_TWIM_EVENT_ERROR);
		seen.refused = (why & (NRF_TWIM_ERROR_ADDRESS_NACK |
		    NRF_TWIM_ERROR_DATA_NACK)) != 0;
		seen.broken = !seen.refused;
	}
	smlm_zephyr_i2c_event(bus, &seen);
}

static int
buses_ready(void)
{
#define	CONNECT(node, property, n)					\
	IRQ_CONNECT(DT_IRQN(DT_PHANDLE_BY_IDX(node, property, n)),	\
	    DT_IRQ(DT_PHANDLE_BY_IDX(node, property, n), priority),	\
	    twim_handler, (const void *)(uintptr_t)(n), 0);

	DT_FOREACH_PROP_ELEM(DT_PATH(zephyr_user), buses, CONNECT)
	for (size_t i = 0; i < ARRAY_SIZE(controllers); i++)
		k_timer_init(&alarms[i], alarm_expired, NULL);
	return (0);
}

SYS_INIT(buses_ready, APPLICATION, 0);

/* A low pad pulls its line down, and a high one leaves it to the board's resistor. */
static void
leave(uint32_t pad)
{
	nrf_gpio_pin_set(pad);
	nrf_gpio_cfg(pad, NRF_GPIO_PIN_DIR_INPUT, NRF_GPIO_PIN_INPUT_CONNECT,
	    NRF_GPIO_PIN_NOPULL, NRF_GPIO_PIN_S0D1, NRF_GPIO_PIN_NOSENSE);
}

void
smlm_zephyr_i2c_claim(uint32_t bus, uint32_t data, uint32_t clock)
{
	NRF_TWIM_Type *const twim = controllers[bus].twim;

	buses[bus].data = data;
	buses[bus].clock = clock;
	leave(data);
	leave(clock);
	nrf_twim_disable(twim);
	nrf_twim_pins_set(twim, clock, data);
	irq_enable(controllers[bus].irq);
}

bool
smlm_zephyr_i2c_data_high(uint32_t bus)
{
	return (nrf_gpio_pin_read(buses[bus].data) != 0);
}

bool
smlm_zephyr_i2c_clock_high(uint32_t bus)
{
	return (nrf_gpio_pin_read(buses[bus].clock) != 0);
}

void
smlm_zephyr_i2c_clock(uint32_t bus, bool high)
{
	const uint32_t pad = buses[bus].clock;

	leave(pad);
	if (!high) {
		nrf_gpio_pin_clear(pad);
		nrf_gpio_pin_dir_set(pad, NRF_GPIO_PIN_DIR_OUTPUT);
	}
}

void
smlm_zephyr_i2c_begin(uint32_t bus, bool fast, uint32_t address,
    uint8_t *bytes, uint32_t count, uint32_t wanted)
{
	NRF_TWIM_Type *const twim = controllers[bus].twim;

	buses[bus].count = count;
	buses[bus].wanted = wanted;
	nrf_twim_event_clear(twim, NRF_TWIM_EVENT_LASTTX);
	nrf_twim_event_clear(twim, NRF_TWIM_EVENT_LASTRX);
	(void)nrf_twim_errorsrc_get_and_clear(twim);
#ifndef SMLM_ZEPHYR_SEED_ONE_CLOCK
	nrf_twim_frequency_set(twim, fast ? FREQUENCY_390K : NRF_TWIM_FREQ_100K);
#else
	/* Seeded fault: the slow clock whatever is asked for. */
	(void)fast;
	nrf_twim_frequency_set(twim, NRF_TWIM_FREQ_100K);
#endif
	nrf_twim_enable(twim);
	nrf_twim_address_set(twim, (uint8_t)address);
	nrf_twim_tx_buffer_set(twim, bytes, count);
	nrf_twim_rx_buffer_set(twim, bytes, wanted);
	nrf_twim_shorts_set(twim, wanted == 0 ? NRF_TWIM_SHORT_LASTTX_STOP_MASK :
	    NRF_TWIM_SHORT_LASTTX_STARTRX_MASK | NRF_TWIM_SHORT_LASTRX_STOP_MASK);
	nrf_twim_int_enable(twim, NRF_TWIM_INT_STOPPED_MASK |
	    NRF_TWIM_INT_ERROR_MASK);
	nrf_twim_task_trigger(twim, count > 0 ? NRF_TWIM_TASK_STARTTX :
	    NRF_TWIM_TASK_STARTRX);
}

/* Behind the transfer's last byte the shortcut has asked already. */
void
smlm_zephyr_i2c_stop(uint32_t bus)
{
	NRF_TWIM_Type *const twim = controllers[bus].twim;

	if (!nrf_twim_event_check(twim, buses[bus].wanted == 0 ?
	    NRF_TWIM_EVENT_LASTTX : NRF_TWIM_EVENT_LASTRX))
		nrf_twim_task_trigger(twim, NRF_TWIM_TASK_STOP);
}

void
smlm_zephyr_i2c_end(uint32_t bus)
{
	NRF_TWIM_Type *const twim = controllers[bus].twim;

	nrf_twim_int_disable(twim, NRF_TWIM_INT_STOPPED_MASK |
	    NRF_TWIM_INT_ERROR_MASK);
	nrf_twim_shorts_set(twim, 0);
	nrf_twim_disable(twim);
	nrf_twim_event_clear(twim, NRF_TWIM_EVENT_STOPPED);
	nrf_twim_event_clear(twim, NRF_TWIM_EVENT_ERROR);
	leave(buses[bus].clock);
	NVIC_ClearPendingIRQ((IRQn_Type)controllers[bus].irq);
}

void
smlm_zephyr_i2c_pend(uint32_t bus)
{
	NVIC_SetPendingIRQ((IRQn_Type)controllers[bus].irq);
}

void
smlm_zephyr_i2c_alarm(uint32_t bus, uint64_t at)
{
	const uint64_t soonest = smlm_zephyr_now() + 1;

	if (at > (uint64_t)INT64_MAX / 2) {
		k_timer_stop(&alarms[bus]);
		return;
	}
	/*
	 * The kernel takes a time that has passed for the tick behind the last that it
	 * told of, which can be long ago, and that is then the time in the handler.
	 */
	k_timer_start(&alarms[bus],
	    K_TIMEOUT_ABS_TICKS((int64_t)(at < soonest ? soonest : at)), K_NO_WAIT);
}

uint32_t
smlm_zephyr_i2c_lock(void)
{
	return (irq_lock());
}

void
smlm_zephyr_i2c_unlock(uint32_t before)
{
	irq_unlock(before);
}
