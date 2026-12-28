/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of Nordic's I2C controller and of its pads as the port's glue calls, for its
 * test on a host: two controllers whose registers are a structure, and the wire that the
 * test plays.  The names are those of Nordic's functions, so that the glue is compiled
 * unchanged; nothing here is Nordic's code.
 */

#ifndef SMLM_FAKE_TWIM_H
#define	SMLM_FAKE_TWIM_H

#include "fake_kernel.h"

enum { FAKE_BUSES = 2, FAKE_PADS = 42, FAKE_FIRST_IRQ = 3 };

#define	SMLM_FAKE_EACH_buses(node, each)	each(node, buses, 0) each(node, buses, 1)
#define	DT_PHANDLE_BY_IDX(node, property, n)	n
#define	DT_REG_ADDR(n)				(&fake_twims[n])
#define	DT_IRQN(n)				(FAKE_FIRST_IRQ + (n))
#define	DT_IRQ(n, cell)				1
#define	DT_NODELABEL(label)			0
#define	DT_NODE_HAS_STATUS(n, status)		1
#define	BUILD_ASSERT(condition, text)		static_assert(condition, text)

typedef void	fake_isr_t(const void *which);

#define	IRQ_CONNECT(number, priority, isr, which, flags)	\
	fake_connect((number), (isr), (which))
void		fake_connect(uint32_t number, fake_isr_t *isr, const void *which);
void		irq_enable(uint32_t number);
uint32_t	irq_lock(void);
void		irq_unlock(uint32_t before);
void		k_timer_init(struct k_timer *timer, void (*expired)(struct k_timer *),
		    void (*stopped)(struct k_timer *));

typedef uint32_t	IRQn_Type;
void	NVIC_SetPendingIRQ(IRQn_Type number);
void	NVIC_ClearPendingIRQ(IRQn_Type number);

typedef enum { NRF_TWIM_TASK_STARTTX, NRF_TWIM_TASK_STARTRX, NRF_TWIM_TASK_STOP }
	nrf_twim_task_t;
typedef enum { NRF_TWIM_EVENT_STOPPED, NRF_TWIM_EVENT_ERROR,
	NRF_TWIM_EVENT_LASTTX, NRF_TWIM_EVENT_LASTRX, FAKE_EVENTS }
	nrf_twim_event_t;
enum {
	NRF_TWIM_INT_STOPPED_MASK = 1u << NRF_TWIM_EVENT_STOPPED,
	NRF_TWIM_INT_ERROR_MASK = 1u << NRF_TWIM_EVENT_ERROR,
	NRF_TWIM_SHORT_LASTTX_STOP_MASK = 1,
	NRF_TWIM_SHORT_LASTTX_STARTRX_MASK = 2,
	NRF_TWIM_SHORT_LASTRX_STOP_MASK = 4,
	NRF_TWIM_ERROR_ADDRESS_NACK = 2,
	NRF_TWIM_ERROR_DATA_NACK = 4,
	NRF_TWIM_ERROR_OVERRUN = 1,
	NRF_TWIM_FREQ_100K = 0x01980000,
};

typedef uint32_t	nrf_twim_frequency_t;

/* started and stopping are what the tasks left; the rest is registers. */
typedef struct NRF_TWIM_Type {
	bool		enabled;
	bool		started;
	bool		reads;		/* the read has begun */
	bool		stopping;
	uint32_t	stops;		/* tasks, since the start */
	bool		events[FAKE_EVENTS];
	uint32_t	interrupts;
	uint32_t	shorts;
	uint32_t	error;
	uint32_t	frequency;
	uint32_t	clock, data;
	uint8_t		address;
	const uint8_t	*tx;
	uint8_t		*rx;
	size_t		tx_bytes, rx_bytes;
	size_t		tx_amount, rx_amount;
} NRF_TWIM_Type;

extern NRF_TWIM_Type	fake_twims[FAKE_BUSES];

void		nrf_twim_task_trigger(NRF_TWIM_Type *twim, nrf_twim_task_t task);
void		nrf_twim_event_clear(NRF_TWIM_Type *twim, nrf_twim_event_t event);
bool		nrf_twim_event_check(const NRF_TWIM_Type *twim,
		    nrf_twim_event_t event);
void		nrf_twim_shorts_set(NRF_TWIM_Type *twim, uint32_t mask);
void		nrf_twim_int_enable(NRF_TWIM_Type *twim, uint32_t mask);
void		nrf_twim_int_disable(NRF_TWIM_Type *twim, uint32_t mask);
void		nrf_twim_enable(NRF_TWIM_Type *twim);
void		nrf_twim_disable(NRF_TWIM_Type *twim);
void		nrf_twim_pins_set(NRF_TWIM_Type *twim, uint32_t clock, uint32_t data);
void		nrf_twim_frequency_set(NRF_TWIM_Type *twim,
		    nrf_twim_frequency_t frequency);
uint32_t	nrf_twim_errorsrc_get_and_clear(NRF_TWIM_Type *twim);
void		nrf_twim_address_set(NRF_TWIM_Type *twim, uint8_t address);
void		nrf_twim_tx_buffer_set(NRF_TWIM_Type *twim, const uint8_t *bytes,
		    size_t count);
void		nrf_twim_rx_buffer_set(NRF_TWIM_Type *twim, uint8_t *bytes,
		    size_t count);
size_t		nrf_twim_txd_amount_get(const NRF_TWIM_Type *twim);
size_t		nrf_twim_rxd_amount_get(const NRF_TWIM_Type *twim);

enum { NRF_GPIO_PIN_DIR_INPUT, NRF_GPIO_PIN_DIR_OUTPUT };
enum { NRF_GPIO_PIN_INPUT_CONNECT = 1, NRF_GPIO_PIN_NOPULL = 0,
	NRF_GPIO_PIN_S0D1 = 6, NRF_GPIO_PIN_NOSENSE = 0 };

void		nrf_gpio_cfg(uint32_t pad, uint32_t direction, uint32_t input,
		    uint32_t pull, uint32_t drive, uint32_t sense);
void		nrf_gpio_pin_dir_set(uint32_t pad, uint32_t direction);
void		nrf_gpio_pin_set(uint32_t pad);
void		nrf_gpio_pin_clear(uint32_t pad);
uint32_t	nrf_gpio_pin_read(uint32_t pad);

#endif /* !SMLM_FAKE_TWIM_H */
